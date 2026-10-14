# Lab 0 — Người 1: Tiến trình, Vòng đời `trace_mask` và Chương trình User

Tài liệu này chuẩn bị riêng cho **Người 1** trong nhóm 3 người làm Lab 0 (System call `trace` trên xv6), theo bố cục tài liệu của [Người 2](Lab0_Nguoi2_Duong_Vao_Kernel_Trap_Dispatcher_Log.md).
Nội dung bám sát:
- Phân công ở Phụ lục A của [Lab0_System_Call_Notes.md](Lab0_System_Call_Notes.md).
- Kịch bản Người 1 ở §F của [Lab0_Van_Dap.md](Lab0_Van_Dap.md).
- Phần đọc được giao: toàn bộ Chapter 2, chú ý §2.2 về user/supervisor, kết hợp source vòng đời tiến trình và `fork`/`exec` trong repo.

Đây là tài liệu giải thích và chuẩn bị vấn đáp, **không thay thế báo cáo PDF ngắn để nộp** theo §2 của file Notes. Các đoạn source đã được đối chiếu trong repo; ví dụ thực nghiệm lấy từ log có sẵn của Người 3, không phải kết quả chạy mới trong lần viết này.

---

## 1. Vai trò và ranh giới trách nhiệm của Người 1

- **Người 1 (Bạn) phụ trách:** Tiến trình và chương trình user: vì sao lưu mask trong `struct proc`, khởi tạo/xóa mask, kế thừa qua `fork()`, bảo toàn qua `exec()`, cách `user/trace.c` chạy lệnh, vì sao `grep` gọi nhiều `read`, và đưa `_trace` vào ảnh hệ thống tệp.
- **Người 2 phụ trách:** Stub syscall, `ecall`, trap, dispatcher và vị trí in log.
- **Người 3 phụ trách:** Đọc đối số, ranh giới bộ nhớ user/kernel, dữ liệu trả về và kiểm thử.

**Phạm vi source cần mở:** `kernel/proc.h`, `kernel/proc.c`, `kernel/exec.c`, `user/trace.c`, `user/grep.c` và phần `UPROGS`/`fs.img` trong `Makefile`. Đọc thêm `user/sh.c` để nối luồng từ shell; chỉ nhắc `sys_trace()` và dispatcher tại điểm giao với hai người còn lại, không trình bày lại toàn bộ cơ chế trap.

### Nền tảng cần nắm trước khi giải thích code

**Chương trình** là mã và dữ liệu được lưu trong tệp thực thi. **Tiến trình** là một lần thực thi với trạng thái riêng: PID, bộ nhớ user, thanh ghi đã lưu, kernel stack, các tệp đang mở và trạng thái lập lịch. `struct proc` là cấu trúc kernel quản lý những thông tin đó.

Trong xv6, mã user chạy ở **User mode**, không được tùy ý truy cập dữ liệu kernel hoặc thực hiện lệnh đặc quyền. Kernel chạy ở **Supervisor mode**, dùng cơ chế bảo vệ phần cứng và bảng trang để quản lý tài nguyên. Muốn thay đổi `trace_mask`, chương trình user phải gọi syscall `trace(mask)`, chứ không thể ghi trực tiếp vào `struct proc`.

Điểm phân biệt quan trọng: `fork()` **tạo tiến trình mới**, còn `exec()` **thay chương trình của tiến trình hiện tại**. Đây là cơ sở để suy ra cách xử lý mask.

---

## 2. Toàn cảnh luồng thực thi (Sơ đồ Người 1)

Ví dụ lệnh `trace 32 grep hello README`:

```mermaid
sequenceDiagram
    autonumber
    participant Shell as Shell xv6
    participant Proc as Kernel / struct proc
    participant Trace as Chương trình trace
    participant Grep as Chương trình grep
    Shell->>Proc: fork() để chạy lệnh
    Note over Proc: allocproc(): mask = 0; fork(): sao chép mask cha
    Proc-->>Trace: Con exec thành chương trình trace
    Trace->>Proc: trace(32)
    Note over Proc: sys_trace(): tiến trình hiện tại có trace_mask = 32
    Trace->>Proc: exec("grep", ["grep", "hello", "README", NULL])
    Note over Proc: Thay ảnh bộ nhớ; giữ PID và trace_mask
    Proc-->>Grep: Chạy chương trình grep trong cùng tiến trình
    loop Đọc đến EOF hoặc lỗi
        Grep->>Proc: read(fd, buf + m, sizeof(buf) - m - 1)
        Note over Proc: Dispatcher in kết quả read vì bit 5 bật
        Proc-->>Grep: Số byte đọc; 0 nếu EOF; -1 nếu lỗi
    end
    Grep->>Proc: exit(0)
    Note over Proc: Tiến trình thành ZOMBIE
    Shell->>Proc: wait(0)
    Note over Proc: Thu hồi con: freeproc(), xóa mask, slot thành UNUSED
    Proc-->>Shell: Trả PID con đã thu hồi
```

Sơ đồ mô tả nhánh thành công của một lệnh đơn. Shell chỉ fork một lần để tạo con chạy lệnh; `user/trace.c` **không tự fork thêm** trước khi `exec("grep", ...)`. Trong [user/sh.c:167](user/sh.c#L167), shell gọi `fork1()` rồi `runcmd()` ở con; nhánh thực thi lệnh gọi `exec()` tại [user/sh.c:79](user/sh.c#L79).

---

## 3. Các tệp cần mở và giải thích chi tiết

### Tệp 1: `kernel/proc.h` — Vì sao mask thuộc tiến trình?

**Mở tệp:** [kernel/proc.h:85](kernel/proc.h#L85), trường mask tại [kernel/proc.h:107](kernel/proc.h#L107).

```c
int trace_mask;
```

Trường này nằm trong `struct proc`, cùng cấu trúc quản lý `pid`, `pagetable`, `trapframe`, `ofile` và các trạng thái khác của tiến trình.

**Lý do thiết kế:**
1. Yêu cầu là chỉ trace tiến trình gọi và những con kế thừa cấu hình, không phải mọi tiến trình trong hệ thống. Mỗi `struct proc` có một mask sẽ bảo đảm phạm vi đó.
2. Mask phải tồn tại qua nhiều syscall. Biến cục bộ trong `sys_trace()` sẽ không lưu cấu hình lâu dài sau khi hàm trả về.
3. Mask cần sống qua `exec()`. Đặt trong biến global của chương trình user sẽ mất khi ảnh bộ nhớ bị thay; đặt trong `struct proc` thì không.
4. Một biến global dùng chung trong kernel sẽ khiến tiến trình này thay đổi cấu hình của tiến trình khác, vi phạm yêu cầu cách ly.

`32 = 1 << SYS_read = 1 << 5`: bật bit số 5 để chọn `read`, **không phải chọn syscall thứ 32**. `sys_trace()` cập nhật mask của `myproc()`; Người 2 sử dụng mask đó trong dispatcher để quyết định có in log hay không.

### Tệp 2: `kernel/proc.c` — Khởi tạo, kế thừa và thu hồi

#### a. `allocproc()` — Slot mới bắt đầu với mask bằng 0

**Mở tệp:** [kernel/proc.c:110](kernel/proc.c#L110), đoạn khởi tạo tại [kernel/proc.c:125](kernel/proc.c#L125).

```c
p->pid = allocpid();
p->state = USED;
p->trace_mask = 0;
```

`allocproc()` tìm một slot `UNUSED` trong bảng tiến trình, giữ khóa của slot, cấp PID và chuẩn bị trapframe, bảng trang, context. Slot này có thể từng phục vụ một tiến trình khác, nên phải đặt mask về 0 thay vì dựa vào giá trị cũ trong bộ nhớ.

Sau bước này, `fork()` có thể ghi đè mask bằng cấu hình của cha. Hai bước không mâu thuẫn: **khởi tạo mặc định trước, áp dụng kế thừa sau**. Nếu cấp phát trapframe hoặc bảng trang thất bại, `allocproc()` gọi `freeproc()` để dọn phần đã cấp phát.

#### b. `fork()` — Con nhận bản sao mask trước khi được chạy

**Mở tệp:** [kernel/proc.c:282](kernel/proc.c#L282), đoạn sao chép tại [kernel/proc.c:302](kernel/proc.c#L302).

```c
*(np->trapframe) = *(p->trapframe);
np->trapframe->a0 = 0;
np->trace_mask = p->trace_mask;
```

`p` là tiến trình cha, `np` là tiến trình con vừa được `allocproc()` tạo. `fork()` sao chép bộ nhớ user bằng `uvmcopy()`, thanh ghi đã lưu và mask; các tệp đang mở được tăng số tham chiếu bằng `filedup()`, không phải sao chép toàn bộ nội dung tệp.

**Những điểm phải giải thích được:**
- Con có **PID mới**, không dùng PID cha. Cha nhận PID con làm kết quả `fork()`; con nhận 0 nhờ `np->trapframe->a0 = 0`.
- `trace_mask` là số nguyên được **sao chép theo giá trị**, không phải một con trỏ dùng chung. Sau `fork`, con gọi `trace(0)` không tắt trace của cha; cha đổi mask cũng không tự cập nhật mask con.
- Phải sao chép trước khi đặt con thành `RUNNABLE`, để con không chạy syscall với cấu hình chưa hoàn tất.
- Nếu con tiếp tục fork, cháu nhận mask hiện tại của con. Kế thừa đi xuống cây tiến trình, không truyền ngược lên cha hoặc ngang sang anh em đã tồn tại.

**Liên hệ với log `fork`:** Khi bật bit `SYS_fork`, dòng log thông thường của lời gọi `fork()` được in trên đường trả về của **cha**, với PID con là kết quả. Con được dựng context để tiếp tục chạy với `a0 = 0`, không quay lại thực hiện một lần in log riêng của chính lời gọi `fork` vừa tạo nó. Các dòng `fork` mang PID con xuất hiện khi chính con gọi `fork()` tiếp.

#### c. `exit()` và `freeproc()` — Thoát chưa phải thu hồi ngay

**Mở tệp:** [kernel/proc.c:350](kernel/proc.c#L350), [kernel/proc.c:394](kernel/proc.c#L394) và [kernel/proc.c:157](kernel/proc.c#L157).

```c
p->trace_mask = 0;
p->state = UNUSED;
```

Đây là phần cuối của `freeproc()`, sau khi giải phóng trapframe, bảng trang user và xóa thông tin quản lý.

Khi tiến trình gọi `exit()`, nó đóng các tệp, ghi trạng thái thoát và chuyển sang `ZOMBIE`; nó chưa tự giải phóng toàn bộ slot ngay. Cha gọi `wait()` sẽ tìm con `ZOMBIE`, lấy trạng thái thoát nếu cần rồi gọi `freeproc()` để thu hồi. Nếu cha đã mất, cơ chế nhận con mồ côi của `init` bảo đảm có tiến trình thu hồi sau đó.

Đặt mask về 0 khi thu hồi làm sạch slot; khởi tạo lại trong `allocproc()` bảo đảm mặc định an toàn ở đầu vòng đời mới. Không nên giải thích rằng `exit()` trực tiếp gọi `freeproc()`.

```text
UNUSED → allocproc(): USED, mask = 0
       → fork(): nhận mask cha → RUNNABLE → RUNNING
       → có thể SLEEPING / RUNNABLE nhiều lần
       → exit(): ZOMBIE → wait(): freeproc(), mask = 0 → UNUSED
```

### Tệp 3: `kernel/exec.c` — Vì sao `exec()` giữ PID và mask?

**Mở tệp:** [kernel/exec.c:23](kernel/exec.c#L23), phần commit ảnh mới tại [kernel/exec.c:123](kernel/exec.c#L123).

```c
oldpagetable = p->pagetable;
p->pagetable = pagetable;
p->sz = sz;
p->trapframe->epc = elf.entry;
p->trapframe->sp = sp;
proc_freepagetable(oldpagetable, oldsz);
```

`exec()` lấy tiến trình hiện tại bằng `myproc()`, nạp tệp ELF vào một bảng trang mới, dựng stack và đối số, rồi chuyển sang ảnh mới. Hàm không gọi `allocproc()`, không cấp PID mới và không ghi lại `trace_mask`.

| Thuộc tính | Sau `fork()` thành công | Sau `exec()` thành công |
| --- | --- | --- |
| Tiến trình | Có thêm một tiến trình con | Vẫn tiến trình hiện tại |
| PID | Con có PID mới | Giữ PID |
| Bộ nhớ user | Con có bản sao riêng trong cài đặt này | Thay bằng ảnh chương trình mới |
| `trace_mask` | Con nhận bản sao mask cha | Giữ nguyên mask hiện tại |
| Tệp đang mở | Con nhận tham chiếu đến các tệp đang mở | Giữ các file descriptor đang mở |
| Nơi tiếp tục chạy | Cha và con tiếp tục sau `fork()` | Chạy entry point của ảnh mới |

Vì vậy, **không cần thêm dòng “giữ mask” trong `exec.c`**. Nếu tự đặt mask về 0 ở đây, lệnh `trace 32 grep ...` sẽ mất cấu hình ngay khi bắt đầu `grep`.

`exec()` thành công không quay về lệnh C tiếp theo trong chương trình cũ. Trong kernel xv6, hàm `exec()` vẫn trả `argc`; dispatcher đưa giá trị đó vào `a0` cho chương trình mới. Vì thế ví dụ `exec("grep", ["grep", "hello", "README", NULL])` có thể in `syscall exec -> 3`, **không phải PID và cũng không phải lỗi**. Nếu thất bại, kernel trả `-1`, chương trình `trace` cũ tiếp tục chạy để báo lỗi.

### Tệp 4: `user/trace.c` — Bật mask trước, chạy chương trình sau

**Mở tệp:** [user/trace.c:7](user/trace.c#L7).

Các bước trong `main()`:
1. Kiểm tra có đủ `mask` và tên lệnh; số phần tử cho lệnh mới phải chừa một ô kết thúc NULL trong `nargv[MAXARG]`.
2. Đổi `argv[1]` sang số bằng `atoi()`, gọi `trace(mask)` và xử lý nếu trả lỗi.
3. Chép các con trỏ từ `argv[2]` trở đi sang `nargv`, rồi thêm NULL cuối mảng.
4. Gọi `exec(nargv[0], nargv)`. Nếu quay về, in `trace: exec failed` ra stderr và `exit(1)`.

```c
if (trace(atoi(argv[1])) < 0) {
  fprintf(2, "%s: trace failed\n", argv[0]);
  exit(1);
}

for(i = 2; i < argc; i++){
  nargv[i-2] = argv[i];
}
nargv[argc-2] = 0;
exec(nargv[0], nargv);
fprintf(2, "trace: exec failed\n");
exit(1);
```

Với lệnh mẫu:

```text
argv  = ["trace", "32", "grep", "hello", "README", NULL]
nargv = ["grep", "hello", "README", NULL]
```

Không truyền nguyên `argv` cũ vì `grep` cần thấy `argv[0] = "grep"`, `argv[1] = "hello"`, `argv[2] = "README"`. Các chuỗi hiện có còn hợp lệ khi gọi `exec`; kernel chép chúng vào ảnh bộ nhớ mới trước khi giải phóng ảnh cũ, nên không cần cấp phát thêm bản sao chuỗi ở user.

**Vì sao thứ tự quan trọng?** Nếu gọi `exec()` trước, nhánh thành công chuyển sang chương trình mới và không chạy dòng `trace()` phía sau. Bật mask trước giúp các syscall của chương trình mới được theo dõi mà không sửa source của chương trình đó.

**Giới hạn thật của code hiện tại:** `MAXARG = 32`, điều kiện `argc - 2 >= MAXARG` loại trường hợp không còn ô NULL. Kiểm tra mask chỉ xác nhận ký tự đầu là chữ số; `atoi()` trong repo đọc đến ký tự không phải số. Vì thế không được nói chương trình đã kiểm tra toàn bộ chuỗi hoặc chống tràn số; ví dụ `32abc` vẫn được đọc thành 32. Tài liệu này mô tả cài đặt, không thay đổi bộ phân tích đối số.

### Tệp 5: `user/grep.c` — Vì sao có nhiều `read()`?

**Mở tệp:** [user/grep.c:8](user/grep.c#L8), vòng đọc tại [user/grep.c:18](user/grep.c#L18).

```c
char buf[1024];
```

```c
while((n = read(fd, buf+m, sizeof(buf)-m-1)) > 0){
```

`grep` không đọc toàn bộ tệp trong một syscall. Mảng có 1024 byte, nhưng phải chừa một byte NUL để xử lý chuỗi; `m` là số byte còn giữ từ một dòng chưa hoàn chỉnh ở lượt trước. Vì thế số byte yêu cầu là `1024 - m - 1`, không cố định luôn bằng 1024 hoặc 1023.

Sau mỗi lượt, chương trình xử lý những dòng có ký tự xuống dòng, in dòng khớp và chuyển phần chưa xử lý về đầu buffer bằng `memmove()`. Lượt sau đọc tiếp sau phần đó. Với tệp mẫu trong log, các lần đọc trả `1023`, `971`, `298`, rồi `0`: số `971` có thể do buffer còn giữ một phần dòng, không phải lỗi đọc.

`read()` trả số byte đọc được, **không phải số dòng khớp**. `0` là EOF trong lượt đọc với kích thước yêu cầu dương như ví dụ; `-1` là lỗi. Điều kiện vòng lặp dừng với cả 0 và -1. `grep hello README` không in dòng khớp vẫn có thể tạo log `read` khi chạy qua `trace`.

### Tệp 6: `Makefile` — Đưa `trace` vào hệ thống tệp xv6

**Mở tệp:** [Makefile:180](Makefile#L180), mục trace tại [Makefile:197](Makefile#L197), quy tắc ảnh đĩa tại [Makefile:277](Makefile#L277).

```make
	$U/_trace\
```

```make
fs.img: mkfs/mkfs README $(UEXTRA) $(UPROGS)
	mkfs/mkfs fs.img README $(UEXTRA) $(UPROGS)
```

`UPROGS` chứa danh sách tệp thực thi user cần build và đưa vào `fs.img`. Quy tắc liên kết user dùng các thư viện chung, gồm syscall stubs từ `usys.o`. Công cụ `mkfs` đưa `_trace` trên máy host vào ảnh đĩa dưới tên `trace`, nên shell xv6 chạy `trace`, không phải `_trace`.

Chỉ có `user/trace.c` trong thư mục máy host chưa đủ: nếu thiếu `$U/_trace` trong `UPROGS`, chương trình không tự xuất hiện trong ảnh hệ thống tệp. Người 2 bảo đảm prototype/stub và đường dispatch; Người 1 giải thích bước đóng gói chương trình user này.

---

## 4. Đối chiếu yêu cầu và minh chứng có sẵn

Các kết quả sau **trích log đã lưu** tại [nguoi3/logs/01_lenh_muc6.txt](nguoi3/logs/01_lenh_muc6.txt) và [nguoi3/logs/07_cach_ly_ke_thua.txt](nguoi3/logs/07_cach_ly_ke_thua.txt). PID, thứ tự xen kẽ và số byte có thể khác khi chạy lại; không học thuộc các con số mẫu.

| Yêu cầu Người 1 cần giải thích | Căn cứ source / log |
| --- | --- |
| Mask riêng từng tiến trình | Trường trong `struct proc`; `grep hello README` chạy riêng không có log syscall. |
| Con kế thừa mask | `fork()` sao chép mask; phần B của log kế thừa có `5: syscall getpid -> 5`. |
| Con đổi mask không làm đổi cha | Phần B: sau khi con `trace(0)`, cha vẫn in `3: syscall getpid -> 3`. |
| Không truyền ngang sang anh em | Phần G: con1 PID 13 có log `getpid`, con2 PID 12 chỉ có thông báo của chương trình kiểm thử. |
| Cháu kế thừa từ con | Phần D: cháu PID 8 có dòng `syscall getpid -> 8`. |
| `exec()` giữ PID và mask | Phần E: trước và sau `exec` đều PID 9, cả hai lần `getpid` đều được trace. |
| Tiến trình mới không mang mask cũ | Đọc các phép gán trong `allocproc()`/`freeproc()`; phần F là kiểm tra gián tiếp không rò mask, không tự chứng minh đã tái dùng đúng một slot cụ thể. |
| Chỉ chọn `read` và giữ cấu hình qua `exec` | `trace 32 grep hello README` có các dòng `read -> 1023`, `971`, `298`, `0`. |
| Xử lý `exec` thất bại | `trace 128 no_such_program` có `syscall exec -> -1`, rồi `trace: exec failed`. |

Đoạn minh chứng rõ nhất cho `exec` trong log kế thừa:

```text
9: syscall getpid -> 9
E: truoc exec, pid=9
9: syscall getpid -> 9
E: sau exec, pid=9
```

### Kịch bản demo ngắn trên shell xv6

```sh
trace 32 grep hello README
trace 2147483647 grep hello README
grep hello README
trace 2 usertests forkforkfork
```

- Lệnh đầu: giải thích mask 32, `trace()` trước `exec()`, và nhiều lượt `read`.
- Lệnh thứ hai: chỉ ra PID không đổi khi chương trình chuyển từ `trace` sang `grep`; `exec -> 3` là `argc`.
- Lệnh thứ ba: chứng minh shell không bị bật mask theo con; lệnh mới không tự bị trace.
- Lệnh cuối: quan sát các thế hệ tiến trình gọi `fork`, nhiều PID và khả năng `fork -> -1` khi thiếu tài nguyên. Chạy trong môi trường demo phù hợp vì đây là ca tạo nhiều tiến trình; tiêu chí theo Notes là test kết thúc thành công, không phải số dòng hay thứ tự PID cụ thể.

Chưa chạy lại các lệnh trong lần viết này. Cách chạy bộ kiểm thử chuyên biệt và điều kiện build nằm ở [tài liệu Người 3](Lab0_Nguoi3_Doi_So_Bo_Nho_Kiem_Thu.md).

---

## 5. Kịch bản thuyết trình (Khoảng 3–4 phút)

> “Phần của em phụ trách tiến trình và công cụ user. Yêu cầu là chỉ theo dõi tiến trình gọi `trace` và cho tiến trình con kế thừa, nên trước hết em xác định cấu hình phải nằm trong `struct proc`, không dùng biến toàn cục của kernel.
>
> *(Mở `kernel/proc.h`, rồi `kernel/proc.c`.)* Trường `trace_mask` lưu những bit syscall cần in. Khi `allocproc()` lấy một slot, mask được đặt về 0; khi `freeproc()` thu hồi slot, mask cũng được xóa để không mang cấu hình sang tiến trình khác. `exit()` chỉ làm tiến trình thành zombie; cha `wait()` mới thu hồi nó.
>
> Trong `fork()`, con có PID mới, bộ nhớ và trapframe riêng. Em sao chép `np->trace_mask = p->trace_mask` trước khi con thành `RUNNABLE`. Đây là bản sao số nguyên nên sau đó con tắt trace không ảnh hưởng cha. Cháu cũng kế thừa nếu con tiếp tục fork.
>
> *(Mở `kernel/exec.c`.)* Khác với fork, exec không tạo tiến trình mới. Nó thay bảng trang, mã chương trình và stack của tiến trình hiện tại, nhưng không thay PID và không ghi lại mask. Vì vậy mask tự được giữ qua exec, không cần thêm code bảo toàn riêng.
>
> *(Mở `user/trace.c`.)* Với `trace 32 grep hello README`, chương trình đổi chuỗi 32 thành số rồi gọi `trace(32)` trước. Nó tạo argv mới bắt đầu từ grep, thêm NULL cuối mảng và exec sang grep. Nếu exec thành công thì chương trình cũ không tiếp tục chạy; nếu thất bại thì in lỗi và thoát. Em kiểm tra giới hạn mảng đối số để luôn có ô NULL.
>
> *(Mở `user/grep.c` và `Makefile`.)* Grep đọc tệp trong vòng lặp, buffer 1024 byte nhưng chừa byte kết thúc chuỗi và phần dòng còn dư, nên có nhiều read với kích thước khác nhau. Bit 5 của mask 32 chọn read; phần dispatcher do Người 2 trình bày sẽ in kết quả từng lượt. Cuối cùng, `_trace` phải nằm trong UPROGS để được build và đưa vào fs.img, shell xv6 mới chạy được lệnh trace.”

---

## 6. Bộ câu hỏi vấn đáp riêng dành cho Người 1

**Q1: Vì sao không đặt mask trong biến global của kernel hoặc trong `trace.c`?**

Biến kernel dùng chung làm lẫn cấu hình giữa các tiến trình; biến trong ảnh user của `trace.c` mất khi `exec`. `struct proc` vừa riêng từng tiến trình vừa tồn tại qua `exec`.

**Q2: Vì sao phải đặt mask về 0 ở cả `allocproc()` và `freeproc()`?**

Một bước khởi tạo trạng thái mặc định, một bước làm sạch khi thu hồi. Mục tiêu là slot tái sử dụng không giữ cấu hình cũ; không nên chỉ dựa vào bộ nhớ bằng 0 lúc khởi động.

**Q3: `allocproc()` đã đặt 0, sao con vẫn được trace?**

Sau cấp phát, `fork()` ghi đè bằng mask cha trước khi cho con chạy.

**Q4: Cha gọi `trace(0)` sau khi fork thì con có bị tắt không?**

Không. Cha và con có hai trường số nguyên riêng; chỉ giống giá trị tại thời điểm sao chép. Điều ngược lại cũng đúng.

**Q5: `exec()` có tạo PID mới không? Có cần chép mask trong `exec.c` không?**

Không cho cả hai. `exec` sử dụng tiến trình hiện tại, thay ảnh bộ nhớ nhưng không thay `struct proc` hay mask.

**Q6: Nếu đưa `trace()` xuống sau `exec()` trong chương trình user thì sao?**

Khi `exec` thành công, dòng đó không chạy trong chương trình cũ. Phải bật mask trước khi thay ảnh chương trình.

**Q7: `trace 32 grep hello README` có làm shell bị trace không?**

Không. Shell fork con để chạy lệnh; con tự cập nhật mask của mình. Mask không truyền ngược lên shell, nên một lệnh `grep` độc lập sau đó không tự nhận mask 32.

**Q8: Vì sao thêm NULL cuối `nargv` và bỏ hai phần tử đầu của `argv`?**

Kernel cần mảng con trỏ kết thúc bằng NULL. Hai phần tử đầu là tên công cụ và mask, không phải đối số của chương trình đích.

**Q9: Vì sao log `exec -> 3` trong ví dụ là đúng?**

`exec` của xv6 trả `argc` để dispatcher đưa vào `a0` cho chương trình mới. `grep`, `hello`, `README` là ba đối số tính cả tên chương trình; thất bại mới trả `-1`.

**Q10: Vì sao `grep` không đọc đúng 1024 byte mỗi lần?**

Nó yêu cầu `sizeof(buf) - m - 1`, chừa byte NUL và phần dòng chưa xử lý. Số byte trả về còn phụ thuộc lượng dữ liệu còn lại của tệp; không phải số dòng khớp.

**Q11: Tiến trình vừa `exit()` đã có slot `UNUSED` chưa?**

Chưa. Nó thành `ZOMBIE`, giữ thông tin cần cho `wait`. Khi được thu hồi, `freeproc()` mới đưa slot về `UNUSED` và xóa mask.

**Q12: Có source `user/trace.c` rồi mà shell không chạy được thì cần kiểm tra gì?**

Kiểm tra `_trace` có trong `UPROGS`, build và ảnh `fs.img` có được cập nhật không; sau đó kiểm tra prototype/stub/dispatcher với Người 2 nếu lỗi nằm ở liên kết hoặc lời gọi syscall. Không kết luận cứ thiếu source là nguyên nhân duy nhất.

**Q13: Chương trình hiện tại có từ chối mọi mask không hợp lệ không?**

Không. Nó kiểm tra ký tự đầu và dùng `atoi`, không kiểm tra toàn chuỗi hay tràn số. Phải phân biệt giới hạn parser user với syscall nhận trực tiếp một số nguyên.

---

## 7. Kết luận và điểm cần tránh khi bảo vệ

Chuỗi lập luận chính: **cấu hình riêng từng tiến trình → đặt trong `struct proc` → khởi tạo và thu hồi sạch → sao chép qua `fork` → giữ tự nhiên qua `exec` → công cụ user bật mask rồi exec chương trình đích**.

Không nhầm `exec` với tạo con, `exit` với thu hồi slot, `read` với số dòng khớp, hay số 32 với syscall số 32. Khi trình bày chỉ mở những đoạn source trọng tâm; không chép toàn bộ source vào báo cáo nộp. Phần PDF ngắn theo Notes cần bổ sung hiểu biết và vướng mắc thực tế của chính người làm; không nhận các log tham khảo là kết quả tự chạy mới.
