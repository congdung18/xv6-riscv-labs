# Lab 0 — Phần của Người 3: đọc đối số, ranh giới bộ nhớ, kiểm thử

Đọc cùng [ghi chú đồ án](Lab0_System_Call_Notes.md) (Phụ lục A là bảng phân công), [bộ vấn đáp](Lab0_Van_Dap.md) và [giải thích nền tảng](Lab0_Giai_Thich_Tu_Nen_Tang.md). Tài liệu này trả lời đúng năm điều mà Phụ lục A yêu cầu Người 3 phải giải thích được:

1. Vì sao `trace` chỉ cần `argint`.
2. Vì sao syscall có con trỏ phải dùng `copyin`/`copyout`.
3. Giá trị `-1` và `0` được in thế nào.
4. Mask nào kích hoạt syscall nào.
5. Kiểm thử cách ly và kế thừa.

**Cách tôi kiểm chứng.** Mọi khẳng định về hành vi dưới đây được đối chiếu với source trong repo, và phần lớn được chạy thật: build bằng `riscv64-linux-gnu-gcc`, chạy trong QEMU 8.2.2 (`qemu-system-riscv64`, cấu hình giống `make qemu`). Bộ kiểm thử nằm trong thư mục [`nguoi3/`](nguoi3/): [`p3test.c`](nguoi3/p3test.c) (chương trình user), [`run_p3_tests.py`](nguoi3/run_p3_tests.py) (gõ lệnh vào shell xv6 và kiểm output), [`logs/`](nguoi3/logs/) (output thật). Kết quả: **54/54 mục đạt**, ổn định với 1 CPU và 3 CPU (giá trị `CPUS` mặc định của Makefile). Những điều chỉ suy ra từ đọc code mà chưa chạy được ghi rõ là “đọc code”.

Repo gốc **không bị sửa**. Tôi chỉ thêm `p3test` vào một bản sao để build; muốn dùng, xem [§7](#7-chạy-lại-bộ-kiểm-thử).

---

## 1. Nối với phần của Người 2

Người 2 kết thúc ở lệnh gọi handler trong `syscall()` ([kernel/syscall.c](kernel/syscall.c)); Người 3 bắt đầu từ bên trong handler:

```text
usertrap(): epc += 4; syscall()                      ← Người 2
  num = trapframe->a7
  trapframe->a0 = syscalls[num]()                    ← ranh giới giữa hai phần
     └─ sys_trace():  argint(0,&mask)  →  argraw(0)  →  trapframe->a0   ← Người 3
                      myproc()->trace_mask = mask
                      return 0
  if(trace_mask & (1U<<num)) printf(... (long)trapframe->a0)            ← Người 2 (in), Người 3 (giá trị -1/0)
```

Cùng một thanh ghi `a0` được dùng hai lần: lúc **vào** nó chứa đối số thứ nhất (`argraw(0)` đọc từ trapframe), lúc **ra** nó chứa giá trị trả về do dispatcher ghi đè. Vì vậy log phải in *sau* handler (câu 17 của vấn đáp).

---

## 2. Vì sao `trace` chỉ cần `argint`

Source (đã đối chiếu): [`sys_trace()`](kernel/sysproc.c) dòng 96; [`argraw()`/`argint()`](kernel/syscall.c) dòng 34 và 57.

```c
uint64 sys_trace(void) {
  int mask;
  argint(0, &mask);               // 0 = chỉ số đối số (a0), KHÔNG phải giá trị mask
  myproc()->trace_mask = mask;
  return 0;
}

static uint64 argraw(int n) {     // switch n: 0→a0 … 5→a5, ngoài khoảng → panic("argraw")
  struct proc *p = myproc(); ... return p->trapframe->a0; ...
}
void argint(int n, int *ip)  { *ip = argraw(n); }   // lấy 64 bit rồi cắt còn 32 bit
void argaddr(int n, uint64 *ip) { *ip = argraw(n); } // giữ nguyên 64 bit, KHÔNG kiểm tra gì
```

Có ba lý do `argint` là đủ:

1. **Mask là một giá trị, không phải địa chỉ.** Kernel chỉ cần các bit trong `a0`; không có vùng nhớ user nào để đọc hay ghi, nên không có gì để `copyin`/`copyout`.
2. **Đối số nằm sẵn trong trapframe.** `uservec` đã lưu thanh ghi user vào đó; `argraw` chỉ chọn `a0`…`a5` theo `n`.
3. **Không có đường lỗi.** `argint` trả `void` trong repo này (khác bản cũ trả `int` để so sánh `< 0`), và `n` do kernel cố định nên không bị user điều khiển.

**Điều thực nghiệm cho thấy.** `argint` cắt còn 32 bit thấp của `a0`. Tôi gọi `ecall` thẳng với `a0 = 0xFFFFFFFF00000800` (nửa cao toàn 1, bit 11 ở nửa thấp): kernel chỉ thấy mask `2048`, nên chỉ `getpid` được in, `uptime` không ([log](nguoi3/logs/04_argint.txt)):

```text
A1: raw a0 = 0xFFFFFFFF00000800 (chi bit 11 o 32 bit thap)
3: syscall getpid -> 3                      ← có
(uptime() đã được gọi nhưng không có dòng log)
```

Ba hành vi khác cũng đã chạy và đạt:

| Gọi trong **cùng một tiến trình** | Kết quả quan sát |
| --- | --- |
| `trace(1<<SYS_getpid)` rồi `trace(1<<SYS_uptime)` | Mask được **thay**, không cộng dồn: sau lời gọi thứ hai `getpid` hết được in, `uptime` được in. |
| `trace(1<<22)` | Chính lời gọi này được in (`trace -> 0`), vì dispatcher kiểm tra mask *mới* sau khi handler chạy. |
| `trace(0)` | Lời gọi tắt **không** tự in; về sau không có log nào. |
| `trace(-1)` | `a0 = 0xFFFF…F` → `argint` = `-1` → mọi bit bật; có `trace -> 0` và `getpid`. |

Bảng so sánh các hàm lấy đối số, để trả lời “khi nào dùng hàm nào”:

| Hàm | Lấy gì | Kiểm tra bộ nhớ? | Dùng trong |
| --- | --- | --- | --- |
| `argint(n,&x)` | số nguyên 32 bit | không cần | `sys_trace`, `sys_exit`, `sys_kill`, `sys_sleep` |
| `argaddr(n,&a)` | địa chỉ (64 bit) | **không** — chỉ “nhặt” giá trị | `sys_fstat` (`argaddr(1,&st)`), `sys_exec` (`argaddr(1,&uargv)`), `sys_pipe`, `sys_wait` |
| `argstr(n,buf,max)` | chuỗi kết thúc NUL | có, qua `fetchstr`→`copyinstr` | `sys_exec` (`argstr(0,path,MAXPATH)`), `sys_open` |
| `fetchaddr(addr,&v)` | 8 byte tại địa chỉ user | có: **kiểm tra `p->sz` tường minh** rồi `copyin` | `sys_exec` (đọc từng `argv[i]`) |
| `fetchstr(addr,buf,max)` | chuỗi tại địa chỉ user | có, qua `copyinstr` | `argstr`, `sys_exec` |

---

## 3. Vì sao syscall có con trỏ phải dùng `copyin`/`copyout`

### 3.1 Lý do

Con trỏ do user đưa vào là **dữ liệu không đáng tin**. Nó có thể là: địa chỉ chưa ánh xạ, địa chỉ ≥ `MAXVA`, trang chỉ-đọc (ví dụ code), trang đệm (guard page), trang trampoline/trapframe, một vùng vắt qua ranh giới trang, hoặc số khổng lồ làm `addr + len` tràn số. Kernel chạy bằng page table riêng; địa chỉ ảo của user chỉ có nghĩa qua page table *của tiến trình đó*. `copyin`/`copyout` dịch từng trang qua page table user và từ chối nếu trang không hợp lệ. Một lệnh `*(char*)addr` trực tiếp trong kernel sẽ hoặc đọc nhầm bộ nhớ khác, hoặc gây trap trong kernel.

### 3.2 Chúng kiểm tra gì (đọc từ [kernel/vm.c](kernel/vm.c) và [kernel/syscall.c](kernel/syscall.c))

| Hàm | Từ chối khi | **Không** kiểm tra |
| --- | --- | --- |
| `walkaddr()` (dòng 124) | `va ≥ MAXVA`; PTE không có; thiếu `PTE_V`; thiếu `PTE_U` | quyền ghi |
| `copyin()` (425) | `walkaddr` trả 0 ở bất kỳ trang nào trong vùng | `p->sz`; `PTE_W` |
| `copyout()` (387) | `va0 ≥ MAXVA`; không có PTE; **thiếu `PTE_W`**; rồi `walkaddr` trả 0 | `p->sz` |
| `copyinstr()` (451) | `walkaddr` trả 0; hoặc không gặp `'\0'` trong `max` byte | `p->sz` |
| `fetchaddr()` (syscall.c:12) | `addr ≥ p->sz` hoặc `addr+8 > p->sz` (cả hai vế để chống tràn), rồi `copyin` lỗi | — |

Hai điểm dễ bị hỏi: **chỉ `copyout` kiểm tra `PTE_W`** (vì nó mới ghi vào bộ nhớ user), và **chỉ `fetchaddr` kiểm tra `p->sz` một cách tường minh**; các hàm còn lại dựa hoàn toàn vào page table.

### 3.3 Hai ví dụ trong source

`sys_fstat` → `filestat` (dòng 111 của sysfile.c, dòng 88 của file.c): `argaddr(1,&st)` chỉ nhặt địa chỉ; việc chép thật là `copyout(p->pagetable, addr, &st, sizeof(st))`, và `-1` nếu lỗi. Giá trị `fd` sai cho kết quả `-1` mà **không hề đụng tới con trỏ**.

`sys_exec` (dòng 435 của sysfile.c) kết hợp cả bốn hàm: `argstr(0,path,MAXPATH)` lấy đường dẫn; `argaddr(1,&uargv)` lấy địa chỉ mảng; trong vòng lặp, `fetchaddr(uargv+8*i,&uarg)` đọc từng con trỏ, `kalloc()` cấp một trang cho từng chuỗi và `fetchstr(uarg,argv[i],PGSIZE)` chép chuỗi vào đó. Có ba lối thoát lỗi (vượt `MAXARG`, `fetchaddr` lỗi, `kalloc`/`fetchstr` lỗi), và nhãn `bad:` giải phóng các trang đã cấp trước khi trả `-1`.

### 3.4 Kết quả chạy thật: 29 kiểm tra con trỏ, 0 lỗi ([log](nguoi3/logs/05_con_tro_xau.txt))

| Gọi với đối số xấu | Kết quả | Lý do (hàm chặn) |
| --- | --- | --- |
| `fstat(fd, 0)` | `-1` | địa chỉ 0 là trang code, không có `PTE_W` (`copyout`) |
| `fstat(fd, 0xFFFF…F)` | `-1` | `≥ MAXVA` |
| `fstat(fd, sz)` (sz căn trang) | `-1` | trang chưa ánh xạ |
| `fstat(fd, guard)` | `-1` | trang đệm dưới stack, không có `PTE_U` |
| `fstat(fd, TRAPFRAME)` | `-1` | trang có `PTE_W` nhưng **không có `PTE_U`** |
| `write(file, TRAMPOLINE, 4)`, `read(fd, TRAMPOLINE, 4)` | `-1` | không có `PTE_U` |
| `read(fd, 0, 100)`, `read(fd, 0xFFFF…F, 100)` | `-1` | `copyout` lỗi → `readi` trả `-1` |
| `write(file, 0xFFFF…F, 10)`, `write(file, guard, 4)` | `-1` | `copyin` lỗi → `writei` trả thiếu byte → `filewrite` trả `-1` |
| `pipe(0)`, `pipe(0xFFFF…F)` | `-1`, **không rò fd** | `copyout` lỗi; `sys_pipe` đóng hai fd vừa cấp (open kế tiếp vẫn nhận đúng số cũ) |
| `exec(0xFFFF…F, argv)` | `-1` | `argstr` → `copyinstr` |
| `exec("echo", 0xFFFF…F)` | `-1` | `fetchaddr` |
| `exec("echo", {…, 0xFFFF…F, 0})` | `-1` | `fetchstr` → `copyinstr` |
| `exec("echo", 40 con trỏ không NULL)` | `-1` | vượt `MAXARG = 32` |
| `wait(0xFFFF…F)` | `-1`, con **chưa bị thu hồi** | `copyout` lỗi trước `freeproc`; `wait(&st)` lần sau vẫn trả đúng pid và status |

### 3.5 Những điều thực nghiệm cho thấy mà dễ nói sai

| Quan sát | Giải thích |
| --- | --- |
| `fstat` vào vùng vắt qua cuối trang map: trả `-1` nhưng **8/8 byte đầu đã bị ghi** | `copyout` chép từng trang, lỗi ở trang sau thì phần trước đã nằm trong bộ nhớ user. Không nguyên tử. |
| `write(pipe, bad, 10)` và `write(console, bad, 10)` trả **`0`**, không phải `-1` | `pipewrite` và `consolewrite` dừng (`break`) và trả số byte đã chép (0). Chỉ `filewrite` trên file thường đổi thành `-1`. |
| `write(file, sz+100, 4)` **thành công** (trả 4) dù địa chỉ nằm ngoài `p->sz` | `copyin` chỉ nhìn page table; trang cuối còn được map nguyên cả trang nên vẫn đọc được. Ranh giới của `copyin` là **độ chi tiết theo trang**, không phải `sz`. |
| `exec` với `argv` đặt tại `sz-4` (trong trang đã map, 8 byte toàn 0) → `-1` | Chính kiểm tra `p->sz` trong `fetchaddr` chặn. Nếu bỏ nó, `copyin` đọc được `argv[0] = NULL` và `exec` chạy với `argc = 0`. |
| `fstat(fd, 0)` bị từ chối | Nếu bỏ kiểm tra `PTE_W`, lệnh này **ghi đè code của chính chương trình** (xem đột biến M4, mục 6.3). |

---

## 4. Giá trị `-1` và `0` được in thế nào

Dòng in trong [`syscall()`](kernel/syscall.c) (dòng 146):

```c
p->trapframe->a0 = syscalls[num]();
if(p->trace_mask & (1U << num))
  printf("%d: syscall %s -> %ld\n", p->pid, syscall_names[num], (long)p->trapframe->a0);
```

Chuỗi biến đổi của `-1`: handler `return -1` (kiểu `uint64`) → mẫu bit `0xFFFFFFFFFFFFFFFF` nằm trong `a0` → `printf("%ld", …)` đi nhánh `c0=='l' && c1=='d'` → `printint(…, 10, 1)` với `sign = 1`, nhận đối số kiểu `long long` nên mẫu bit đó là `-1` → in `-` rồi chữ số `1`.

Tôi thử các định dạng khác trên một kernel tạm (không đưa vào repo) để thấy cái gì quyết định:

| Định dạng của `a0 = 0xFFFF…F` | In ra | Nhận xét |
| --- | --- | --- |
| `%ld` (có và không ép `(long)`) | `-1` | Cả hai đều ra `-1`: điều quyết định là nhánh **có dấu** của `%ld`; phép ép chỉ nêu rõ ý định. |
| `%d` với `(int)` | `-1` | Đúng với `-1` nhưng cắt 32 bit, sai với giá trị lớn như địa chỉ `sbrk`. |
| `%lx` | `ffffffffffffffff` | Mẫu bit thật. |
| `%lu` | ra chuỗi **hỏng** (`…l6744073709551615` kèm byte lạ) | Số `18446744073709551615` có 20 chữ số mà `printint` chỉ có `char buf[16]`; nên đừng in `-1` dạng không dấu. |

Giá trị trong log thật ([log](nguoi3/logs/03_gia_tri_tra_ve.txt)), chạy `trace 2403936 p3test ret`:

| Lời gọi | In ra | Ý nghĩa |
| --- | --- | --- |
| `open("/no/such/file")` | `open -> -1` | lỗi |
| `open("README")` | `open -> 3` | **file descriptor** (0,1,2 đã dùng), không phải PID |
| `read(fd, buf, 0)` / `read` trên file rỗng | `read -> 0` | không có byte nào / **EOF** |
| `read(99, …)` | `read -> -1` | fd sai |
| `close(99)` / `close(fd)` | `-1` / `0` | lỗi / thành công |
| `kill(9999)`, `chdir("/no/…")`, `dup(99)`, `unlink("/no/…")` | `-1` | lỗi |
| `unlink("p3empty")` | `0` | thành công |
| `getpid()`, `sleep(0)` | `> 0`, `0` | pid; thành công |

Nên nhớ ba ngữ nghĩa khác nhau của cùng con số: `0` là *thành công* với `close/unlink/trace/sleep`, là *EOF* với `read`, và là *tiến trình con* với `fork`; `exec -> 3` là `argc`. Số hiệu không hợp lệ không đi qua trace: kernel in `PID tên: unknown sys call N` và trả `-1` (đã chạy với `0`, `23`, `99`).

---

## 5. Mask nào kích hoạt syscall nào

Quy tắc: syscall có số `n` được in khi `mask & (1U << n) != 0`. Mask một bit là `1 << n`; ghép nhiều syscall bằng OR.

Bảng dưới do script sinh ra bằng cách chạy `trace <1<<n> p3test seq` cho từng `n` và kiểm tra **chỉ** tên đó xuất hiện ([`02_bang_mask.md`](nguoi3/logs/02_bang_mask.md)):

| n | mask | syscall | n | mask | syscall |
| --- | --- | --- | --- | --- | --- |
| 1 | 2 | fork | 12 | 4096 | sbrk |
| 2 | 4 | exit — **không bao giờ có dòng log** | 13 | 8192 | sleep |
| 3 | 8 | wait | 14 | 16384 | uptime |
| 4 | 16 | pipe | 15 | 32768 | open |
| 5 | 32 | read | 16 | 65536 | write |
| 6 | 64 | kill | 17 | 131072 | mknod |
| 7 | 128 | exec | 18 | 262144 | unlink |
| 8 | 256 | fstat | 19 | 524288 | link |
| 9 | 512 | chdir | 20 | 1048576 | mkdir |
| 10 | 1024 | dup | 21 | 2097152 | close |
| 11 | 2048 | getpid | 22 | 4194304 | trace |

Các phép thử bổ sung đều đạt:

- `32 + 2097152 = 2097184` → chỉ `read` và `close`.
- `2147483647` → đủ 21 tên, trừ `exit`.
- `0`, `1` (bit 0, không có syscall số 0), `8388608` (bit 23), `1073741824` (bit 30) → không có dòng nào.
- `exit` không có dòng vì `sys_exit()` gọi `exit()` và không bao giờ quay về `syscall()`; dòng in nằm *sau* handler.

Các lệnh ở §6 của ghi chú đều chạy lại và khớp ([log](nguoi3/logs/01_lenh_muc6.txt)). Riêng `trace 128 no_such_program` in `exec -> -1` rồi `trace: exec failed`, đúng với phỏng đoán trong bộ vấn đáp. Tổng byte `read` của `trace 32 grep hello README` là `1023+971+298 = 2292` (kích thước README), `read -> 0` là EOF.

---

## 6. Kiểm thử cách ly và kế thừa

### 6.1 Các kịch bản (`p3test inh`, [log](nguoi3/logs/07_cach_ly_ke_thua.txt))

| | Kịch bản | Kỳ vọng | Quan sát (PID thật) |
| --- | --- | --- | --- |
| A | con gọi `trace`, cha không | log của con, **không** có của cha | `5: getpid` có, `4:` không |
| B | cha `trace`, rồi fork; con `trace(0)` | con log trước `trace(0)`, hết log sau; cha **vẫn** log | `6:` một dòng, `4:` một dòng |
| C | cha `trace(getpid)`, fork, rồi cha đổi sang `trace(uptime)` | con giữ mask cũ (chỉ `getpid`); cha chỉ `uptime` | `7: getpid`; `4: uptime` |
| D | cha → con → cháu | cháu cũng bị trace | `9: getpid` |
| E | con `trace` rồi `exec` | mask và PID giữ nguyên sau `exec` | hai dòng `getpid` cùng PID 10 |
| F | con trace rồi thoát; con mới | con mới không bị trace | `12:` không có dòng |
| G | hai anh em, một bên `trace` | bên kia không bị ảnh hưởng | `14:` có, `13:` không |

C chứng minh `fork` **sao chép giá trị** chứ không chia sẻ. B chứng minh con tắt không làm cha tắt. A và G chứng minh mask thuộc `struct proc` chứ không phải biến chung.

### 6.2 Thứ tự đồng bộ

Để log không phụ thuộc lịch chạy, các kịch bản đồng bộ bằng `wait()` hoặc `pipe` (C và G). Chương trình dùng `write` để in nhãn nhưng chỉ bật bit `getpid`/`uptime`, nên không tự tạo log nhiễu.

### 6.3 Bộ test có bắt được lỗi không? (kiểm thử đột biến, [log](nguoi3/logs_dot_bien/dot_bien.txt))

Tôi cố ý phá từng chỗ trong một bản sao rồi chạy lại toàn bộ:

| Đột biến | Kết quả | Mục bắt được |
| --- | --- | --- |
| M1: `fork()` không chép mask | 51/54 | B, C, D |
| M2: `sys_trace` đặt mask cho **mọi** tiến trình | nhiều mục FAIL; chạy không hết vì mọi tiến trình đều in log | §6, A, B, C |
| M3: `fetchaddr` bỏ kiểm tra `p->sz` | 53/54 | `exec` với argv ở `sz-4` |
| M4: `copyout` bỏ kiểm tra `PTE_W` | 52/54 | `fstat(fd,0)` ghi đè code → `usertrap(): unexpected scause 0x2` |
| M5: bỏ `trace_mask = 0` ở `allocproc()` và `freeproc()` | **54/54 vẫn đạt** | — |
| M6: in log **trước** handler | 40/54 | giá trị trả về sai, `exit` hiện ra, `trace(0)` sai |

**M5 là kết quả đáng trình bày.** Việc reset ở `allocproc()`/`freeproc()` **không quan sát được từ chương trình user**, vì `fork()` luôn ghi đè mask bằng giá trị của cha ngay sau khi cấp phát. Vậy đó là bước phòng thủ, không phải điều kiện tối thiểu; điều này khớp với câu 23 trong bộ vấn đáp. Đừng khẳng định “test chứng minh reset là bắt buộc”.

---

## 7. Chạy lại bộ kiểm thử

```bash
# 1. chép p3test vào repo và thêm vào UPROGS (xem nguoi3/Makefile.patch)
cp nguoi3/p3test.c user/p3test.c
patch -p1 < nguoi3/Makefile.patch          # thêm dòng  $U/_p3test\  sau $U/_trace\
make fs.img kernel/kernel

# 2. chạy toàn bộ (cần qemu-system-riscv64 trong PATH)
cp nguoi3/xv6run.py nguoi3/run_p3_tests.py .
python3 run_p3_tests.py --cpus 3 --log-dir p3-logs
```

Hoặc gõ tay trong `make qemu`: `p3test ptr`, `p3test args`, `p3test inh`, `p3test sys99`, `trace 2097184 p3test seq`.

Lưu ý khi đóng gói nộp bài: `p3test` là công cụ phụ của Người 3, không nằm trong yêu cầu của PDF. Nhóm nên quyết định có đưa vào bản vá hay không, hoặc chỉ nộp kèm làm minh chứng.

---

## 8. Hỏi–đáp luyện phỏng vấn cho Người 3

**1. “`argint(0, &mask)` — số 0 là gì?”** Là chỉ số đối số thứ nhất, tức `a0`, không phải giá trị mask. `argraw(0)` đọc `p->trapframe->a0`. Mở: `argraw()`, `argint()` trong [syscall.c](kernel/syscall.c).

**2. “Nếu user truyền số 64 bit, `argint` làm gì?”** Cắt còn 32 bit thấp (`*ip = argraw(n)`). Đã chạy: `a0 = 0xFFFFFFFF00000800` cho mask `2048`. `argaddr` mới giữ nguyên 64 bit.

**3. “Vì sao `trace` không cần `copyin`?”** Mask là một số nguyên nằm trong thanh ghi, không có vùng nhớ user nào để đọc hay ghi. `&mask` là biến cục bộ trên stack kernel, không phải con trỏ user.

**4. “`argaddr` có kiểm tra địa chỉ hợp lệ không?”** Không; comment trong source nói rõ việc kiểm tra thuộc `copyin`/`copyout`. `argaddr` chỉ trả về giá trị thanh ghi.

**5. “Vì sao kernel không dùng `*addr` trực tiếp?”** Địa chỉ ảo của user chỉ có nghĩa qua page table của tiến trình, và nó không đáng tin: có thể chưa map, chỉ-đọc, là trang đệm, trampoline, hay ≥ `MAXVA`. Bảng ở [§3.4](#34-kết-quả-chạy-thật-29-kiểm-tra-con-trỏ-0-lỗi-log) cho thấy từng trường hợp bị chặn.

**6. “`copyin` và `copyout` khác nhau gì về kiểm tra?”** `copyout` kiểm tra thêm `PTE_W` vì nó ghi vào bộ nhớ user (chặn ghi đè code). `copyin` chỉ cần trang hợp lệ và có `PTE_U`. Mở: [vm.c](kernel/vm.c) dòng 387 và 425.

**7. “`fetchaddr` kiểm tra gì mà `copyin` không?”** `p->sz`, và cả hai vế `addr >= sz` lẫn `addr+8 > sz` để chống tràn số. Đã chạy: `argv` ở `sz-4` bị từ chối dù `copyin` đọc được.

**8. “`sys_exec` vì sao `kalloc` cho từng đối số?”** Mỗi chuỗi user được chép vào một trang kernel riêng (`fetchstr(uarg, argv[i], PGSIZE)`) để `exec()` đọc an toàn sau khi thay page table. Mọi lối lỗi đi qua `bad:` để `kfree` các trang đã cấp.

**9. “`fstat` hỏng giữa chừng thì sao?”** `filestat` trả `-1`, nhưng `copyout` không nguyên tử: đã quan sát 8/8 byte đầu được ghi trước khi báo lỗi.

**10. “`write` vào địa chỉ xấu trả gì?”** Phụ thuộc loại file: `-1` với file thường, `0` với pipe và console, vì `pipewrite`/`consolewrite` trả số byte đã chép. Đã chạy cả ba.

**11. “`-1` in ra thế nào?”** Handler trả `uint64` toàn bit 1; `%ld` đi nhánh có dấu của `printint` nên ra `-1`. Cả khi bỏ phép ép `(long)` vẫn ra `-1`. `%lu` thì sai vì `printint` chỉ có buffer 16 ký tự.

**12. “Mask nào bật syscall nào, và vì sao không thấy `exit`?”** Bit `n` chọn syscall số `n`; `32 = 1<<5 = read`, `2097184 = read|close`. `exit` không quay về dispatcher nên không có dòng log.

**13. “Làm sao biết bài thật sự cách ly và kế thừa?”** Bảng A–G ở [§6.1](#61-các-kịch-bản-p3test-inh-log) và kiểm thử đột biến M1/M2: bỏ chép mask hoặc dùng mask chung thì test đỏ.

**14. “Việc đặt mask về 0 ở `allocproc` có test được không?”** Không từ user: M5 vẫn 54/54, vì `fork()` ghi đè mask bằng giá trị của cha. Đó là phòng thủ.

---

## 9. Kịch bản trình bày 3–4 phút (nối tiếp Người 2)

> “Sau khi dispatcher tra `syscalls[num]`, handler của em chạy. `sys_trace` lấy đối số bằng `argint(0, &mask)`: số 0 là chỉ số đối số thứ nhất, `argraw` đọc `a0` trong trapframe và `argint` cắt còn 32 bit. Em đã chạy thử với `a0` có nửa cao toàn 1 và kernel vẫn chỉ thấy mask 2048. Mask là số nguyên nên không cần sao chép bộ nhớ.
>
> Khác với trace, `fstat` và `exec` nhận con trỏ. `argaddr` chỉ nhặt giá trị, không kiểm tra. Việc chép phải qua `copyout`/`copyin`/`copyinstr`, vì địa chỉ user chỉ có nghĩa qua page table của tiến trình và không đáng tin. Em đã gọi 29 trường hợp con trỏ xấu: địa chỉ 0, địa chỉ ≥ MAXVA, trang đệm, trampoline, vùng vắt qua ranh giới trang. Tất cả đều trả `-1`. `copyout` còn chặn trang chỉ-đọc nhờ `PTE_W`; bỏ kiểm tra đó thì `fstat(fd, 0)` ghi đè code của chính chương trình. Và `fetchaddr` kiểm tra `p->sz` riêng, còn `copyin` chỉ nhìn page table.
>
> Giá trị trả về: `-1` là mẫu bit toàn 1, `printf %ld` đi nhánh có dấu nên in `-1`; `open -> 3` là fd, `read -> 0` là EOF, `exec -> 3` là argc. Mask `1<<n` chọn syscall `n`, em đã chạy cả 22 bit và chỉ đúng tên đó hiện ra; `exit` không bao giờ hiện.
>
> Cuối cùng em kiểm cách ly và kế thừa bằng bảy kịch bản A–G, và cố ý phá kernel để xem test có đỏ không: bỏ chép mask ở `fork` thì B, C, D đỏ; dùng mask chung thì A và G đỏ. Một điều trung thực: việc đặt mask về 0 ở `allocproc` thì test không thấy được, vì `fork` luôn ghi đè.”

Demo nhanh khi cần:

```text
$ trace 32 grep hello README          # chỉ read: 1023, 971, 298, 0
$ trace 2097184 grep hello README     # chỉ read và close
$ p3test ptr                          # 29 PASS, 0 FAIL
$ p3test inh                          # A–G, đọc PID trong log
```

---

## 10. Điều nên chỉnh hoặc lưu ý trong tài liệu hiện có

Các điểm dưới đây tôi tìm thấy khi đối chiếu; không điểm nào làm sai hành vi của bài, nhưng có thể bị hỏi.

1. **Câu 20 của [Lab0_Van_Dap.md](Lab0_Van_Dap.md)** nói phép ép `(long)` giúp in lại `-1`. Thực nghiệm cho thấy bỏ phép ép vẫn in `-1`, vì `printint` nhận `long long` ở nhánh có dấu. Nên nói: *điều quyết định là dùng `%ld` (có dấu)*; phép ép chỉ làm rõ ý định.
2. **Comment của `argstr()`** trong [syscall.c](kernel/syscall.c) ghi “length (including nul)”, nhưng `fetchstr` trả `strlen(buf)`, **không** tính NUL. Đây là comment sẵn có của xv6, đừng dẫn nó làm chứng cứ.
3. **Repo biên dịch với `-DLAB_SYSCALL`**, nên `uvmalloc()` bỏ `memset(mem, 0, …)` (phục vụ bài `attack`). Hệ quả: biến `static` chưa khởi tạo và heap mới có thể chứa rác. Test của tôi phải tự gán `fails = 0` và tự `memset` vùng heap trước khi dùng; ai viết chương trình user thử nghiệm cũng cần lưu ý điều này.
4. Bảng “kết quả dự kiến” ở mục G của Lab0_Van_Dap.md nay đã được chạy: các lệnh có mask `32`, `2147483647`, không trace, `0`, `2097184`, `128 no_such_program` khớp. Lệnh `trace 2 usertests forkforkfork` tôi chỉ chạy đến những dòng `fork` đầu tiên (các PID con gọi `fork` liên tiếp), không chờ đến `ALL TESTS PASSED`; kết quả đầy đủ vẫn là của ghi chú ban đầu.

**Giới hạn.** Chưa chạy `grade-lab-syscall`. Chưa thử: chuỗi `argstr` không có NUL trong `max` byte (chỉ đọc code `copyinstr`), mask bit 31 qua dòng lệnh (`atoi` tràn số), và việc `walkaddr` chặn địa chỉ kernel ngoài trampoline/trapframe (chỉ đọc code). Kết quả QEMU có thể khác số PID/byte trên máy khác, nhưng các quan hệ (có/không có log, `-1`/`0`) không đổi.
