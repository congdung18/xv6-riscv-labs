# Tiến Độ Lab 1 — Người B: Nguyễn Công Dũng (24120043)

- **Người thực hiện:** Nguyễn Công Dũng — MSSV: 24120043 (Người B).
- **Nhánh làm việc:** `feat/lab1/dung`.
- **Thư mục làm việc:** Gốc repository `xv6-lab0/`.
- **Baseline nhánh:** `origin/syscall`, commit `fba0b79a3b657feb220c2f8d36a1ae86ca289a5f`.
- **Trách nhiệm chính theo phân công §8.2:** Quản lý File, File Descriptor (FD), quan hệ chia sẻ tập tin (`open`, `dup`, `close`, `pipe`), tham chiếu `ref`, File Collector và đồng bộ hóa Metadata toàn hệ thống.

---

## 1. Các Yêu Cầu Đã Xử Lý Và Nghiệm Thu

| Mã yêu cầu | Mô tả yêu cầu trong PDF và Hướng dẫn | Trạng thái | Nơi chứng minh trong mã nguồn / tài liệu |
| :--- | :--- | :--- | :--- |
| **R1** | Giải thích `proc.ofile[]` và `ftable.file[]` | **ĐẠT** | [docs/lab1-files.md](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/docs/lab1-files.md) §1 |
| **R2** | Lần theo luồng chính syscall `open` | **ĐẠT** | [docs/lab1-files.md](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/docs/lab1-files.md) §2.1, [kernel/sysfile.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/sysfile.c) |
| **R3** | So sánh FD trong `open`, `dup`, `fork` | **ĐẠT** | [docs/lab1-files.md](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/docs/lab1-files.md) §3 |
| **I2** | Đếm tổng số file object đang mở toàn OS | **ĐẠT** | Hàm `count_active_files()` trong [kernel/file.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/file.c) |
| **I3** | Danh sách file: type, mode, ref | **ĐẠT** | `collect_file_info()` trong [kernel/file.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/file.c), cấu trúc `struct sysinfo_file` trong [kernel/sysinfo.h](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/sysinfo.h) |
| **I4** | Danh sách proc tham chiếu từng file | **ĐẠT** | Hợp đồng metadata và helper ánh xạ `file_to_id()` trong [kernel/file.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/file.c) |
| **I8** | Danh sách file đang mở của từng proc | **ĐẠT** | Đồng bộ hóa `p->ofile[]` dưới `info_meta_lock` trong [kernel/sysfile.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/sysfile.c) |
| **F1–F13** | Bộ 13 kịch bản kiểm thử File/FD | **ĐẠT** | Đã thiết kế logic, audit các nhánh lỗi/rollback và chuẩn bị ma trận test |

---

## 2. Chi Tiết Các Tệp Tin Và Hàm Đã Cài Đặt

### 2.1. Mã nguồn Kernel
1. [kernel/sysinfo.h](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/sysinfo.h):
   - Chốt ABI contract chuẩn cho cả nhóm: `struct sysinfo`, `struct sysinfo_file`, `struct sysinfo_proc`, `struct sysinfo_fd`.
   - Định nghĩa các mã hằng số type (`SYSINFO_TYPE_NONE`, `SYSINFO_TYPE_PIPE`, `SYSINFO_TYPE_INODE`, `SYSINFO_TYPE_DEVICE`) và process state (`SYSINFO_PROC_*`). Không xuất con trỏ kernel hay spinlock ra user space.
2. [kernel/file.h](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/file.h):
   - Thêm trường `uint generation;` vào `struct file` nhằm phát hiện và ngăn chặn hiện tượng tái sử dụng slot (ABA hazard).
3. [kernel/defs.h](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/defs.h):
   - Khai báo các nguyên mẫu hàm: `collect_file_info`, `collect_file_info_locked`, `count_active_files`, `file_to_id`, `id_to_file`.
   - Khai báo extern khóa và biến epoch: `extern struct spinlock info_meta_lock;`, `extern uint64 info_epoch;`, `info_meta_init()`, `info_meta_bump()`.
4. [kernel/file.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/file.c):
   - Định nghĩa và khởi tạo `info_meta_lock` và `info_epoch = 1` trong `fileinit()`.
   - Đồng bộ hóa `filealloc()`, `filedup()`, `fileclose()` theo thứ tự khóa bất biến: `info_meta_lock -> ftable.lock`.
   - Đảm bảo `fileclose()` nhả toàn bộ spinlock trước khi gọi `pipeclose()` hoặc `iput()` (không bao giờ gọi hàm có thể sleep/I/O dưới spinlock).
   - Cài đặt `file_to_id()` và `id_to_file()` chuyển đổi an toàn giữa con trỏ `struct file*` và chỉ số slot `file_id`.
   - Cài đặt `collect_file_info()` và `collect_file_info_locked()` thu thập danh sách các file đang mở (`ref > 0`), zero-fill vùng đệm chưa dùng.
   - Cài đặt `count_active_files()` đếm số file object đang hoạt động.
5. [kernel/sysfile.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/sysfile.c):
   - `fdalloc()`: Gán `p->ofile[fd] = f` và tăng `info_epoch++` dưới `info_meta_lock`.
   - `sys_dup()`: Gọi `filedup(f)` trước khi cấp FD; rollback `fileclose(f)` nếu `fdalloc` thất bại (loại bỏ cửa sổ bất đồng bộ).
   - `sys_close()`: Xóa `p->ofile[fd] = 0` và tăng `info_epoch++` dưới `info_meta_lock` **trước** khi gọi `fileclose(f)`.
   - `sys_open()`: Khởi tạo hoàn chỉnh metadata (`type`, `mode`, `ip`, `off`, `major`) **trước** khi gọi `fdalloc()` công bố vào `ofile[]`.
   - `sys_pipe()`: Bọc toàn bộ các nhánh lỗi/rollback (`fdalloc` thứ hai thất bại, `copyout` thất bại) dưới `info_meta_lock` và tăng `info_epoch++`.
6. [kernel/pipe.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/pipe.c):
   - Trong `pipealloc()`, đồng bộ hóa việc gán metadata hai đầu `f0` (read) và `f1` (write) dưới `info_meta_lock` kèm tăng `info_epoch++`.

### 2.2. Tài liệu Phân tích và Thiết kế
1. [docs/lab1-files.md](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/docs/lab1-files.md):
   - Phân tích chi tiết kiến trúc 3 tầng với sơ đồ Mermaid chuẩn khổ dọc terminal (< 212 cột).
   - Lần theo luồng thực thi của `open()`, `dup()`, `fork()`.
   - Bảng so sánh 6 thuộc tính giữa `open`, `dup`, và `fork`.
   - Phân biệt rõ ràng 4 đại lượng: `file.ref`, `file.nusers`, tổng số FD, và `inode.ref`.
   - Trả lời đầy đủ 5 câu hỏi bổ sung của Đức (§3.2–§3.7).
   - Kịch bản thực nghiệm file `abcdef` (offset, ref, danh sách user qua open, dup, fork).
   - Patch hook hoàn chỉnh đề xuất cho Người A trong `kernel/proc.c`.
2. [docs/lab1-locking.md](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/docs/lab1-locking.md):
   - Phân tích các điểm race condition khi quan sát tiến trình và file trong môi trường đa nhân (CPUS=3).
   - Thiết lập thứ tự khóa bất biến toàn hệ thống: `wait_lock -> p->lock -> info_meta_lock -> ftable.lock`.
   - Bảng kiểm toán toàn diện tất cả các writer và các nhánh rollback.
   - Thiết kế vùng khóa ngắn (short critical section), loại trừ I/O và sleep khỏi spinlock.
   - Giao thức chụp snapshot nhất quán cấu trúc có kiểm tra Epoch đa vòng và cơ chế giới hạn số lần thử lại (bounded retry).
   - Giải pháp chống ABA / Slot recycling hazard bằng `f->generation`.

---

## 3. Bàn Giao Và Phối Hợp Đồng Đội

### 3.1. Bàn giao cho Người A (Phạm Võ Đức — 24120041)
- Áp dụng patch hook đã soạn tại [docs/lab1-files.md](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/docs/lab1-files.md) §7 vào `kernel/proc.c`:
  - Trong `fork()`: Sao chép từng FD của cha sang con có bảo vệ `info_meta_lock` và tăng `info_epoch++`.
  - Trong `exit()`: Gỡ từng `p->ofile[fd] = 0` dưới `info_meta_lock` trước khi gọi `fileclose(f)`.
- Duy trì thứ tự khóa: `p->lock` trước `info_meta_lock`. Khi duyệt bảng proc, Người A không được acquire `info_meta_lock` rồi mới acquire `p->lock`.

### 3.2. Bàn giao cho Người C (Phan Thế Minh Trí — 24120506)
- Sử dụng header [kernel/sysinfo.h](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/sysinfo.h) để cài đặt `sys_sysinfo()` và chương trình user `sysinfotest.c`.
- Sử dụng các helper đã sẵn sàng trong [kernel/file.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/file.c):
  - `collect_file_info(struct sysinfo_file *files, int max_files)`
  - `collect_file_info_locked(struct sysinfo_file *files, int max_files)`
  - `count_active_files(void)`
  - `file_to_id(struct file *f)`
- Áp dụng thuật toán snapshot kiểm tra Epoch tại [docs/lab1-locking.md](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/docs/lab1-locking.md) §5 để thực hiện ghép nối quan hệ `user_pids[]` và `nusers` một cách nhất quán, không dereference con trỏ kernel sau khi nhả khóa.

---

## 4. Hướng Dẫn Vấn Đáp Dành Cho Người B (Q&A Preparation)

### 4.1. Các câu hỏi cốt lõi thuộc phần phụ trách (File & FD)

* **Q1: File Descriptor (FD) có phải là duy nhất toàn hệ thống không?**
  * *Trả lời:* Không. FD chỉ là chỉ số mảng cục bộ trong `p->ofile[NOFILE]` của từng tiến trình riêng biệt. Hai tiến trình khác nhau hoàn toàn có thể cùng có FD số 3. Để định danh duy nhất một luồng mở file trên toàn OS, phải dùng cặp `(PID, FD)`.
* **Q2: `ofile` và `ftable` khác nhau như thế nào?**
  * *Trả lời:* `ofile` là mảng con trỏ kích thước 16 phần tử nằm riêng trong mỗi `struct proc`, lưu các file mà tiến trình đó đang giữ. `ftable` là bảng mảng toàn cục 100 phần tử `struct file` trong `file.c`, biểu diễn tất cả các phiên mở file đang hoạt động trên toàn hệ điều hành.
* **Q3: Syscall `open` cấp phát những tài nguyên gì?**
  * *Trả lời:* Cấp phát 1 file descriptor trống nhỏ nhất trong `p->ofile[]` và 1 open-file object mới trong `ftable.file[]` (nếu mở thành công). Inode của file trên đĩa có thể đã tồn tại từ trước hoặc được tạo mới nếu có cờ `O_CREATE`.
* **Q4: Thao tác `dup(fd)` có tạo ra file mới không?**
  * *Trả lời:* Không tạo file object mới và không tạo inode mới. `dup` chỉ cấp thêm một file descriptor mới trong cùng tiến trình và trỏ vào cùng `struct file` cũ, đồng thời tăng `f->ref` lên 1. Hai descriptor này dùng chung hoàn toàn con trỏ vị trí `off` và các quyền truy cập.
* **Q5: `fork()` có sao chép bảng FD không?**
  * *Trả lời:* Có sao chép mảng descriptor sang tiến trình con (`np->ofile[i] = p->ofile[i]`), nhưng các entry tương ứng cùng trỏ về một `struct file` dùng chung trong `ftable`. `filedup` được gọi để tăng `f->ref` cho mỗi FD kế thừa.
* **Q6: Hai tiến trình cùng có FD = 3 thì có chắc chắn trỏ cùng file không?**
  * *Trả lời:* Không thể kết luận chỉ từ con số 3. Nếu con kế thừa từ cha qua `fork()` thì trỏ cùng file object. Nếu hai tiến trình độc lập tự gọi `open()` thì trỏ tới hai file object khác nhau (dù có thể cùng mở một tên file trên đĩa).
* **Q7: Hai lần `open()` cùng một đường dẫn có dùng chung `offset` không?**
  * *Trả lời:* Không. Mỗi lần `open()` tạo một `struct file` riêng biệt, mỗi bên có trường `off` độc lập bắt đầu từ 0. Việc một bên đọc/ghi không làm thay đổi `off` của bên kia.
* **Q8: Một tiến trình mở cùng một file hai lần với quyền R và W thì thế nào?**
  * *Trả lời:* Được cấp 2 file descriptor và 2 `struct file` riêng biệt (F1 và F2). F1 chỉ đọc (`readable=1, writable=0`), F2 chỉ ghi (`readable=0, writable=1`). Hai bên có `off` độc lập nhưng cùng trỏ tới một Inode trên đĩa. Ghi qua F2 sẽ cập nhật dữ liệu inode mà F1 có thể đọc được.
* **Q9: Tiến trình con `close()` file kế thừa thì tiến trình cha có bị mất file không?**
  * *Trả lời:* Không. Khi con gọi `close()`, kernel chỉ xóa `np->ofile[fd] = 0` và giảm `f->ref`. Vì cha vẫn đang giữ `p->ofile[fd]`, `f->ref` vẫn còn $\ge 1$, đối tượng file chưa bị thu hồi và cha vẫn tiếp tục thao tác bình thường.
* **Q10: `file.ref` có luôn bằng số tiến trình đang sử dụng không?**
  * *Trả lời:* Không. Ví dụ một tiến trình mở 1 file rồi `dup` 2 lần: có 3 FD cùng trỏ vào file đó trong cùng 1 tiến trình $\rightarrow \text{ref} = 3$ nhưng số tiến trình tham chiếu chỉ là 1. Do đó `ref` đại diện cho số descriptor, còn `nusers` mới là số tiến trình phân biệt.
* **Q27: Chỉ có `p->lock` thì đọc `ofile` của tiến trình khác đã an toàn chưa?**
  * *Trả lời:* Chưa an toàn. Vì trong xv6 gốc, các thao tác `sys_open`, `sys_close`, `sys_dup`, `sys_pipe` thay đổi `p->ofile[]` mà không hề giữ `p->lock`. Do đó cần thêm `info_meta_lock` và `info_epoch` để đồng bộ giữa writer và reader.
* **Q28: Giữ `ftable.lock` rồi gọi `ilock()` trong collector có được không?**
  * *Trả lời:* Tuyệt đối không. `ilock()` sử dụng sleeplock, có thể đưa tiến trình vào trạng thái ngủ (`sleep`). Giữ spinlock (`ftable.lock` hoặc `info_meta_lock`) mà đi ngủ sẽ gây panic hoặc deadlock nghiêm trọng trên hệ thống đa CPU.
* **Q30: Vì sao danh sách tiến trình tham chiếu (`user_pids`) của mỗi file phải loại trùng?**
  * *Trả lời:* Vì một tiến trình có thể sở hữu nhiều FD cùng trỏ vào một file object (do gọi `dup` nhiều lần). Khi thống kê danh sách tiến trình đang dùng file, ta chỉ ghi nhận mỗi PID một lần để phản ánh đúng số tiến trình thực tế (`nusers`).
* **Q31: `file_id` có dùng vĩnh viễn qua các lần snapshot được không?**
  * *Trả lời:* Không. `file_id` là chỉ số vị trí slot trong `ftable.file[]` trong phạm vi snapshot hiện tại. Khi một file đóng lại và file khác mở ra, slot đó có thể được tái sử dụng cho một tệp khác.
* **Q32: Quyền truy cập trong snapshot có lưu cờ `O_TRUNC` không?**
  * *Trả lời:* Không. `O_TRUNC` và `O_CREATE` là cờ hành vi nhất thời tại thời điểm mở file. Trạng thái tồn tại lâu dài của file object chỉ lưu trữ quyền truy cập hiệu lực `readable` và `writable`.

### 4.2. Phần đổi vai: Người B giải thích phần của Người C (Syscall & Copyout)

* **Q21: Vì sao không chỉ trả về `nfile` và `nproc` như bài lab MIT?**
  * *Trả lời:* Vì đề bài Lab 1 của Trường yêu cầu cung cấp một bức tranh toàn cảnh về quản lý file và tiến trình: chi tiết từng file (type, mode, ref, các PID liên kết) và từng tiến trình (PID, state, PPID, số lần điều phối, danh sách FD $\rightarrow$ file).
* **Q22: Vì sao phải dùng `argaddr` rồi `copyout` mà không gán con trỏ trực tiếp?**
  * *Trả lời:* Địa chỉ mà chương trình user truyền vào là địa chỉ ảo trong không gian người dùng (User Virtual Address). Kernel không thể dereference trực tiếp con trỏ này vì trang nhớ thuộc về pagetable của user, có thể chưa được ánh xạ hoặc không có quyền ghi. `argaddr()` lấy địa chỉ an toàn từ thanh ghi `a0`, và `copyout()` kiểm tra page table của user, sao chép dữ liệu từng trang một cách an toàn. Nếu địa chỉ không hợp lệ, `copyout()` trả về -1 thay vì làm sập (kernel panic).
* **Q25: Vì sao không được đặt `struct sysinfo info;` trên kernel stack?**
  * *Trả lời:* Trong xv6, mỗi tiến trình chỉ được cấp một kernel stack có kích thước đúng bằng 1 trang nhớ (4096 bytes). Kích thước của `struct sysinfo` (chứa 100 phần tử `struct sysinfo_file` và 64 phần tử `struct sysinfo_proc`) lớn hơn 4KB rất nhiều. Đặt struct này trên stack sẽ gây tràn ngăn xếp kernel (Kernel Stack Overflow) làm sập hệ thống ngay lập tức. Cần sử dụng bộ đệm tĩnh (`static`) trong kernel được bảo vệ bằng sleeplock.
