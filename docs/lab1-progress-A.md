# Tiến độ Lab 1 — A: Phạm Võ Đức (24120041)

- Nhánh: `feat/lab1/duc`.
- Thư mục làm việc: gốc repository `xv6-labs-2024/`, không có worktree phụ.
- Baseline nhánh: `origin/origin`, commit `d6c3845dc62fe7c55521441de467d60b8ea21ea0`.
- Bàn giao mã kernel, header và bộ kiểm thử cùng tài liệu trên nhánh này;
  xem `git log` để xác định commit. Tài liệu và gói nộp Lab 0 đã được dọn bỏ.

**Kết luận rà soát:** khối tiến trình/counter độc lập đã triển khai và kiểm thử
đạt; chưa nghiệm thu trọn phần A vì còn phối hợp B/C để ghép FD, chốt ABI/giao
thức khóa và review tích hợp. Phần mã bàn giao gồm `proc.c`, `proc.h`, `defs.h`,
`procinfo.h` và toàn bộ `tests/`; cần lấy đủ các file này để build và kiểm thử.

## Phần đã triển khai

| File | Nội dung |
| --- | --- |
| kernel/proc.h | Counter trong nhóm khóa proc; dùng enum state chung |
| kernel/proc.c | Reset/tăng counter, collector và khóa parent, hook lifecycle/FD của fork/exit |
| kernel/procinfo.h | Hàng process/FD và enum state cho B/C include khi ghép ABI |
| kernel/defs.h | Prototype collector và khai báo metadata lock/epoch |
| tests/process_user.c | P1–P9: vòng đời, counter, exec, reuse, cạnh tranh |
| tests/process_bridge.c, process_probe.h | Fixture kiểm collector trước khi C ghép syscall |
| tests/run_lab1_process.py | Build tạm, QEMU 1/3 CPU, kiểm log và hồi quy |
| docs/lab1-process.md | Phân tích source, hợp đồng helper, thứ tự khóa, hướng dẫn demo |

Không đổi chính sách scheduler, đường trace, fork return hoặc giao diện syscall
production. Đổi thứ tự exit thành gỡ FD trước fileclose để không công bố con trỏ
tới file object có thể đã được tái sử dụng.

## Kiểm thử

Lệnh: `python3 tests/run_lab1_process.py`.
Log build và QEMU: `docs/lab1-process-tests/`; xem kết quả cuối log từng CPU.
Kết quả thực chạy ngày 02/11/2026:

Đã chạy lại toàn bộ runner trong thư mục gốc trên nhánh `feat/lab1/duc`,
HEAD nền `d6c3845dc62fe7c55521441de467d60b8ea21ea0`. Log build ghi SHA256
của mã kernel chưa commit được kiểm tra; log từng CPU đã được cập nhật.

| Kiểm tra | 1 CPU | 3 CPU |
| --- | --- | --- |
| P1–P9 và kiểm tra buffer NULL ở kernel | PASS | PASS |
| trace qua exec | PASS | PASS |
| usertests forkfork, forktest, reparent, exitwait | PASS | PASS |

Các test dùng syscall probe của fixture, chưa gọi sysinfo production. P3/P8
chứng minh vòng đời/counter; chưa kiểm chứng FD đã đóng hoặc không còn FD cũ
trong snapshot vì nfd/fds vẫn là placeholder. Cần kiểm lại các phần này khi
ghép với B/C.

Runner kết thúc với exit status 0. Log có PID/counter trước–sau và xác nhận
7 lần tái sử dụng slot ở mỗi lượt. Lệnh `make -j2 kernel/kernel fs.img` của
production trước khi chuyển thư mục cũng thành công, log riêng
`production-build.txt`; kiểm bảng symbol
xác nhận không có syscall probe trong kernel production. `git diff --check`
đạt. Compiler kiểm cú pháp user fixture với `-Wall -Werror` đạt sau khi bổ sung
hiển thị số vòng lặp CPU-bound.

Build còn cảnh báo có sẵn trong usertests.c và cảnh báo linker RWX của xv6;
không sửa các phần ngoài phạm vi. Probe là fixture của phần A, không thay thế
kiểm thử sysinfo đầy đủ của nhóm.

## Bàn giao và việc phụ thuộc

1. C include `procinfo.h` từ ABI sysinfo hoặc thống nhất chuyển nguyên định nghĩa
   sang header ABI; không định nghĩa trùng struct/enum. Giữ danh sách slots ở kernel.
2. B dùng `info_meta_lock`/`info_epoch` đã khởi tạo; hoàn tất hook mọi writer FD/ref/
   type/mode, bao gồm lỗi và rollback. Đọc kỹ thứ tự khóa và các hook A đã đặt.
3. C cấp buffer đủ, gọi `collect_proc_info(out, slots, NPROC)`, kiểm epoch và ghép
   file/FD dưới metadata. `nfd`/`fds` hiện là placeholder 0, B phải điền tiếp.
4. C thêm syscall/copyout và user/sysinfotest chính thức; nhóm chạy lại toàn bộ
   F/P/S trên 1 và 3 CPU, đặc biệt cạnh tranh FD/ref và con trỏ user xấu.
5. B review khóa/lifecycle; C review hàng dữ liệu và test. Chưa có review đồng đội.

Phần A không thu thập `sz` vì PDF không bắt buộc RSS/RAM; không sửa assembly,
trap hoặc exec chỉ để đếm dispatch. Chưa làm PDF/ZIP/patch nộp của cả nhóm.
