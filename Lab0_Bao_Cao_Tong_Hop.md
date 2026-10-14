# BÁO CÁO LAB 0 — SYSTEM CALL `trace` TRONG XV6

**Môn học:** Hệ điều hành  
**Trường:** Đại học Khoa học tự nhiên TP HCM

## Thông tin nhóm và phân công

| Thành viên | Họ tên | MSSV | Nội dung phụ trách |
| --- | --- | --- | --- |
| Người 1 | Phạm Võ Đức | 24120041 | Tiến trình, vòng đời mask, `fork`/`exec` và chương trình user. |
| Người 2 | Nguyễn Công Dũng | 24120043 | Giao diện syscall, trap, dispatcher và cơ chế in log. |
| Người 3 | Phan Thế Minh Trí | 24120506 | Đối số, ranh giới bộ nhớ user/kernel và kiểm thử. |

## 1. Tổng quan

Lab 0 tìm hiểu cơ chế lời gọi hệ thống trong xv6 thông qua chức năng `trace`. Chương trình user yêu cầu dịch vụ bằng syscall; kernel kiểm soát việc truy cập tài nguyên và trả kết quả về user. Việc bổ sung một syscall vì vậy cần thống nhất giao diện user, số hiệu, hàm xử lý và trạng thái tiến trình trong kernel.

`trace(mask)` nhận một số nguyên có các bit xác định syscall cần theo dõi. Bit thứ `n` ứng với syscall có số hiệu `n`; khi syscall đó sắp trả về, kernel in tên và giá trị trả về. Cấu hình chỉ áp dụng cho tiến trình gọi, không ảnh hưởng những tiến trình độc lập. Chương trình user `trace` nhận mask cùng lệnh đích, bật cấu hình trước khi thực thi lệnh đó. Ngoài các hành vi trong ví dụ của đề, log có thêm PID và tiến trình con kế thừa mask để phân biệt việc theo dõi trong cây tiến trình.

## 2. Thiết kế và cơ chế hoạt động

### 2.1. Giao diện giữa user và kernel

Giao diện user là `int trace(int)` trong `user/user.h`. Mục `trace` trong `user/usys.pl` sinh stub vào `user/usys.S`; phía kernel sử dụng số hiệu `SYS_trace = 22` trong `kernel/syscall.h`. Dispatcher trong `kernel/syscall.c` ánh xạ số hiệu này đến handler `sys_trace()` tại `kernel/sysproc.c`. Bảng tên syscall sử dụng cùng chỉ số với bảng handler để tên được in tương ứng đúng với lời gọi thực tế.

Công cụ `user/trace.c` được đưa vào `UPROGS` của `Makefile` dưới tên `_trace`, từ đó được đóng gói trong `fs.img` với tên `trace`. Đây là điều kiện để shell xv6 tìm và chạy được công cụ, bên cạnh việc có đủ khai báo và stub cho lời gọi hệ thống.

### 2.2. Chương trình user và vòng đời tiến trình

Công cụ nhận mask ở `argv[1]`, chương trình đích ở `argv[2]` và các đối số tiếp theo. Với `trace 32 grep hello README`, mảng đối số dành cho lệnh đích gồm `grep`, `hello`, `README` và con trỏ NULL cuối mảng. `trace.c` gọi `trace(32)` trước rồi mới `exec` sang `grep`. Nếu đảo thứ tự, `exec` thành công sẽ thay ảnh chương trình và lời gọi bật trace phía sau không còn được thực hiện.

Mask được lưu trong trường `trace_mask` của `struct proc`, không phải biến global dùng chung. Cách lưu này giữ cấu hình qua nhiều syscall và bảo đảm mỗi tiến trình có trạng thái riêng. `allocproc()` khởi tạo mask bằng 0; `freeproc()` xóa mask khi thu hồi slot tiến trình.

`fork()` tạo tiến trình con có PID mới và sao chép mask của cha trước khi con trở thành `RUNNABLE`. Vì đây là bản sao giá trị, con tắt trace không làm thay đổi mask của cha; cha thay mask sau khi fork cũng không tự cập nhật mask của con. Sự kế thừa tiếp tục khi con tạo tiến trình cháu.

Ngược lại, `exec()` chỉ thay ảnh bộ nhớ user của tiến trình hiện tại, không tạo `struct proc` mới. PID và mask được giữ nguyên nên chương trình đích tiếp tục được theo dõi mà không cần thêm xử lý bảo toàn mask trong `exec.c`. Khi tiến trình thoát, `exit()` chuyển nó sang `ZOMBIE`; `wait()` thu hồi qua `freeproc()` và đưa slot về `UNUSED`.

Giới hạn `MAXARG` của mảng đối số cần chừa một ô NULL kết thúc. Nếu `exec` thất bại, công cụ in thông báo lỗi và trả trạng thái thoát 1; nếu thành công, chương trình cũ không tiếp tục chạy sau lời gọi `exec`.

### 2.3. Đường gọi syscall và thời điểm ghi log

Trước `ecall`, thanh ghi `a7` chứa số hiệu syscall, còn `a0` chứa đối số đầu tiên. `ecall` gây trap từ User mode sang Supervisor mode; mã `uservec` lưu các thanh ghi vào trapframe, chuẩn bị kernel stack và chuyển bảng trang trước khi vào `usertrap()`. Việc lưu thanh ghi và đổi bảng trang thuộc mã trap, không tự diễn ra hoàn toàn bởi phần cứng.

`usertrap()` nhận diện syscall và tăng `epc` thêm 4 byte để điểm trở về nằm sau lệnh `ecall`. Dispatcher đọc số hiệu từ `trapframe->a7`, kiểm tra chỉ số hợp lệ rồi gọi handler. Kết quả được ghi vào `trapframe->a0`; sau đó biểu thức `trace_mask & (1U << num)` quyết định có in log hay không. Đường trả về thông thường qua `usertrapret()` và `userret`, khôi phục trạng thái rồi dùng `sret` trở về user.

Vị trí ghi log sau handler có hai ý nghĩa. Thứ nhất, `a0` lúc này chứa giá trị trả về, không còn là đối số ban đầu. Thứ hai, mask mới của `trace()` có hiệu lực ngay: nếu bit của chính syscall này được bật, lời gọi thiết lập cấu hình cũng xuất hiện trong log. `trace(0)` tắt theo dõi và không tự in theo mask cũ.

Log có dạng `PID: syscall NAME -> RESULT`. Kết quả được ép sang `long` và in bằng `%ld` để giữ độ rộng 64-bit và dấu của lỗi `-1`. Hàm in của kernel không gọi stub `write` của user nên không tạo vòng đệ quy tracing. `exit()` bình thường không trở về dispatcher, vì vậy không có dòng log sau handler cho lời gọi này.

### 2.4. Đối số và ranh giới bộ nhớ

`sys_trace()` dùng `argint(0, &mask)` lấy 32 bit thấp của đối số thứ nhất từ `a0` trong trapframe, lưu vào tiến trình hiện tại và trả 0. Trong phiên bản xv6 này, `argint()` trả `void`. Mask là một giá trị nguyên, không phải địa chỉ vùng nhớ user, nên không cần `copyin()` hoặc `copyout()` để đọc nó. Mask mới thay thế mask cũ thay vì cộng dồn các bit.

Đối với syscall có con trỏ, `argaddr()` chỉ lấy giá trị địa chỉ, không xác nhận vùng nhớ hợp lệ. `sys_exec()` dùng `fetchaddr()` để đọc các con trỏ trong argv và các hàm lấy chuỗi để chép đối số từ user. `sys_fstat()` chuyển sang `filestat()` dùng `copyout()` trả cấu trúc kết quả. Các hàm `copyin`, `copyout`, `copyinstr` làm việc qua bảng trang user nhằm xử lý lỗi truy cập thay vì tùy tiện giải tham chiếu địa chỉ do user cung cấp.

Giá trị trả về phải được hiểu theo từng syscall: `open` trả file descriptor; `trace` và `close` trả 0 khi thành công; `read` trả số byte đọc, 0 khi hết tệp với yêu cầu đọc dương và -1 khi lỗi. `exec` thành công trong xv6 trả số đối số cho chương trình mới, nên `exec -> 3` trong ví dụ là `argc`, không phải PID.

## 3. Hành vi và kết quả kiểm thử

### 3.1. Các trường hợp trong đề

| Lệnh | Hành vi quan sát | Ý nghĩa |
| --- | --- | --- |
| `trace 32 grep hello README` | Chỉ có log `read`, lần lượt trả 1023, 971, 298 và 0. | `32 = 1 << SYS_read`; kết thúc đọc tại EOF. |
| `trace 2147483647 grep hello README` | Có `trace -> 0`, `exec -> 3`, `open -> 3`, các `read` và `close -> 0`. | Mask bật 31 bit thấp, bao gồm bit của `trace`, `exec`, `open`, `read`, `close`. |
| `grep hello README` | Không có log syscall. | Tiến trình chạy độc lập không tự nhận cấu hình trace. |

Các lượt `read` cộng thành 2292 byte tương ứng nội dung `README` dùng trong kiểm thử. `grep` có buffer 1024 byte nhưng chừa một byte kết thúc chuỗi và giữ phần dòng chưa hoàn chỉnh cho lượt sau; số byte yêu cầu là `sizeof(buf) - m - 1`. Vì vậy kích thước các lượt đọc có thể khác nhau và khác ví dụ của đề. Số byte đọc không phải số dòng khớp mẫu; PID cũng không phải giá trị cố định giữa các phiên chạy.

### 3.2. Các trường hợp bổ sung

Các kiểm tra về mask bao gồm chọn riêng từng syscall, thay mask, tắt bằng 0 và theo dõi chính `trace`. Kiểm tra vòng đời tiến trình xác nhận con kế thừa mask, cha và con thay đổi cấu hình độc lập, tiến trình cháu tiếp tục kế thừa và `exec` giữ PID cùng mask. Các trường hợp số hiệu không hợp lệ, lệnh đích không tồn tại và con trỏ sai kiểm tra đường trả lỗi trong phạm vi các ca thử.

Bộ kiểm thử bổ sung có **54/54 mục đạt ở cả 1 CPU và 3 CPU**. Phần trace trong `grade-lab-syscall` có **6/6 test đạt**: `trace 32 grep`, `trace close grep`, `trace exec + open grep`, `trace all grep`, `trace nothing` và `trace children`. Các kết quả phản ánh chức năng trace trong phạm vi kiểm thử, không đại diện cho toàn bộ bộ kiểm thử hồi quy xv6.

## 4. Các điểm cần lưu ý và giới hạn

Vấn đề thiết kế cốt lõi là phân biệt trạng thái tiến trình với ảnh chương trình: `fork` sao chép trạng thái sang một tiến trình mới, còn `exec` giữ tiến trình và thay nội dung thực thi. Từ đó, mask cần thuộc `struct proc`, được kế thừa có chủ đích và không bị xóa khi chương trình đích bắt đầu chạy. Tương tự, vai trò khác nhau của `a0` trước và sau handler quyết định vị trí ghi log.

Việc reset mask ở cấp phát và thu hồi là biện pháp khởi tạo/dọn trạng thái phòng thủ. Trong đường tạo con hiện tại, `fork()` luôn ghi đè mask bằng giá trị của cha, nên kết quả kiểm thử từ user không tự chứng minh được từng phép reset là điều kiện bắt buộc.

Parser mask của công cụ user chỉ kiểm tra ký tự đầu và dùng `atoi`; nó chưa xác nhận toàn chuỗi hoặc chống tràn số. Các kết quả kiểm thử không bao gồm mọi đầu vào sai hoặc toàn bộ cơ chế bộ nhớ xv6. Những giới hạn này không làm thay đổi cách diễn giải ba lệnh mẫu, nhưng cần được phân biệt với một giao diện phân tích đầu vào hoàn chỉnh.

## 5. Kết luận

Chức năng `trace` minh họa đầy đủ sự phối hợp giữa giao diện user, trap, dispatcher, handler và trạng thái tiến trình. Mask riêng bảo đảm cách ly; kế thừa qua `fork` và tồn tại qua `exec` cho phép theo dõi chương trình đích cùng các tiến trình con. Ghi log sau handler cung cấp tên syscall và kết quả thực tế tại đúng thời điểm trước khi trở về user. Ba trường hợp của đề cùng các kiểm tra bổ sung thể hiện các hành vi này và làm rõ những giới hạn của cài đặt.
