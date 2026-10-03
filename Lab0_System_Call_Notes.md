# Lab 0 — System Call: `trace` trong xv6

Tài liệu này đi theo thứ tự các mục của [`Lab0_System_Call.pdf`](Lab0_System_Call.pdf). Phần thực hành của đề PDF là **Trace system call**; trang tham khảo MIT còn có bài `sysinfo`, nhưng PDF không yêu cầu bài đó. Các số PID và số byte `read` trong ví dụ có thể thay đổi theo lần chạy và nội dung `README`.

Để luyện trình bày, xem [35 câu hỏi vấn đáp kèm câu trả lời, source và kịch bản cho ba người](Lab0_Van_Dap.md).

Để học từ đầu, đọc [giải thích nền tảng xv6 và toàn bộ luồng trace, kèm mô hình, bảng, source và dẫn trang sách](Lab0_Giai_Thich_Tu_Nen_Tang.md).

## 1. General rule — Quy định chung

Nhóm tối đa ba sinh viên. PDF quy định các bài làm giống nhau sẽ bị chấm 0 cho **toàn bộ buổi thực hành**, kể cả khi những bài khác có điểm. Mỗi thành viên phải hiểu phần mình làm và toàn bộ luồng system call vì mục 3 có phỏng vấn trực tiếp.

## 2. Submission — Sản phẩm nộp

Theo PDF, nộp trên Moodle một tệp `StudentID1_StudentID2_StudentID3.zip` với mã số tăng dần, gồm: báo cáo PDF ngắn nêu hiểu biết/vướng mắc (không chép toàn bộ source), bản vá diff, và bản source xv6 đã `make clean`. Chưa tạo tệp nộp vì chưa có mã số sinh viên và nội dung báo cáo cá nhân; tài liệu này là ghi chú học và review, không thay thế báo cáo PDF ngắn. Có thể tạo bản vá bằng `git diff` sau khi xác nhận các thay đổi cần nộp; trong repo hiện còn có thay đổi `.idea` và `.gitignore` từ trước, cần chọn đúng tệp đồ án khi đóng gói.

## 3. Demo interviews — Điều cần tự giải thích được

`trace` được gọi trước `exec`; bit thứ `n` của mask chọn syscall số `n`; mask thuộc riêng `struct proc`; `fork` sao chép mask sang con; `exec` thay ảnh bộ nhớ nhưng vẫn là cùng tiến trình nên giữ mask. Dòng log được in sau khi hàm xử lý đã trả về, ngay trước lúc quay về user space. `trace` có thể tự xuất hiện trong log khi bật bit `SYS_trace`.

## 4. How to add a new System call in xv6

Ví dụ `hello` trong PDF minh họa đủ các điểm nối giữa user và kernel. Bản xv6 của repo dùng kiểu trả về `uint64` cho hàm `sys_*`, khác chữ ký `int` trong ví dụ đơn giản của PDF. Với `trace`, các điểm nối là:

| Tệp | Thay đổi | Lý do |
| --- | --- | --- |
| `kernel/syscall.h` | `SYS_trace = 22` | Số hiệu mới, đứng sau `SYS_close = 21`; là chỉ số của bảng dispatch và bit trong mask. |
| `user/user.h` | Khai báo `int trace(int)` | Chương trình user biên dịch được lời gọi. |
| `user/usys.pl` | `entry("trace")` | `make` sinh `user/usys.S`: nạp `SYS_trace` vào `a7`, chạy `ecall`, rồi `ret`. Không sửa tệp `.S` sinh tự động. |
| `kernel/syscall.c` | Khai báo `sys_trace`, nối vào `syscalls[]` | Dispatcher tìm đúng hàm kernel theo số hiệu. |
| `kernel/sysproc.c` | Cài `sys_trace()` | Đọc mask bằng `argint(0, &mask)` và lưu vào tiến trình hiện tại. |
| `kernel/proc.h` | Thêm `trace_mask` vào `struct proc` | Cấu hình thuộc riêng từng tiến trình. |
| `kernel/proc.c` | Khởi tạo/xóa mask; sao chép khi `fork()` | Không rò trạng thái qua slot `proc` tái sử dụng và cho con kế thừa trace. |
| `user/trace.c` | Dùng `trace(mask)` rồi `exec(command, argv)` | Công cụ user để chạy lệnh được theo dõi; kiểm tra giới hạn `MAXARG`, trả lỗi nếu `exec` thất bại. |
| `Makefile` | Thêm `$U/_trace` vào `UPROGS` | Đưa chương trình vào ảnh hệ thống tệp để shell xv6 chạy được. |

Đường đi đầy đủ của một lời gọi là:

```text
user/trace.c: trace(mask)
  → user/usys.S: a7 = SYS_trace; ecall
  → kernel/trampoline.S: uservec, lưu thanh ghi vào trapframe
  → kernel/trap.c: usertrap(), tăng epc qua lệnh ecall
  → kernel/syscall.c: syscall(), lấy a7 và tra syscalls[]
  → kernel/sysproc.c: sys_trace(), argint đọc a0 đã lưu
  → kernel/syscall.c: đặt kết quả vào trapframe->a0, in log nếu bit được bật
  → usertrapret()/userret: khôi phục thanh ghi, sret về user mode
```

`a0` chứa đối số thứ nhất lúc vào kernel và chứa giá trị trả về lúc quay ra; `a7` chứa số hiệu syscall. `trapframe` là nơi lưu ngữ cảnh thanh ghi của tiến trình qua trap. `ecall` là cửa vào kernel do CPU kiểm soát, vì mã user không được trực tiếp gọi hàm kernel hoặc tự truy cập dữ liệu kernel.

## 5. Arguments and return data — Đối số và dữ liệu trả về

`argint(0, &mask)` trong `sys_trace` đi qua `argraw(0)` để đọc `trapframe->a0`. Mask chỉ là một số nguyên 32 bit nên không có con trỏ user và không cần `copyin` hay `copyout`. Sau khi `sys_trace` trả `0`, dispatcher lưu kết quả vào `trapframe->a0` để stub user nhận được.

Với syscall có con trỏ, không được giải tham chiếu trực tiếp địa chỉ user trong kernel. `argaddr()` lấy giá trị địa chỉ; `fetchaddr()`/`fetchstr()` cùng `copyin()`/`copyinstr()` đọc qua page table của tiến trình; `copyout()` ghi ngược lại. Ví dụ theo PDF: `sys_fstat()` trong `kernel/sysfile.c` chuyển địa chỉ cấu trúc `stat` đến `filestat()` trong `kernel/file.c`, nơi `copyout()` chép dữ liệu sang user. `sys_exec()` trong `kernel/sysfile.c` lấy chuỗi đường dẫn và mảng tham số user qua các hàm kiểm tra/chép phù hợp. Phân biệt này là yêu cầu cách ly địa chỉ, tránh lỗi hoặc con trỏ giả mạo làm kernel đọc sai bộ nhớ.

## 6. Requirements — Trace system call

### Danh sách yêu cầu cần kiểm tra trước khi nộp

| Nguồn | Yêu cầu cụ thể | Nơi hiện thực / cách tự kiểm |
| --- | --- | --- |
| PDF §6 | Bắt đầu ở nhánh `syscall`, chạy `make clean` trước khi làm bài | Repo hiện ở nhánh `syscall`; đây là bước chuẩn bị môi trường, không phải một tính năng của `trace`. |
| PDF §6 | Đọc Chapter 2 và Chapter 4 §§4.3–4.4 của sách; đọc `user/usys.S` (được sinh từ `usys.pl`), `user/user.h`, `kernel/syscall.c`, `kernel/syscall.h`, `kernel/proc.h`, `kernel/proc.c` | Chia đọc ở Phụ lục A; mỗi người phải giải thích được sơ đồ gọi syscall ở §4 tài liệu này. |
| PDF §6 | `trace(mask)` nhận một số nguyên; bit ứng với số hiệu syscall quyết định có in log hay không | `sys_trace()` lấy `argint`; `syscall()` kiểm tra bit. Thử mask `32` chỉ thấy `read`. |
| PDF §6 | In một dòng khi syscall sắp trả về, gồm **tên** và **giá trị trả về** | `kernel/syscall.c` in sau khi gọi `syscalls[num]()`, dùng `syscall_names[]` và `trapframe->a0`. |
| PDF §6 | Chỉ bật trace cho tiến trình gọi, không ảnh hưởng tiến trình khác | `trace_mask` thuộc `struct proc`; thử `grep` riêng không có log. |
| PDF §6 | Công cụ `user/trace.c`: `argv[1]` là mask; từ `argv[2]` là tên chương trình và đối số; gọi `trace()` rồi `exec()` | `trace 32 grep hello README`; kiểm tra `MAXARG` và lỗi `exec`. |
| PDF §6 | Nối đủ prototype, stub, số hiệu, kernel handler, bảng tên và mục `$U/_trace` trong `UPROGS` | Đối chiếu bảng tệp ở §4; `make fs.img` phải biên dịch được. |
| Trang MIT được PDF dẫn | Dòng log thêm PID; tiến trình con từ `fork()` kế thừa mask | `printf` in `p->pid`; `fork()` sao chép mask. Thử `trace 2 usertests forkforkfork`. |

PDF chỉ in `syscall read -> ...` trong ví dụ, còn trang MIT 2023 ghi `PID: syscall read -> ...` và yêu cầu con kế thừa mask. Bản làm theo phần chung của PDF và bổ sung hai chi tiết trên từ trang tham khảo. PDF chấm **một bài `trace` (10 điểm)**; `sysinfo` và câu hỏi GDB trên trang MIT không nằm trong yêu cầu nộp của PDF. Các con số byte và PID chỉ là ví dụ: trong repo này `README` có 2292 byte và lần chạy quan sát `1023 + 971 + 298`, không giống nội dung tệp của ví dụ PDF.

### Điều kiện và thiết kế

Bit `n` trong `mask` chọn syscall có `SYS_* = n`; vì vậy `32 = 1 << SYS_read = 1 << 5`, `2097152 = 1 << SYS_close`, và `2147483647` bật 31 bit thấp. Trong `kernel/syscall.c`, bảng `syscall_names[]` dùng cùng chỉ số với `syscalls[]`; chỉ khi số hiệu hợp lệ và bit tương ứng bật mới in `PID: syscall NAME -> RETURN`. Phép dịch dùng `1U` để làm việc trên bit không dấu. Giá trị trả về được đọc **sau** lời gọi thực, nên log phản ánh kết quả thực; trường hợp `-1` được in có dấu. `exit` bình thường không quay lại dispatcher, vì vậy thường không có dòng trace cho `exit`.

Mask nằm trong `struct proc`, không nằm trong biến toàn cục: các tiến trình độc lập không vô tình bị trace. `allocproc()` và `freeproc()` đặt lại mask để slot tiến trình tái sử dụng không giữ cấu hình cũ. `fork()` sao chép mask từ cha sang con, đúng yêu cầu trong trang MIT. `exec()` không tạo `struct proc` mới mà thay ảnh chương trình của tiến trình hiện có, nên mask tự tiếp tục có hiệu lực sau `exec` mà không cần thêm code trong `kernel/exec.c`. Nếu theo dõi mọi syscall, `trace()` tự bật bit 22 rồi trả `0`, nên dòng đầu là `syscall trace -> 0`.

### Ví dụ luồng `trace 32 grep hello README`

1. Shell tạo tiến trình con để chạy `_trace`.
2. `trace.c` đổi chuỗi `32` thành số, gọi syscall `trace(32)`; kernel ghi `p->trace_mask = 32`. Bit 22 tắt nên chính `trace` không in log.
3. `trace.c` tạo argv mới bắt đầu từ `grep`, rồi `exec("grep", ...)`. `exec` thành công giữ PID và mask; bit 7 tắt nên không có log `exec`.
4. `grep` mở `README`, gọi `read` nhiều lần. Mỗi lần `read` trả về, dispatcher thấy bit 5 bật và in số byte đọc; lần cuối trả `0` nghĩa là hết tệp (EOF).
5. Shell và các tiến trình khác không có mask đó, nên `grep hello README` chạy riêng không tạo log.

### Đã kiểm thử

`make -j2 fs.img` biên dịch thành công. Trong `make qemu` đã chạy:

| Lệnh | Kết quả quan sát |
| --- | --- |
| `trace 32 grep hello README` | Chỉ có các dòng `syscall read`, kết thúc bằng `read -> 0`. |
| `trace 2147483647 grep hello README` | Có `trace -> 0`, `exec -> 3`, `open -> 3`, các `read`, `close -> 0`. |
| `grep hello README` | Không có dòng `syscall`. |
| `trace 2 usertests forkforkfork` | Có nhiều PID khác nhau gọi `fork`, gồm `fork -> -1` khi hết slot; kết thúc `OK` và `ALL TESTS PASSED`. |

Đây là kiểm thử thủ công cho phần `trace` của PDF. Script `grade-lab-syscall` trong repo còn kiểm các mục ngoài PDF (`answers-syscall.txt`, `attack`, `time`) nên kết quả của toàn bộ script không đại diện riêng cho điểm Lab 0 này.

## 7. Grade — Đối chiếu tiêu chí

PDF chỉ có một bài `trace`, 10 điểm. Những điểm cần đối chiếu khi review: đúng số hiệu/stub/dispatch; chọn syscall đúng mask; in tên và giá trị trả về; chỉ áp dụng cho tiến trình bật trace và con của nó; chạy được công cụ `trace` với chương trình cùng tham số; không làm ảnh hưởng lời gọi thông thường.

## 8. Reference — Lý thuyết xv6 và nguồn đọc

Đề dẫn đến [MIT 6.1810 Lab: system calls (2023)](https://pdos.csail.mit.edu/6.1810/2023/labs/syscall.html). Trang đó yêu cầu đọc Chapter 2 và Sections 4.3–4.4 của sách xv6. Liên kết sách rev1 năm 2023 trên trang không tải được qua công cụ tra cứu ở thời điểm viết; đã đối chiếu các phần tương ứng trong [sách xv6 RISC-V rev4 (MIT, 2024)](https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf). Đây là bản xuất bản khác, nên số dòng ví dụ trong sách có thể khác repo này.

**Chapter 2 — tổ chức hệ điều hành.** OS chia sẻ CPU/tài nguyên giữa nhiều tiến trình (multiplexing), cách ly chúng bằng user mode, supervisor mode và page table, đồng thời cho phép tương tác có kiểm soát qua syscall, file descriptor, pipe. xv6 là kernel nguyên khối: các dịch vụ như process và file system cùng chạy trong kernel. Mỗi tiến trình có `struct proc` chứa trạng thái, page table, trapframe, tài nguyên mở và thông tin cần giữ qua syscall. Bài `trace` minh họa vì sao một thuộc tính của tiến trình đặt trong `struct proc`: tính riêng tư theo tiến trình, kế thừa có chủ đích qua `fork`, và tồn tại qua `exec`.

**Sections 4.3–4.4 — gọi syscall và đối số.** Theo quy ước RISC-V, các tham số đi qua `a0`–`a5`, số hiệu syscall qua `a7`; `ecall` tạo trap. Trampoline lưu thanh ghi, `usertrap` phân loại trap, dispatcher xác thực số hiệu và gọi hàm `sys_*`; kết quả được đưa về `a0`. Với đối số là địa chỉ, kernel phải dịch và kiểm tra qua page table trước khi đọc/ghi; `copyin`/`copyout` tạo ranh giới an toàn giữa hai không gian địa chỉ. Chính luồng này quyết định vị trí in log ở cuối `syscall()`: tại đó đã có **tên syscall, tiến trình hiện tại và giá trị trả về**.

**Liên hệ kiến thức môn Hệ điều hành.** `fork` tạo tiến trình mới với ngữ cảnh ban đầu sao chép từ cha; `exec` thay chương trình đang chạy trong cùng tiến trình; `read` trả số byte hoặc `0` tại EOF; `-1` thường biểu thị lỗi. `trace` là công cụ quan sát giao diện user–kernel, cho thấy cùng một lệnh user có thể phát sinh nhiều syscall và việc cách ly trạng thái theo tiến trình ngăn một công cụ debug làm thay đổi quan sát của tiến trình khác.

## Phụ lục A — Chia việc học và giải thích cho nhóm ba người

Đây là cách **chia phần nghiên cứu sâu**, không chia thành ba phần code độc lập. PDF §3 nói việc chấm dựa trên mức hiểu code của từng thành viên. Trước khi phỏng vấn, cả ba đều cần đọc lại các mục §4–§6 của ghi chú này và đi được toàn bộ đường `trace()` → `ecall` → `sys_trace()` → log → quay về user. Các tệp dưới đây là source liên quan cần đọc cho bài này; không cần đọc mọi driver và toàn bộ xv6 để hiểu riêng `trace`.

| Người phụ trách | Sách cần đọc kỹ | Source cần đọc và ghi chú | Phải giải thích được |
| --- | --- | --- | --- |
| **Người 1 — tiến trình và chương trình user** | Toàn bộ Chapter 2, chú ý mục 2.2 (user/supervisor), vòng đời process, `fork`/`exec` | Đọc `kernel/proc.h`, luồng `allocproc()` → `fork()` → `freeproc()` trong `kernel/proc.c`, `kernel/exec.c`, `user/trace.c`, `user/grep.c`, `Makefile` phần `UPROGS`/`fs.img` | Vì sao mask đặt trong `struct proc`, khởi tạo/xóa lúc nào, con nhận mask ra sao, vì sao `exec` giữ mask và PID, vì sao `grep` gọi nhiều `read`. |
| **Người 2 — đường vào/ra kernel và phân phối syscall** | Chapter 4 §4.3; đọc thêm phần trap đầu Chapter 4 để hiểu §4.3 | Đọc `user/user.h`, `user/usys.pl` và `user/usys.S` sau khi build, `kernel/syscall.h`, toàn bộ `kernel/syscall.c`, đường `uservec`/`userret` trong `kernel/trampoline.S`, `usertrap()`/`usertrapret()` trong `kernel/trap.c`, `user/initcode.S` | Vai trò `a7`, `a0`, `ecall`, `trapframe`, `epc += 4`, bảng `syscalls[]` và `syscall_names[]`; vì sao in sau khi handler trả về và trước khi trở lại user. |
| **Người 3 — đọc đối số, ranh giới bộ nhớ, kiểm thử** | Chapter 4 §4.4; xem lại §4.3 để nối với phần của Người 2 | Đọc `sys_trace()` trong `kernel/sysproc.c`, `argraw()`/`argint()`/`argaddr()`/`fetchaddr()`/`fetchstr()` trong `kernel/syscall.c`, `sys_fstat()`/`sys_exec()` trong `kernel/sysfile.c`, `filestat()` trong `kernel/file.c`, `copyin()`/`copyout()`/`copyinstr()` trong `kernel/vm.c`; đối chiếu lệnh QEMU ở §6 | Vì sao `trace` chỉ cần `argint`, syscall có con trỏ phải dùng `copyin`/`copyout`, giá trị `-1` và `0` được in thế nào, mask nào kích hoạt syscall nào, kiểm thử cách ly và kế thừa. |

### Trình tự học để tự suy ra code

1. **Cả nhóm đọc đề:** một người đọc từng câu của PDF §6, hai người còn lại chỉ ra tệp hoặc ca kiểm thử tương ứng trong bảng yêu cầu ở trên. Ghi riêng điều PDF yêu cầu và điều chỉ có trên trang MIT.
2. **Đọc sách và source theo bảng:** với mỗi hàm, ghi bốn điều: ai gọi nó, dữ liệu đầu vào ở đâu, nó thay đổi trạng thái gì, nó trả về đâu. Ví dụ `sys_trace()` được dispatcher gọi; `argint` lấy mask từ `a0` đã lưu; hàm cập nhật `myproc()->trace_mask`; trả `0` cho `trapframe->a0`.
3. **Ghép luồng trên bảng hoặc giấy:** Người 1 kể từ shell đến `trace()` và `exec()`; Người 2 kể từ stub `ecall` đến dispatcher và quay về; Người 3 chen vào chỗ đọc `mask`, giải thích kiểm tra bit và đường truyền giá trị trả về. Đổi vai để từng người kể được cả ba đoạn.
4. **Tự tái tạo quyết định cài đặt:** từ yêu cầu “chỉ tiến trình này” suy ra trường trong `struct proc`; từ “con cũng trace” suy ra sao chép trong `fork()`; từ “tên và return value trước khi quay về” suy ra bảng tên và `printf` đặt sau handler trong `syscall()`; từ “chạy chương trình khác” suy ra `trace()` trước `exec()` ở user.
5. **Đối chiếu chạy thật:** dùng ba lệnh ví dụ của PDF và một lệnh `trace 2 usertests forkforkfork`. Tự tính `1 << SYS_read = 32`; giải thích tổng số byte `read` bằng kích thước tệp hiện tại và `read -> 0` là EOF. Không học thuộc PID hoặc số byte của mẫu.

### Câu hỏi vấn đáp để kiểm tra chéo

- Nếu bỏ `entry("trace")` khỏi `usys.pl`, code user thiếu gì? Nếu có stub nhưng quên `[SYS_trace]`, lỗi xuất hiện ở đâu?
- Tại sao `trace(32)` không in chính `trace` và `exec`, trong khi mask `2147483647` lại in?
- Nếu lưu mask vào biến global của kernel, tiến trình khác và tiến trình vừa tái sử dụng slot sẽ ra sao?
- Sau `fork`, cha và con có cùng PID không? Sau `exec`, PID và `trace_mask` có đổi không?
- `argint()` lấy dữ liệu từ thanh ghi nào? Tại sao `sys_fstat()` phải dùng `copyout()` còn `sys_trace()` thì không?
- Vì sao log đặt trước lời gọi handler sẽ không biết return value? Vì sao `exit` bình thường không có dòng log?
- Vì sao `read` có thể trả `1023`, rồi một số nhỏ hơn, rồi `0`? Kết quả nào phụ thuộc nội dung `README`?

Mỗi người nên thử trả lời **không nhìn source**, rồi mở đúng hàm để kiểm chứng. Nếu không trả lời được, quay lại hàm gọi trước và hàm được gọi sau nó thay vì học thuộc dòng code riêng lẻ. Đầu ra chung nên là một sơ đồ luồng có chú thích `a0`/`a7`/`trace_mask`, bảng yêu cầu ở §6 được đánh dấu đã kiểm, và báo cáo nộp ngắn đúng §2 PDF.
