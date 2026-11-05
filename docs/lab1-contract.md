# Lab 1 — Hợp đồng tích hợp A/B/C

## Nguồn và phạm vi

Nhánh chung: `feat/lab1/integration`, tạo trực tiếp trong repository từ
`feat/lab1/duc` (`ec3bf53`). Merge `origin/feat/lab1/dung` (`54952b6`), sau đó
`origin/minh-tri` (`0532129`, lấy mới từ origin). Không đổi ba nhánh nguồn.

Tại thời điểm tích hợp, không tìm thấy `./Lab1_Huong_Dan_Va_Phan_Cong.md`,
`../notes`, `../Lab1_File_Process.pdf`, kể cả bản hướng dẫn trong lịch sử Git.
Vì vậy chưa thể xác nhận đã đọc lại các bản gốc. Việc đối chiếu hiện tại dựa
trên [phân tích tiến trình](./lab1-process.md), [phân tích file](./lab1-files.md),
[thiết kế khóa](./lab1-locking.md), các báo cáo A/B và mã của ba nhánh.

## Quyết định giải quyết xung đột

- Giữ collector tiến trình của A với kiểm tra capacity/null, `wait_lock`,
  `p->lock`, bộ đếm scheduler và epoch cho cấp/thu hồi slot, đổi cha.
- Chỉ định nghĩa một `info_meta_lock`/`info_epoch` trong `proc.c`, khởi tạo
  trong `procinit`. `sysinfoinit` của C chỉ khởi tạo sleeplock cho buffer.
- Dùng `sysinfo_fd` và `sysinfo_proc` của A qua `procinfo.h`; dùng hàng file
  và phần đầu snapshot của C qua `sysinfo.h`. Không trả trường tên tiến trình
  mở rộng; các phần dùng ABI phải build lại cùng header.
- Dùng phần file/FD đã tích hợp của C (dựa trên nghiệp vụ B), giữ `generation`
  của B. `dup` công bố FD và tăng ref trong cùng khóa; `fdrelease` tách FD
  và giảm ref nguyên tử. Thu hồi inode/pipe luôn ngoài spinlock.
- Giữ xử lý lỗi `open` của C: khi hết FD, bỏ metadata inode khỏi object chưa
  công bố trước `fileclose`, tránh `iput` hai lần/khóa inode lặp của bản B.
- Bổ sung epoch cho mọi thay đổi file/FD và giữ thứ tự khóa
  `wait_lock -> p->lock -> info_meta_lock -> ftable.lock`.
- Bổ sung phần C chưa nối: object build, syscall handler, user prototype,
  assembly stub và chương trình kiểm thử thật. `trace=22`, `sysinfo=23`;
  syscall fixture `procprobe` chuyển sang 24, chỉ có trong bản test tạm.
- Không đưa lại patch nộp bài Lab 0 và thư mục `nguoi3` đã xóa trước đó.

## ABI và snapshot

`int sysinfo(struct sysinfo *out)` trả 0 khi chép đủ buffer, -1 khi pointer
không ghi được hoặc hết 64 lần thử do metadata thay đổi. Với -1, bỏ toàn bộ
buffer: copyout có thể đã ghi một phần. User dùng static buffer hoặc heap
(ví dụ `sbrk`), không đặt struct khoảng 39 KB lên stack.

`version=1`, `size=sizeof(struct sysinfo)`, `reserved=0`; các vùng chưa dùng
và padding được zero trước khi chép. `file_id` chỉ là slot trong snapshot,
không phải định danh bền vững. Có thể có file `FD_NONE`/`nusers=0` khi một
open/pipe đã cấp file object nhưng chưa công bố FD; `ref >= tổng liên kết FD`.

Collector chụp thông tin tiến trình dưới khóa tương ứng, kiểm tra epoch rồi
chụp file và FD cùng metadata lock. Ghép PID phân biệt và copyout sau khi
nhả spinlock, giữ static buffer bằng sleeplock. Trạng thái và `sched_count`
của các tiến trình không bảo đảm thuộc cùng một thời điểm toàn hệ thống.

## Kiểm thử và giới hạn

Chạy từ gốc repository:

```sh
python3 tests/run_lab1_integration.py
python3 tests/run_lab1_process.py
```

Runner tích hợp build kernel thật, chạy QEMU với `CPUS=1` và `CPUS=3`:
snapshot hai chiều FD/file/PID, zero tail, open/dup/fork, PPID, zombie/wait,
sched_count, lỗi con trỏ/read-only/cross-page, buffer nhiều trang không thẳng
hàng, hết FD/rollback open/dup/pipe/copyout, nhiều caller đồng thời và churn
pipe. Chạy thêm `filetest`, trace sysinfo/exec, usertests forkfork/reparent/exitwait.
Log tại [lab1-integration-tests](./lab1-integration-tests/).

Kết quả bản hợp nhất: build thành công; runner tích hợp PASS trên cả 1 và
3 CPU, bao gồm các ca rollback bổ sung. Build log ghi SHA256 của nguồn đã
kiểm để phân biệt với log bàn giao cũ. Các cảnh báo linker RWX và cảnh báo
trong usertests có sẵn ở baseline, không sửa trong phạm vi tích hợp.

Runner A kiểm lại P1–P9 và các regression tiến trình, log tại
[lab1-process-tests](./lab1-process-tests/). Đây là fixture collector riêng,
không thay thế kết quả syscall thật của runner tích hợp.
Kết quả chạy lại trên nguồn tích hợp: PASS trên cả 1 và 3 CPU.

Chưa kiểm toàn bộ usertests, hết `NFILE` toàn hệ thống hay toàn bộ ma trận
trong tài liệu gốc bị thiếu. Báo cáo A/B cũ là lịch sử bàn giao, không phải
khẳng định mọi ca kiểm thử của bản hợp nhất đã chạy.

Baseline `LAB=syscall` cố ý không zero trang ở `uvmalloc` (bài attack).
Do đó BSS/allocator user có thể chứa dữ liệu cũ; kiểm thử mới dùng `sbrk`
thay vì phụ thuộc `malloc` có BSS sạch. Không thay đổi hành vi bài attack
trong lần merge này; cấu hình này không phù hợp dùng như kernel an toàn.
