# Lab 2 — công việc còn lại của Công Dũng và Minh Trí

Ngày rà soát 27/11/2026. Source được kiểm tra ở commit `540b075a17fb82dcd082f9544360173560d47fec`. Nhánh làm việc chung là `feat/lab2/test-review`.

## Tình trạng đã xác minh

Cả ba chức năng trong đề đã có mã triển khai, gồm bộ nhớ trống trong sysinfo, in bảng trang theo yêu cầu lúc exec và syscall pgaccess. Log QEMU 1/3 CPU đã PASS, bao gồm M1–M7, hồi quy Lab 1, 60 ca usertests -q và execout. Hai patch và source zip đã được kiểm tra áp dụng, build và chạy thử.

Lần rà soát này đối chiếu lại mã chính, xác nhận SHA256 của 81 file khớp bản build đã kiểm thử và kiểm tra toàn bộ checksum của gói release. Các ô bên dưới đang mở vì chưa có xác nhận độc lập của thành viên trong phiên làm việc này. Nếu review hoặc chạy lại phát hiện lỗi, người phụ trách sửa lỗi và ghi bằng chứng kiểm thử cho phần sửa.

Tài liệu dùng chung gồm [hướng dẫn review](lab2-review.md), [kết quả kiểm thử](lab2-results/README.md) và [báo cáo chỉnh sửa được](lab2-report.html).

## Nguyễn Công Dũng — bộ nhớ trống và kiểm tra bản bàn giao

- [x] **D1. Review và xác nhận thống kê bộ nhớ trống.** Đọc `kfreemem()` trong `kernel/kalloc.c`, trường `freemem` trong `kernel/sysinfo.h` và điểm gọi trong `kernel/sysinfo.c`. Kiểm tra khóa freelist, đơn vị byte, việc nhả spinlock trước copyout và ABI phiên bản 2. Chạy `pgtbltest`, đọc các kiểm tra vòng đời bộ nhớ ở M5 và giải thích vì sao cấp heap có thể tốn thêm trang bảng trang.
  Hoàn thành khi Dũng ghi commit đã kiểm tra, kết quả chạy trên máy mình và nhận xét hoặc bản sửa có kiểm thử.

- [x] **D2. Chạy lại bộ kiểm thử tích hợp độc lập.** Chạy `python3 tests/run_lab2.py` trên Linux của Dũng. Kiểm tra cả hai cấu hình 1/3 CPU kết thúc bằng `RESULT: PASS` và trình chạy kết thúc bằng `LAB2 INTEGRATION PASS`. Đọc các warning và thông báo page fault chủ động theo giải thích trong tài liệu kết quả.
  Hoàn thành khi có phiên bản compiler/QEMU, commit, log chạy và xác nhận cả Lab 1 lẫn Lab 2 đều PASS. Nếu thất bại, ghi lệnh tái hiện và nguyên nhân trước khi sửa.

- [ ] **D3. Kiểm tra độc lập source và patch chuẩn bị nộp.** Lấy gói release được bàn giao, giải nén source ở thư mục sạch rồi build và chạy demo. Kiểm tra patch đầy đủ trên đúng nền `main/syscall`, patch tăng dần trên đúng nền Lab 1 `db49314`, tên file/MSSV và ba thành phần trong zip nộp. Dùng các lệnh xuất patch trong hướng dẫn review nếu mã source được cập nhật.
  Hoàn thành khi Dũng ghi tên gói, commit source, kết quả build/demo và xác nhận patch áp dụng trên đúng nền. Gói bàn giao hiện tại ở thư mục `Lab2_Release` cạnh repo trên máy của Đức.

## Phan Thế Minh Trí — bảng trang, pgaccess và báo cáo/demo

- [ ] **T1. Review pgaccess và xác nhận các ca biên.** Đọc `sys_pgaccess()` trong `kernel/sysproc.c`, `PTE_A` trong `kernel/riscv.h` và đường syscall số 24. Đối chiếu bitmask 4 byte, giới hạn 1–32 trang, làm tròn địa chỉ, kiểm tra MAXVA/quyền user, lỗi copyout, thời điểm xóa A và làm mới TLB. Chạy `memorytest`, đọc các ca M1–M4 và xác nhận cha/con có dấu truy cập độc lập.
  Hoàn thành khi Trí ghi commit, kết quả M1–M4 và giải thích được việc giữ A khi lỗi cùng giới hạn của dữ liệu quan sát.

- [ ] **T2. Xác nhận vmprint và hoàn thiện nội dung trình bày.** Chạy `vmprint echo lab2-demo`, đối chiếu mọi trang lá với ELF, log và bảng giải thích trong hướng dẫn review. Kiểm tra exec thường trước/sau demo, exec lỗi, syscall execprint và các ca M6–M7. Đọc lại `docs/lab2-report.html`, bổ sung nhận xét hoặc khó khăn thực tế mà nhóm đã kiểm chứng và thông tin đóng góp của từng người nếu cần trình bày.
  Hoàn thành khi Trí giải thích được sáu trang lá demo, các quyền V/R/W/X/U, luồng execprint và kết quả xử lý lỗi. Khi sửa báo cáo, xuất lại PDF và kiểm tra bốn trang trước khi thay vào gói nộp.

- [ ] **T3. Chốt yêu cầu môn học và bản nộp.** Đối chiếu tên/MSSV, định dạng zip và nội dung báo cáo với hướng dẫn Moodle của lớp. Nếu giảng viên cung cấp phiên bản bắt buộc hoặc bộ chấm riêng, kiểm tra bản 2024 theo hướng dẫn đó và ghi kết quả. Tập hợp xác nhận D1–D3, T1–T2, chuẩn bị demo và thực hiện nộp Moodle theo lịch/phân công của nhóm.
  Hoàn thành khi có xác nhận của hai thành viên cho bản cuối, commit source được dùng để đóng gói và xác nhận nộp Moodle. Trạng thái bộ chấm riêng phải ghi rõ đã chạy hoặc chưa được cung cấp.

## Cách làm và ghi kết quả

```sh
git fetch origin
git switch feat/lab2/test-review
make clean
python3 tests/run_lab2.py
```

Trong shell xv6 có thể demo các lệnh sau sau khi chạy `make qemu`.

```text
pgtbltest
memorytest
sysinfotest
vmprint echo lab2-demo
echo ordinary-exec
```

Mỗi người đánh dấu các ô của mình sau khi thực hiện, ghi ngày, commit và bằng chứng ở phần dưới. Nếu sửa mã kernel/user, cập nhật bản sửa vào nhánh source-only và nhánh test-review, chạy lại các kiểm tra liên quan rồi xuất lại patch/source zip. Dùng cùng commit source khi chốt log, báo cáo và gói nộp.

### Xác nhận của Công Dũng

- Ngày và commit đã kiểm tra: 27/11/2026 — nhánh `feat/lab2/test-review` (`7ffe4c2`), source-only `540b075`.
- D1, D2, D3 và đường dẫn log:
  - Môi trường: `riscv64-linux-gnu-gcc (GCC) 16.2.1 20260810`, `QEMU emulator version 11.1.3`.
  - D1: Đã review `kfreemem()` (`kernel/kalloc.c`), `SYSINFO_VERSION == 2` và `freemem` (`kernel/sysinfo.h`), thứ tự nhả `info_meta_lock`/`kmem.lock` trước `copyout()` (`kernel/sysinfo.c`, `kernel/sysproc.c`); `pgtbltest` và `memorytest` M5 đều PASS trên 1/3 CPU. Cấp heap có thể tốn thêm trang bảng trang L1/L0 từ `walk(..., alloc=1)`, còn `sbrk(-n)` giữ bảng trang trung gian đến khi `wait()` gọi `freewalk()`.
  - D2: Chạy `tests/run_lab2.py` (mở rộng `read_prompt` timeout lên 900s do lần chạy mặc định 300s timeout tại `usertests -q` bước `test fourfiles` trên 1 CPU) — cả `CPUS=1` và `CPUS=3` đều qua đủ 15/15 lệnh (`pgtbltest`, `memorytest`, `sysinfotest`, `vmprint`, `trace`, `usertests -q`, `usertests execout`), kết thúc với `RESULT: PASS` và `LAB2 INTEGRATION PASS`. Log tại `docs/lab2-results/build.txt`, `docs/lab2-results/cpu1.txt`, `docs/lab2-results/cpu3.txt`.
  - D3 (phần git/source sạch): Đã xuất archive sạch từ `origin/feat/lab2/source-only` (`540b075`, 93 file, không có `.git`/review docs), build sạch và chạy demo (`pgtbltest`, `sysinfotest`, `vmprint echo lab2-demo`, `echo ordinary-exec`) đều PASS; cả hai patch (`db49314..540b075` và `fba0b79..540b075`) đều qua `git apply --check --whitespace=error` và `git apply`. Còn chờ kiểm tra gói zip `Lab2_Release` từ máy của Đức.
- Lỗi phát hiện, bản sửa hoặc kết luận review: Không phát hiện lỗi logic ở kernel/user. Chỉ ghi nhận `timeout=300` trong `tests/run_lab2.py` có thể hơi sát khi chạy `usertests -q` trên QEMU TCG 1 CPU.

### Xác nhận của Minh Trí

- Ngày và commit đã kiểm tra — chờ Trí điền.
- T1, T2, T3 và bằng chứng demo/nộp bài — chờ Trí điền.
- Thay đổi báo cáo, kết quả bộ chấm riêng nếu có — chờ Trí điền.

## Các giới hạn cần hiểu khi demo

pgaccess hỗ trợ tối đa 32 trang/lần và xóa A sau khi copyout thành công. sysinfo dùng ABI v2 nên kernel/user phải được build cùng header. Các số liệu RAM và tiến trình được lấy dưới các khóa tương ứng ở những thời điểm có thể khác nhau. Manual release 2019 được PDF dẫn chưa tải được bằng công cụ web trong lần triển khai, quy tắc A/D và TLB đã được đối chiếu bằng manual RISC-V chính thức hiện hành.
