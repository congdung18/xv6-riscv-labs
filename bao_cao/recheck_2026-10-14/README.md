# Kiểm tra lại Lab 0 — 14/10/2026

## Kết quả

- Build sạch: thành công; xem `build.txt`.
- Bộ kiểm thử Người 3: 54/54 mục ở 1 CPU và 54/54 ở 3 CPU; xem `kiem_thu_cpu1.txt`, `kiem_thu_cpu3.txt` và log từng ca trong `cpu1/`, `cpu3/`.
- Sáu test trace của script trong repo: 6/6 đạt; xem `grade_trace.txt`.
- Báo cáo: `../../24120041_24120043_24120506_Report.pdf`, 3 trang A4; nội dung từ `../../Lab0_Bao_Cao_Tong_Hop.md`, không có phần tài liệu tham khảo hoặc nhật ký thao tác kiểm tra.

## Cách thực hiện

Source và cấu hình được sao chép vào thư mục tạm ghi trong `workspace.txt`. Không sửa code chức năng hoặc chạy clean trong checkout gốc. `moi_truong.txt` ghi thời điểm, commit, nhánh, phiên bản GCC/QEMU và SHA-256 của các tệp tích hợp cùng README; các mã băm đã được kiểm tra khớp lại sau khi chạy test.

Trong bản sao source:

```sh
make clean
make -j2 kernel/kernel fs.img
```

Từ checkout gốc, với `WORKSPACE` là đường dẫn bản sao source:

```sh
python3 nguoi3/run_p3_tests.py --cwd "$WORKSPACE" --cpus 1 --log-dir bao_cao/recheck_2026-10-14/cpu1
python3 nguoi3/run_p3_tests.py --cwd "$WORKSPACE" --cpus 3 --log-dir bao_cao/recheck_2026-10-14/cpu3
```

Sau đó, trong bản sao source:

```sh
python3 grade-lab-syscall --color never trace
```

Script chấm cần socket GDB cục bộ của QEMU. Lượt bị sandbox chặn không phải lỗi tính năng; kết quả trong `grade_trace.txt` là lượt chạy lại được phép mở socket và kết thúc thành công.

## Giới hạn

Build còn cảnh báo ở mã xv6 hiện có, gồm biến không dùng, kiểu con trỏ hàm của usertests và các segment RWX. Không sửa những phần ngoài phạm vi báo cáo. Không chạy toàn bộ script chấm, toàn bộ usertests hoặc chạy lại các kernel đột biến. Kết quả 6/6 không phải tổng điểm Lab 0 theo PDF; kết quả chỉ áp dụng cho source đã ghi nhận, không thay thế xác nhận gói patch/source ZIP cuối cùng.
