# Kết quả kiểm thử Lab 2

Mã source đã kiểm tra ở commit `540b075a17fb82dcd082f9544360173560d47fec`. Nền Lab 1 là `db49314`.

- QEMU emulator version 10.2.2 (qemu-10.2.2-1.fc44)
- riscv64-linux-gnu-gcc (GCC) 16.2.1 20260819 (Red Hat Cross 16.2.1-1)
- RAM QEMU 128 MiB, lần lượt 1 và 3 CPU.
- Build sạch trả mã 0. SHA256 của 81 file build/test được lưu trong `build.txt` và đã đối chiếu lại với file hiện tại.

| Kiểm tra | 1 CPU | 3 CPU |
|---|---|---|
| pgtbltest, gồm mẫu trang 1/2/30 của MIT 2023 | PASS | PASS |
| memorytest M1–M7, ca biên, cha/con, đồng thời và hết RAM | PASS | PASS |
| sysinfotest Lab 1 | PASS | PASS |
| vmprint, ELF, mọi trang lá và quyền | PASS | PASS |
| Exec thường, exec lỗi, in lồng nhau | PASS | PASS |
| Trace read, exec, pgaccess, execprint | PASS | PASS |
| Toàn bộ 60 bài usertests -q | PASS | PASS |
| usertests execout, lỗi giữa chừng khi hết RAM | PASS | PASS |

Mỗi cấu hình chạy 15 lệnh shell được kiểm tra tự động. Có 61 ca usertests trên mỗi cấu hình, ngoài các bài Lab 1/Lab 2. Cả hai log kết thúc bằng `RESULT: PASS`. Toàn bộ trình chạy kết thúc với `LAB2 INTEGRATION PASS` và mã 0.

## Đọc log và chạy lại

- `cpu1.txt`, `cpu3.txt` là console đầy đủ, gồm cả thông báo page fault chủ động của một số usertests. Các thông báo này đi kèm kết quả OK và ALL TESTS PASSED.
- `leaves-cpu1.txt`, `leaves-cpu3.txt` ghi đầy đủ địa chỉ ảo và quyền của sáu trang lá trong demo echo.
- `build.txt` chứa SHA256 nguồn và stdout/stderr của build.
- Chạy lại bằng `python3 tests/run_lab2.py` từ repo hoặc từ thư mục bất kỳ. Trình chạy dùng bản sao disk image trong `/tmp` để mỗi cấu hình bắt đầu từ cùng ảnh gốc.

## Cảnh báo build có sẵn

Các warning còn lại thuộc mã kế thừa, gồm `fsblocks` trong usertests, kiểu hàm `rwsbrk` trong bảng usertests và ELF LOAD segment có RWX của kernel/initcode/forktest. Phần mã Lab 2 được thêm không sinh warning mới. Các warning này không ngăn build hoặc test.

## Rà soát lại sau triển khai

- Đã đọc lại đề PDF, các liên kết ẩn, chương 3 sách local và nguồn tham khảo trực tuyến. Manual release 2019 không tải được bằng công cụ web, nên quy tắc A/D và TLB được kiểm tra bằng manual RISC-V chính thức hiện hành.
- Đã đọc lại toàn bộ diff Lab 2, đường gọi syscall, exec, lỗi copyout, khóa freelist và cập nhật ABI.
- Đã kiểm tra không có output vmprint trong boot/exec thường, đúng sáu trang lá demo và không in khi exec thất bại.
- Hai bản patch được kiểm tra `git apply --check --whitespace=error` và áp dụng thật trên cây nền tạm, sau đó đối chiếu toàn bộ file với source branch.
- Source zip được xuất từ commit production, không có binary, disk image, .git hoặc tài liệu/kiểm thử chỉ dành cho review.
- Báo cáo PDF được render và kiểm tra trực quan đủ bốn trang, gồm bảng giải thích mọi trang lá.

Giới hạn giao diện là tối đa 32 trang cho pgaccess, bitmask 4 byte và sysinfo ABI phiên bản 2. Kernel và user phải được build lại cùng header. Chưa dùng bộ chấm riêng hoặc quy định ngoài PDF của giảng viên.
