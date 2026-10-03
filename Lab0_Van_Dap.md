# Lab 0 — Câu hỏi vấn đáp, câu trả lời và source để trình bày

Đọc cùng [ghi chú đồ án và phân công ba người](Lab0_System_Call_Notes.md). Bộ câu hỏi dựa trên yêu cầu trong [PDF](Lab0_System_Call.pdf), phần trace của [MIT Lab 2023](https://pdos.csail.mit.edu/6.1810/2023/labs/syscall.html) và source hiện có trong repo. Đây là câu hỏi luyện tập có thể được hỏi, không phải danh sách câu hỏi chính thức của giảng viên. Các câu trả lời về hành vi cài đặt được đối chiếu với source; các lệnh ở phần luyện demo có ghi riêng kết quả dự kiến.

Mỗi câu có câu trả lời để nói, giải thích thêm khi cần và source nên mở. Tên hàm là mốc tra cứu chính vì số dòng có thể thay đổi khi sửa code. Nền tảng đọc sách theo đề: Chapter 2 và Chapter 4 §§4.3–4.4; xem liên kết sách và lưu ý phiên bản trong §8 của ghi chú chính.

Nếu chưa hiểu một khái niệm trong câu trả lời, tra [tài liệu học từ nền tảng có mô hình và giải thích source](Lab0_Giai_Thich_Tu_Nen_Tang.md) trước khi luyện nói.

## A. Mục tiêu và cách suy ra thiết kế

**1. Đồ án yêu cầu làm gì và chứng minh được điều gì?**

Thêm `trace(mask)` để chọn các syscall cần theo dõi cho tiến trình gọi, in tên và giá trị trả về khi các syscall đó hoàn tất, đồng thời cung cấp lệnh `trace mask command ...`. Bài giúp hiểu cách mã user đi qua stub và trap vào kernel, cách kernel lấy đối số, quản lý trạng thái tiến trình và trả kết quả. PDF chấm trace; trang MIT được dẫn bổ sung PID trong log và việc con kế thừa mask.

Mở: [đề PDF](Lab0_System_Call.pdf), [bảng yêu cầu đã đối chiếu](Lab0_System_Call_Notes.md#6-requirements--trace-system-call).

**2. Vì sao đây phải là system call? Viết một hàm C trong user có đủ không?**

Hàm C trong user có thể gọi các hàm khác của chương trình, nhưng không được trực tiếp sửa `struct proc` trong kernel hoặc quan sát mọi syscall của chương trình sau `exec`. System call cung cấp lối vào có kiểm soát để kernel đặt cấu hình và in kết quả tại dispatcher. `trace.c` là công cụ user; `sys_trace()` mới là phần thực hiện yêu cầu trong kernel.

Mở: [user/trace.c](user/trace.c), [kernel/sysproc.c](kernel/sysproc.c), hàm `sys_trace()`.

**3. Từ câu “không ảnh hưởng tiến trình khác”, làm sao suy ra phải thêm `trace_mask` vào `struct proc`?**

Mask phải gắn với một tiến trình và còn tồn tại sau khi `sys_trace()` kết thúc. Biến cục bộ của handler không giữ được cấu hình lâu dài; một biến global dùng chung sẽ làm tiến trình này thay đổi cấu hình của tiến trình khác. `struct proc` đã chứa dữ liệu riêng như PID, page table và danh sách file mở nên là nơi phù hợp để thêm mask.

Mở: [kernel/proc.h](kernel/proc.h), cuối `struct proc`; [kernel/sysproc.c](kernel/sysproc.c), `myproc()->trace_mask = mask`.

**4. Vì sao code chỉ thêm một số nguyên mà theo dõi được nhiều syscall?**

Mỗi bit là một công tắc. Với syscall số `n`, `1U << n` tạo số có đúng bit `n` bật. Phép `mask & (1U << n)` khác 0 khi syscall đó được chọn. Ví dụ bật `read` và `close`: `(1U << 5) | (1U << 21) = 2097184`. Số `32` là mask chọn bit 5, không phải số hiệu của syscall `read`.

Mở: [kernel/syscall.h](kernel/syscall.h), `SYS_read`, `SYS_close`; [kernel/syscall.c](kernel/syscall.c), điều kiện in trong `syscall()`.

**5. Tại sao số hiệu mới là 22? Nếu đổi thành 23 có được không?**

Trong repo, số cuối trước khi thêm trace là `SYS_close = 21`, nên dùng 22 là cách nối tiếp dễ kiểm tra. Về nguyên tắc số khác chưa dùng cũng được nếu stub, bảng handler, bảng tên và mask cùng dùng số đó. Đổi số sẽ đổi bit dùng để chọn trace; không được trùng syscall khác. Với mask hiện là 32 bit, số hiệu dùng trong phép dịch cũng phải nằm trong giới hạn kiểu đó.

Mở: [kernel/syscall.h](kernel/syscall.h), [kernel/syscall.c](kernel/syscall.c), hai bảng `syscalls[]`, `syscall_names[]`.

## B. Đường từ user vào kernel và trở về

**6. `trace`, `sys_trace`, `syscall` khác nhau thế nào?**

`trace()` là tên hàm mà user gọi, được định nghĩa bằng stub assembly sinh từ Perl. `sys_trace()` là handler kernel để lưu mask. `syscall()` là dispatcher dùng chung: lấy số hiệu, tìm handler, gọi handler rồi đặt giá trị trả về vào trapframe. `user/trace.c` còn có `main()` của chương trình lệnh `trace`; chương trình này gọi hàm `trace()` rồi `exec()`.

Mở theo thứ tự: [user/trace.c](user/trace.c) → [user/usys.pl](user/usys.pl) → [kernel/syscall.c](kernel/syscall.c) → [kernel/sysproc.c](kernel/sysproc.c).

**7. Prototype trong `user.h` có tạo ra system call không? Tại sao cần stub?**

Prototype chỉ cho compiler biết tên, tham số và kiểu trả về. Stub cung cấp phần thực thi để linker nối lời gọi: đặt số hiệu vào `a7`, chạy `ecall`, rồi trở lại nơi gọi. Chỉ thêm prototype sẽ thiếu định nghĩa hàm lúc liên kết. Chỉ thêm stub mà thiếu handler sẽ vào kernel nhưng không có syscall hợp lệ để xử lý.

Mở: [user/user.h](user/user.h), [user/usys.pl](user/usys.pl), hàm `entry()` và dòng `entry("trace")`.

**8. Vì sao sửa `usys.pl`, không sửa trực tiếp `usys.S`?**

`Makefile` chạy Perl để sinh `user/usys.S` từ `user/usys.pl`. Sửa tệp được sinh có thể mất khi build lại hoặc sau `make clean`. Thay đổi bền vững phải nằm trong đầu vào của bước sinh code. Có thể mở `usys.S` sau build để trình bày ba lệnh assembly thực tế.

Mở: [Makefile](Makefile), target `$U/usys.S`; [user/usys.pl](user/usys.pl).

**9. `a0` và `a7` chứa gì khi gọi `trace(32)`?**

Trước `ecall`, `a0 = 32` theo quy ước truyền đối số, `a7 = SYS_trace = 22` do stub đặt. Sau khi xử lý, kernel ghi `0` vào `trapframe->a0`; lúc quay lại user, `a0` được khôi phục thành giá trị trả về 0. Không được nhầm mask 32 với số hiệu syscall 22.

Mở: [user/usys.pl](user/usys.pl), [kernel/syscall.c](kernel/syscall.c), `argraw()` và `syscall()`; [kernel/sysproc.c](kernel/sysproc.c), `sys_trace()`.

**10. `ecall` có tự lưu hết thanh ghi và đổi page table không?**

Không. Phần cứng thực hiện cơ chế trap, ghi các thanh ghi điều khiển như `sepc`/`scause`, chuyển tới địa chỉ xử lý trap được cấu hình. Trong đường user của xv6, assembly `uservec` lưu các thanh ghi user vào trapframe, thiết lập stack kernel và chuyển page table trước khi gọi `usertrap()`. Cần phân biệt việc CPU làm với việc xv6 phải làm bằng phần mềm.

Mở: [kernel/trampoline.S](kernel/trampoline.S), `uservec`; [kernel/trap.c](kernel/trap.c), `usertrap()`.

**11. Trapframe khác context trong `struct proc` thế nào?**

Trapframe giữ các thanh ghi user cần khôi phục khi trở về user, bao gồm `a0`, `a7`, `epc`, `sp`. `struct context` chứa những thanh ghi cần cho `swtch()` khi chuyển luồng thực thi kernel giữa tiến trình và scheduler. Trace lấy đối số và kết quả từ trapframe vì đó là giao diện thanh ghi của lời gọi user.

Mở: [kernel/proc.h](kernel/proc.h), `struct context`, `struct trapframe`, `struct proc`; [kernel/swtch.S](kernel/swtch.S).

**12. Tại sao cần `epc += 4`? Vì sao trampoline được ánh xạ trong cả hai page table?**

Khi trap do `ecall`, địa chỉ được lưu trỏ tới chính lệnh `ecall`; lệnh này dài 4 byte. Tăng `epc` để khi trở về tiếp tục ở lệnh kế tiếp, tránh thực hiện lại syscall. Trampoline có cùng địa chỉ ảo trong page table user và kernel để code chuyển tiếp vẫn chạy đúng khi đổi `satp`; việc ánh xạ đó không đồng nghĩa user được tự do sửa dữ liệu kernel.

Mở: [kernel/trap.c](kernel/trap.c), nhánh `r_scause() == 8`; [kernel/trampoline.S](kernel/trampoline.S), phần đầu và `userret`.

**13. Tại sao phải kiểm tra `num` trước khi truy cập `syscalls[num]`?**

`a7` do user đưa vào, nên có thể là số không hợp lệ. Kiểm tra số dương, nhỏ hơn kích thước bảng và ô handler khác NULL để tránh đọc ngoài mảng hoặc gọi con trỏ NULL. Nhánh lỗi in `unknown sys call` và trả `-1`. Nhánh này không dùng cơ chế trace cho syscall hợp lệ.

Mở: [kernel/syscall.c](kernel/syscall.c), toàn bộ `syscall()`.

## C. Đối số, bitmask và log

**14. Tại sao `sys_trace(void)` không có tham số C nhưng vẫn nhận được mask?**

Dispatcher gọi mọi handler qua cùng kiểu `uint64 (*)(void)`. Đối số user đã nằm trong trapframe, nên handler dùng `argint(0, &mask)` để lấy đối số thứ nhất thay vì nhận qua lời gọi C của dispatcher. Trong phiên bản repo này, `argint()` trả kiểu `void`, không phải một mã lỗi để so sánh `< 0`.

Mở: [kernel/syscall.c](kernel/syscall.c), `argraw()`, `argint()` và khai báo `syscalls[]`; [kernel/sysproc.c](kernel/sysproc.c), `sys_trace()`.

**15. `&mask` có phải con trỏ user cần kiểm tra không?**

Không. `mask` là biến cục bộ trên stack kernel của `sys_trace()`. `&mask` là nơi kernel yêu cầu `argint` ghi kết quả. Giá trị đọc từ trapframe mới là đối số user, và ở đây đó chỉ là một số nguyên. Không có vùng nhớ user cần sao chép trong syscall trace.

Mở: [kernel/sysproc.c](kernel/sysproc.c), biến `int mask`; [kernel/syscall.c](kernel/syscall.c), `*ip = argraw(n)`.

**16. Vì sao phải học `copyin`/`copyout` dù bài trace không dùng?**

PDF yêu cầu hiểu cách syscall xử lý cả số nguyên và con trỏ. `argaddr()` chỉ lấy một giá trị địa chỉ, chưa chứng minh vùng nhớ đó hợp lệ. `sys_fstat()` đưa địa chỉ user tới `filestat()`, rồi `copyout()` sao chép cấu trúc qua page table của tiến trình. `sys_exec()` phải lấy đường dẫn và mảng chuỗi user bằng các hàm lấy/chép phù hợp. Đây là chỗ kernel phải kiểm tra ranh giới bộ nhớ khi tin cậy dữ liệu từ user.

Mở: [kernel/sysfile.c](kernel/sysfile.c), `sys_fstat()`/`sys_exec()`; [kernel/file.c](kernel/file.c), `filestat()`; [kernel/vm.c](kernel/vm.c), `copyin()`/`copyout()`/`copyinstr()`.

**17. Vì sao in sau `syscalls[num]()`? Có thể in ở `sys_trace()` không?**

`sys_trace()` chỉ đặt cấu hình một lần, không được gọi mỗi khi `read`, `open` hay `close` chạy. Dispatcher đi qua mọi syscall hợp lệ, nên đó là điểm chung để quan sát. Sau handler mới có return value thực; trước handler, `trapframe->a0` còn có thể là đối số thứ nhất. Đặt log tại dispatcher cũng tránh thêm một đoạn in giống nhau vào từng handler.

Mở: [kernel/syscall.c](kernel/syscall.c), câu lệnh gán `p->trapframe->a0 = syscalls[num]()` và đoạn in kế tiếp.

**18. Vì sao bật mọi bit thì thấy `trace -> 0`? Gọi `trace(0)` thì sao?**

Dispatcher kiểm tra mask sau khi handler đã cập nhật nó. Nếu mask mới bật bit 22, chính lời gọi `trace` vừa chạy cũng được in. Nếu gọi `trace(0)`, mask mới bằng 0 nên không in chính lời gọi tắt trace, và các syscall sau cũng không được in. Mỗi lần gọi thay thế toàn bộ mask, không tự cộng dồn với mask cũ.

Mở: [kernel/sysproc.c](kernel/sysproc.c), phép gán mask; [kernel/syscall.c](kernel/syscall.c), thứ tự gọi handler rồi kiểm tra bit.

**19. Vì sao dùng `1U`? Nếu thêm syscall số 32 thì code còn đúng không?**

`1U` là unsigned int, giúp thao tác bit không vướng phép dịch vào bit dấu của signed int. Tuy vậy, dịch một số 32 bit sang trái 32 vị trí trở lên vẫn không hợp lệ trong C. Bản hiện tại có số hiệu tối đa 22 nên nằm trong giới hạn. Nếu mở rộng vượt giới hạn đó phải thiết kế lại mask, giao diện nhận đối số và biểu thức dịch; chỉ đổi `1U` thành `1ULL` sẽ chưa đủ khi tham số mask vẫn là `int`.

Mở: [kernel/syscall.h](kernel/syscall.h), số hiệu cao nhất; [kernel/proc.h](kernel/proc.h), kiểu `trace_mask`; [kernel/syscall.c](kernel/syscall.c), biểu thức dịch.

**20. Tại sao `uint64` có thể chứa kết quả lỗi `-1`? Tại sao in `%ld`?**

Handler dùng `uint64` để truyền một giá trị đủ rộng cho thanh ghi RV64, kể cả syscall trả địa chỉ. Giá trị `-1` chuyển sang kiểu unsigned thành mẫu bit toàn 1; đoạn trace ép sang `long` có dấu để in lại `-1` trên nền RV64 của repo. `long` là 64 bit ở đây; dùng `%d` với phép ép `int` sẽ có thể cắt mất phần cao của kết quả như địa chỉ. Hàm kernel `printf` của repo có nhánh xử lý `%ld`.

Mở: [kernel/types.h](kernel/types.h), [kernel/syscall.c](kernel/syscall.c), dòng `printf`; [kernel/printf.c](kernel/printf.c), xử lý định dạng `ld`.

**21. Kernel `printf` có gọi syscall `write` và gây trace đệ quy không?**

Không. `printf` trong kernel đi qua `consputc()` và đường xuất console/UART của kernel, không thực hiện stub user `write()` với `ecall`. `printf` trong chương trình user là một hàm khác, và có dùng `write`. Vì thế log syscall `write` bằng kernel `printf` không tự tạo ra chuỗi syscall write đệ quy.

Mở: [kernel/printf.c](kernel/printf.c), [kernel/console.c](kernel/console.c), `consputc()`; so sánh [user/printf.c](user/printf.c), `putc()`.

## D. Tiến trình, kế thừa và `exec`

**22. `myproc()` tìm đúng tiến trình bằng cách nào? Có cần khóa riêng cho mask không?**

`myproc()` lấy con trỏ tiến trình hiện tại từ `struct cpu` của CPU đang chạy, tạm tắt ngắt trong lúc xác định CPU. Trong xv6 này, cùng một tiến trình không chạy đồng thời trên hai CPU và mask là dữ liệu riêng của tiến trình. Handler chỉ sửa mask của chính nó. Khi khởi tạo hoặc sao chép sang con, `allocproc()`/`fork()` đang giữ khóa của con và con chưa được công bố `RUNNABLE`. Vì vậy thiết kế này không cần thêm khóa riêng cho mask.

Mở: [kernel/proc.c](kernel/proc.c), `myproc()`, `allocproc()`, `fork()`; [kernel/proc.h](kernel/proc.h), nhóm trường private.

**23. Tại sao phải đặt mask về 0? Đặt ở cả `allocproc` và `freeproc` có bắt buộc không?**

Mảng `proc` có các slot được tái sử dụng. Tiến trình mới phải có trạng thái xác định trước khi chạy, nên khởi tạo mask bằng 0 trong `allocproc()` ngăn nhận nhầm mask cũ. Xóa thêm ở `freeproc()` giữ slot đã giải phóng sạch trạng thái; với code hiện tại, đặt 0 ở cả hai nơi không phải điều kiện tối thiểu bắt buộc. Sau khi cấp phát con, `fork()` sẽ thay giá trị 0 bằng mask của cha.

Mở: [kernel/proc.c](kernel/proc.c), các chỗ gán `trace_mask` trong `allocproc()`, `freeproc()`, `fork()`.

**24. Vì sao sao chép trapframe trong `fork` chưa đủ để kế thừa trace?**

`trace_mask` là trường của `struct proc`, nằm ngoài `struct trapframe`. Sao chép các thanh ghi hoặc các trang bộ nhớ user không sao chép trường đó. Vì vậy cần dòng `np->trace_mask = p->trace_mask`. Đây là sao chép giá trị: con gọi `trace(0)` sau đó chỉ sửa bản của con, không tắt trace cho cha; thay đổi mask của cha cũng không tự cập nhật các con đã tạo.

Mở: [kernel/proc.h](kernel/proc.h), vị trí hai cấu trúc; [kernel/proc.c](kernel/proc.c), `fork()`.

**25. `fork` trả về hai lần, vì sao có thể chỉ thấy log `fork -> PID_con`, không có `fork -> 0` của con?**

Cha chạy tiếp trong handler, trả PID con về dispatcher và in log. Con được chuẩn bị `trapframe->a0 = 0`, nhưng lần đầu được scheduler chạy sẽ đi vào `forkret()` rồi `usertrapret()`. Nó không chạy qua phần sau của lời gọi `syscalls[num]()` mà cha vừa thực hiện. Vì thế không có dòng log `fork -> 0` ở đoạn in hiện tại. Con vẫn mang mask và những syscall tiếp theo do con gọi sẽ được trace.

Mở: [kernel/proc.c](kernel/proc.c), `allocproc()` đặt `context.ra`, `fork()` đặt `a0 = 0`, và `forkret()`.

**26. Vì sao `exec` giữ trace? Có phải `exec` tạo một tiến trình mới không?**

`exec()` dùng `myproc()` và thay page table, kích thước bộ nhớ, entry point, stack cùng tên chương trình trong chính tiến trình đó. Nó không cấp một `struct proc` mới và không đổi `trace_mask` hoặc PID. Vì vậy `trace.c` đặt mask rồi `exec` sang `grep`; `grep` tiếp tục chạy với cùng cấu hình trace.

Mở: [kernel/exec.c](kernel/exec.c), đoạn commit user image; [user/trace.c](user/trace.c), thứ tự gọi `trace()` rồi `exec()`.

**27. `exec -> 3` nghĩa là gì? Có mâu thuẫn với “exec thành công không trở về” không?**

Trong xv6 này, hàm `exec()` ở kernel trả về `argc` để dispatcher đặt vào `a0` cho chương trình mới. `grep hello README` có ba đối số tính cả `argv[0] = "grep"`, nên log là 3. Kernel handler có trả về dispatcher, nhưng khi trở về user sẽ bắt đầu ảnh chương trình mới tại entry point đã đổi, không tiếp tục dòng sau `exec()` trong `trace.c`. Vì vậy hai phát biểu không mâu thuẫn. Số 3 này cũng không phải file descriptor của `open`.

Mở: [kernel/exec.c](kernel/exec.c), `p->trapframe->a1 = sp`, `epc = elf.entry`, `return argc`; [user/trace.c](user/trace.c), dòng sau `exec()` chỉ chạy khi thất bại.

**28. Bật tất cả syscall nhưng không thấy `exit`, có bị thiếu không?**

`sys_exit()` gọi `exit()` để kết thúc tiến trình và không quay về dispatcher. Vì log nằm sau handler nên không chạy cho lần `exit` bình thường. Bài yêu cầu log khi syscall sắp trả về; việc này không đồng nghĩa mỗi syscall đều bắt buộc có một lần trở về. Muốn quan sát thời điểm bắt đầu `exit` phải thiết kế thêm log trước khi kết thúc, đó là hành vi khác cần nói rõ.

Mở: [kernel/sysproc.c](kernel/sysproc.c), `sys_exit()` và comment `not reached`; [kernel/proc.c](kernel/proc.c), `exit()`.

## E. Chương trình user, kết quả và giới hạn hiện tại

**29. Vì sao phải tạo `nargv`, kết thúc bằng NULL và gọi trace trước exec?**

Lệnh ban đầu có `argv = {"trace", "32", "grep", "hello", "README", NULL}`. Chương trình mới cần `{ "grep", "hello", "README", NULL }`, nên code bỏ hai phần tử đầu. NULL đánh dấu hết mảng đối số cho kernel; `MAXARG` bảo đảm mảng có chỗ chứa cả phần tử kết thúc. `trace` phải chạy trước `exec` vì sau `exec` thành công, ảnh chương trình cũ đã được thay thế. Code hiện tại sao chép các con trỏ vào `nargv`, không sao chép nội dung từng chuỗi; kernel sẽ đọc và sao chép các chuỗi khi xử lý `exec`.

Mở: [user/trace.c](user/trace.c), vòng lặp tạo `nargv`; [kernel/sysfile.c](kernel/sysfile.c), `sys_exec()`.

**30. Có kiểm tra đầy đủ mask nhập vào chưa? Có thể nhận mask âm không?**

Công cụ hiện tại chỉ kiểm tra ký tự đầu là chữ số rồi dùng `atoi()` của xv6. Nó chưa kiểm tra toàn bộ chuỗi hoặc tràn số: ví dụ `32abc` được `atoi` đọc thành 32. CLI từ chối chuỗi bắt đầu bằng dấu `-`, nhưng chương trình C gọi trực tiếp `trace(-1)` vẫn được handler nhận và trên môi trường này bật mọi bit 32 bit. Không được trình bày rằng CLI đã kiểm tra mọi đầu vào. Các ví dụ số không âm hợp lệ trong đề được hỗ trợ; kiểm tra toàn chuỗi và miền `int` là điểm có thể cải thiện nếu yêu cầu đầu vào chặt hơn.

Mở: [user/trace.c](user/trace.c), kiểm tra `argv[1][0]`; [user/ulib.c](user/ulib.c), `atoi()`; [kernel/sysproc.c](kernel/sysproc.c), `sys_trace()`.

**31. Vì sao số byte `read` khác mẫu, còn `grep` không in dòng nào?**

`README` trong repo hiện có 2292 byte: các kết quả `1023 + 971 + 298` cộng lại bằng kích thước đó. `grep` dùng bộ đệm 1024 byte, dành một byte cho ký tự kết thúc và giữ lại phần dòng chưa hoàn chỉnh; lượng yêu cầu tiếp theo là `sizeof(buf) - m - 1`. `read -> 0` là EOF. Không có dòng chứa `hello` nên `grep` không ghi kết quả tìm kiếm; các dòng `syscall read` là do kernel trace in, không phải kết quả tìm thấy của grep.

Mở: [user/grep.c](user/grep.c), hàm `grep()`; [README](README). PID cũng không cần trùng mẫu vì phụ thuộc các tiến trình đã tạo trước đó.

**32. `open -> 3` có liên quan đến PID hoặc `exec -> 3` không?**

Đó là file descriptor được cấp trong bảng file mở của tiến trình. Trong phiên shell thông thường, 0, 1, 2 đã dùng cho standard input/output/error, nên slot trống đầu tiên là 3. Số này không phải PID và không có quan hệ với giá trị 3 của `exec` ở câu 27. Nếu trạng thái các descriptor khác, `open` có thể trả một số khác.

Mở: [kernel/sysfile.c](kernel/sysfile.c), `fdalloc()` và `sys_open()`; [kernel/proc.h](kernel/proc.h), `ofile[]`.

**33. Nhiều tiến trình trace cùng lúc có làm log xen kẽ không? Trace có ảnh hưởng tốc độ không?**

Kernel `printf` sử dụng khóa để các lần kernel printf thông thường không xen từng ký tự vào nhau. Tuy vậy, thứ tự các dòng giữa nhiều tiến trình phụ thuộc lịch chạy; output user và echo console còn có các đường xuất khác. In log làm thêm công việc, có thể chờ khóa và tốn thời gian console nên làm thay đổi thời gian chạy. Không nên dùng thứ tự hay thời gian của trace như bằng chứng về lịch chạy khi không bật trace.

Mở: [kernel/printf.c](kernel/printf.c), `pr.lock` và `printf()`; [kernel/console.c](kernel/console.c), các đường xuất console.

**34. Nếu thêm syscall mới vào hệ thống, cần cập nhật gì để trace vẫn đúng?**

Thêm số hiệu không trùng, prototype user, stub, handler và mục trong `syscalls[]`; đồng thời thêm tên tương ứng vào `syscall_names[]`. Kiểm tra số hiệu còn nằm trong miền bitmask. Một handler hợp lệ nhưng thiếu tên sẽ làm log không có tên đúng; số hiệu lớn hơn bề rộng mask cần thay đổi thiết kế trước khi dịch bit. Khi có chương trình user mới để gọi nó, thêm chương trình đó vào `UPROGS`.

Mở: [kernel/syscall.h](kernel/syscall.h), [kernel/syscall.c](kernel/syscall.c), [user/usys.pl](user/usys.pl), [user/user.h](user/user.h), [Makefile](Makefile).

**35. Làm sao chứng minh bài đúng ngoài việc build thành công?**

Build chỉ chứng minh compiler/linker chấp nhận chương trình. Cần kiểm tra chọn đúng bit, nhiều bit, không bật trace, giá trị lỗi, hiệu lực qua `exec`, con kế thừa qua `fork` và tiến trình khác không bị ảnh hưởng. Ba ví dụ PDF cùng `forkforkfork` đã được chạy và ghi ở tài liệu chính. Những kiểm tra thêm dưới đây là bài luyện demo, cần chạy rồi ghi kết quả thực tế trước khi nói đã kiểm.

Mở: [kết quả đã kiểm thử](Lab0_System_Call_Notes.md#đã-kiểm-thử), [grade-lab-syscall](grade-lab-syscall), các test có tên `trace`.

## F. Source ngắn để trình bày theo ba người

Các đoạn dưới trích từ cài đặt hiện tại, dùng để giải thích mối liên hệ giữa dòng code và yêu cầu. Khi trình bày, mở source đầy đủ ở liên kết để thấy ngữ cảnh. Mỗi người nên trình bày khoảng 3–4 phút rồi để hai người còn lại hỏi một câu.

**Người 1: yêu cầu riêng từng tiến trình → nơi lưu và vòng đời mask.** Mở [kernel/proc.h](kernel/proc.h) rồi [kernel/proc.c](kernel/proc.c).

```c
// Trong struct proc:
int trace_mask;

// Trong allocproc() và freeproc():
p->trace_mask = 0;

// Trong fork(), khi con chưa RUNNABLE:
np->trace_mask = p->trace_mask;
```

Lời trình bày: “Cấu hình phải sống qua nhiều lần gọi syscall và chỉ thuộc tiến trình bật nó. Vì vậy em đặt mask trong `struct proc`. Em khởi tạo lại khi dùng slot để tránh lấy trạng thái cũ. Con nhận bản sao khi `fork`, còn `exec` giữ nguyên `struct proc` nên không cần thêm dòng giữ mask trong `exec`.” Tiếp theo mở [user/trace.c](user/trace.c) và chỉ ra `trace(...)` chạy trước `exec(...)`.

**Người 2: lời gọi user → dispatcher → log.** Mở [user/usys.pl](user/usys.pl), trình bày stub tương ứng mà script sinh:

```asm
trace:
 li a7, SYS_trace
 ecall
 ret
```

Lời trình bày: “Caller đã đặt mask trong `a0`. Stub chỉ đặt số hiệu vào `a7` rồi `ecall`. Sau khi trap code lưu thanh ghi, dispatcher đọc `a7` từ trapframe để tìm handler.” Sau đó mở [kernel/syscall.c](kernel/syscall.c):

```c
p->trapframe->a0 = syscalls[num]();
if(p->trace_mask & (1U << num))
  printf("%d: syscall %s -> %ld\n", p->pid, syscall_names[num],
         (long)p->trapframe->a0);
```

Lời trình bày: “Đoạn này nằm trong nhánh số hiệu hợp lệ. Em gọi handler trước để có kết quả thật, rồi dùng số hiệu để kiểm tra bit và tra tên. Kết quả trong `a0` sẽ được khôi phục cho user; kiểm tra mask sau handler cũng cho phép `trace` tự xuất hiện trong log.” Mở thêm `usertrap()` nếu được hỏi về `epc += 4`.

**Người 3: lấy đối số → lưu cấu hình → trả kết quả.** Mở [kernel/sysproc.c](kernel/sysproc.c):

```c
uint64
sys_trace(void)
{
  int mask;
  argint(0, &mask);
  myproc()->trace_mask = mask;
  return 0;
}
```

Lời trình bày: “Số 0 là chỉ số đối số đầu tiên, không phải giá trị mask. `argint` đọc `a0` đã lưu vào biến cục bộ kernel. Em ghi cấu hình vào tiến trình hiện tại và trả 0 để báo thành công. Vì mask là số nguyên nên không cần sao chép bộ nhớ user.” Sau đó mở `filestat()` trong [kernel/file.c](kernel/file.c) để so sánh trường hợp có con trỏ:

```c
if(copyout(p->pagetable, addr, (char *)&st, sizeof(st)) < 0)
  return -1;
```

Lời trình bày: “Ở đây `addr` là địa chỉ user, còn `st` là cấu trúc kernel. Dữ liệu phải được chép theo page table của tiến trình; lỗi sao chép được trả thành -1. Cùng là syscall nhưng dạng đối số quyết định cách lấy và trả dữ liệu.”

## G. Kịch bản demo và câu hỏi tiếp theo

Khởi động bằng `make qemu`. Các lệnh bên dưới chạy tại dấu `$` của shell xv6. Bảng là **dự đoán để luyện**, không phải log xác nhận đã chạy thêm trong lần viết tài liệu này.

| Lệnh | Điều cần chỉ ra / kết quả dự kiến | Câu hỏi nối tiếp |
| --- | --- | --- |
| `trace 32 grep hello README` | Chỉ log `read`, EOF trả 0 | Vì sao không có log cho chính `trace`? |
| `trace 2147483647 grep hello README` | Có `trace`, `exec`, `open`, `read`, `close` | Vì sao `exec` là 3? Vì sao thiếu `exit`? |
| `grep hello README` | Không log syscall | Mask của lệnh trước đã ảnh hưởng shell chưa? |
| `trace 0 grep hello README` | Không log syscall | Điều kiện AND bit cho kết quả gì? |
| `trace 2097184 grep hello README` | Chỉ log `read` và `close` | Tự tính mask bằng OR hai bit. |
| `trace 128 no_such_program` | `exec -> -1` và thông báo `trace: exec failed` nếu tên này không tồn tại | Dòng sau `exec()` chạy khi nào? |
| `trace 2 usertests forkforkfork` | Có syscall fork của các PID con; khi đạt giới hạn có thể thấy -1; test kết thúc OK | Vì sao không cần thêm log `fork -> 0`? |

Khi luyện kiểm tra riêng việc tắt trace ở con hoặc thay mask hai lần, cần một chương trình user gọi các syscall đó trong **cùng tiến trình**; chạy hai lệnh `trace` riêng từ shell không kiểm tra được quan hệ thay thế mask trong cùng tiến trình. Nếu chưa chạy một trường hợp, trình bày đó là dự đoán từ source và chỉ ra hàm dẫn đến dự đoán.
