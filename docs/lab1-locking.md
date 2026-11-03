# Lab 1 — Thiết Kế Đồng Bộ Khóa và Giao Thức Quản Lý Metadata

**Tác giả:** Nguyễn Công Dũng — MSSV: 24120043 (Người B)  
**Nhánh làm việc:** `feat/lab1/dung`  
**Căn cứ tài liệu:** `Lab1_File_Process.pdf` (§4.2 I1–I4, I8), `Downloads/Lab1_Huong_Dan_Va_Phan_Cong.md` (§6, §8.2, §10 Q27–Q29).

---

## 1. Phân Tích Race Condition Trong Quản Lý File & Tiến Trình

### 1.1. Tại sao chỉ quét hai mảng `proc[]` và `ftable.file[]` là chưa đủ?
Trong xv6 nguyên bản:
1. `p->lock` chỉ bảo vệ các trường trạng thái điều phối (`state`, `chan`, `killed`, `xstate`, `pid`). `p->lock` **hoàn toàn không được giữ** khi tiến trình gọi `open()`, `close()`, `dup()`, `pipe()`. Do đó, observer không thể chỉ khóa `p->lock` để đọc an toàn `p->ofile[]`.
2. `ftable.lock` bảo vệ việc tìm slot trống và tăng/giảm `f->ref`. Tuy nhiên, `ftable.lock` **không bảo vệ** việc gán `p->ofile[fd] = f`, cũng như không bao quanh toàn bộ quá trình khởi tạo `f->type`, `f->readable`, `f->writable`.
3. Khi hệ thống chạy đa nhân (CPUS=3), một CPU có thể đang gọi `sysinfo` đọc bảng file, trong khi một CPU khác đang thực hiện `open()` hoặc `close()`. Nếu không có cơ chế đồng bộ cấp metadata:
   - Observer có thể thấy `p->ofile[fd]` trỏ tới một file object đang có `type = FD_NONE` hoặc mode chưa khởi tạo (nửa vời).
   - Observer có thể thấy một `struct file` vừa bị `fileclose` tái sử dụng nhưng `p->ofile[fd]` cũ chưa kịp gán 0.
   - Thống kê quan hệ giữa file và tiến trình (`user_pids[]`) sẽ bị lệch, không nhất quán.

### 1.2. Giải pháp: Khóa Metadata `info_meta_lock` và Bộ Đếm Phiên Bản `info_epoch`
Để giải quyết triệt để vấn đề mà không làm chậm các tác vụ I/O nặng:
- Giới thiệu **`struct spinlock info_meta_lock`** dùng chung toàn kernel.
- Giới thiệu **`uint64 info_epoch`** (tăng đơn điệu) đại diện cho số hiệu phiên bản của đồ thị liên kết File–Process.
- Mọi thao tác công bố (`publish`), gỡ bỏ (`detach`), rollback descriptor trong `ofile[]`, hoặc thay đổi trạng thái file object (`filealloc`, `filedup`, `fileclose`) bắt buộc phải cập nhật `info_epoch++` dưới sự bảo vệ của `info_meta_lock`.

---

## 2. Thứ Tự Khóa Toàn Hệ Thống (Strict Lock Hierarchy)

Để loại trừ hoàn toàn nguy cơ **Deadlock**, toàn bộ hệ thống phải tuân thủ nghiêm ngặt thứ tự ưu tiên khóa một chiều (từ ngoài vào trong):

```text
+---------------+      +-------------+      +------------------+      +---------------+
|   wait_lock   | ---> |   p->lock   | ---> |  info_meta_lock  | ---> |  ftable.lock  |
+---------------+      +-------------+      +------------------+      +---------------+
  (Mức cao nhất)                             (Khóa Metadata)           (Mức thấp nhất)
```

### Quy tắc bất biến:
1. **Một chiều duy nhất:** Luôn lấy khóa theo thứ tự từ trái sang phải. Khi nhả khóa, thực hiện theo thứ tự ngược lại (LIFO).
2. **Cấm tuyệt đối đảo chiều:**
   - Khi đang giữ `info_meta_lock`, **CẤM** lấy `p->lock` hoặc `wait_lock`.
   - Khi đang giữ `ftable.lock`, **CẤM** lấy `info_meta_lock`, `p->lock`, hoặc `wait_lock`.
3. **Độc lập với Sleeplock:** Khóa bảo vệ bộ đệm `sysinfo` (`sysinfo_sleeplock`) là sleeplock dành riêng cho việc tuần tự hóa các lời gọi syscall của user. Khóa này độc lập và phải được lấy trước khi vào thu thập dữ liệu bằng spinlock.
4. **Không gọi hàm có khả năng Sleep dưới Spinlock:** Khi đang giữ `info_meta_lock` hoặc `ftable.lock`, **TUYỆT ĐỐI KHÔNG** được gọi:
   - Cấp phát bộ nhớ: `kalloc()`, `kfree()`.
   - Logging / Giao dịch đĩa: `begin_op()`, `end_op()`.
   - Thao tác Inode: `ilock()`, `iput()`, `iunlockput()`, `readi()`, `writei()`.
   - Điều phối / Ngủ: `sleep()`, `sched()`, `yield()`, `copyout()`.

---

## 3. Bảng Kiểm Toán Toàn Diện Các Điểm Ghi (Writer Audit Table)

Toàn bộ các điểm ghi (writer) sửa đổi `ofile[]`, `f->ref`, `f->type`, `f->readable`, `f->writable`, `f->pipe` đều đã được kiểm toán và bọc bảo vệ chính xác:

| Tập tin mã nguồn | Hàm thực thi | Thao tác thay đổi | Khóa bảo vệ | Cập nhật Epoch? | Xử lý nhánh lỗi / Rollback |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `kernel/file.c` | `filealloc()` | Cấp slot file mới, đặt `ref=1`, `generation++` | `info_meta_lock` $\rightarrow$ `ftable.lock` | `info_epoch++` | Nếu hết slot: Nhả 2 khóa, trả về 0 an toàn. |
| `kernel/file.c` | `filedup()` | Tăng `f->ref++` | `info_meta_lock` $\rightarrow$ `ftable.lock` | `info_epoch++` | Panic nếu `f->ref < 1`. |
| `kernel/file.c` | `fileclose()` | Giảm `f->ref--`; nếu về 0 thì gán `ref=0, type=FD_NONE` | `info_meta_lock` $\rightarrow$ `ftable.lock` | `info_epoch++` | **Nhả cả 2 spinlock trước** khi gọi `pipeclose` hoặc `iput` để tránh deadlock/sleep. |
| `kernel/sysfile.c` | `fdalloc()` | Tìm slot trống và gán `p->ofile[fd] = f` | `info_meta_lock` | `info_epoch++` | Nếu hết slot (đã đủ 16 FD): Nhả khóa, trả về -1. |
| `kernel/sysfile.c` | `sys_dup()` | Cấp FD mới trỏ cùng `f` | `info_meta_lock` | `info_epoch++` | Gọi `filedup(f)` trước, nếu `fdalloc` thất bại thì gọi `fileclose(f)` để hoàn lại ref. |
| `kernel/sysfile.c` | `sys_close()` | Gỡ `p->ofile[fd] = 0` | `info_meta_lock` | `info_epoch++` | Đặt `ofile[fd] = 0` **trước**, sau đó mới gọi `fileclose(f)` ngoài khóa metadata. |
| `kernel/sysfile.c` | `sys_open()` | Khởi tạo `type, mode, ip, off` trước khi công bố vào `ofile` | `info_meta_lock` | `info_epoch++` | Nếu `filealloc` hỏng: Thoát sớm. Nếu `fdalloc` hỏng: `fileclose(f); iunlockput(ip); end_op(); return -1;`. |
| `kernel/sysfile.c` | `sys_pipe()` | Công bố `p->ofile[fd0]` và `p->ofile[fd1]` | `info_meta_lock` | `info_epoch++` | **Rollback:** Nếu cấp `fd1` lỗi hoặc `copyout` lỗi: Thu hồi `ofile[fd0]=0, ofile[fd1]=0` dưới `info_meta_lock`, sau đó `fileclose` cả hai đầu. |
| `kernel/pipe.c` | `pipealloc()` | Khởi tạo `f0` (read) và `f1` (write) | `info_meta_lock` | `info_epoch++` | Khởi tạo metadata nguyên tử. Nếu `kalloc` lỗi: `fileclose` cả 2 và giải phóng tài nguyên. |
| `kernel/proc.c` | `fork()` | Kế thừa `np->ofile[i] = f` từ cha | `info_meta_lock` | `info_epoch++` | Gọi `filedup` ngoài khóa, gán vào con và tăng epoch trong khóa metadata. |
| `kernel/proc.c` | `exit()` | Thu hồi toàn bộ FD của tiến trình | `info_meta_lock` | `info_epoch++` | Duyệt từng FD: Gỡ `p->ofile[fd] = 0` dưới `info_meta_lock`, sau đó gọi `fileclose(f)` ngoài khóa. |

---

## 4. Thiết Kế Vùng Khóa Ngắn (Short Critical Sections)

Nhằm tối ưu hóa hiệu năng và bảo đảm khả năng chịu tải cao của hệ điều hành, thời gian giữ `info_meta_lock` được thiết kế cực ngắn:
- Chỉ bao quanh các phép gán biến trong RAM (vài chu kỳ CPU).
- Mọi thao tác I/O đĩa, ghi log transaction (`begin_op` / `end_op`), thao tác bộ đệm pipe, hoặc truyền dữ liệu qua lại với user space (`copyout`) **hoàn toàn nằm ngoài** phạm vi của spinlock.

```c
// Ví dụ mẫu chuẩn trong sys_close:
acquire(&info_meta_lock);
myproc()->ofile[fd] = 0; // Thao tác bộ nhớ siêu nhanh
info_epoch++;
release(&info_meta_lock);

// Thao tác cleanup có thể gọi I/O hoặc sleep nằm ngoài spinlock:
fileclose(f);
```

---

## 5. Giao Thức Chụp Snapshot Nhất Quán Cấu Trúc (Epoch Validation)

Để trả về cho user chương trình một bức tranh toàn cảnh chính xác về các tập tin đang mở và các tiến trình đang liên kết mà không làm đóng băng toàn bộ hệ điều hành, Người C sẽ sử dụng quy trình thu thập đa vòng có kiểm chứng Epoch do Người B thiết kế:

```mermaid
flowchart TD
    START["Bắt đầu sysinfo()"] --> ACQ_SLEEP["Lấy sysinfo_sleeplock (tuần tự hóa user calls)"]
    ACQ_SLEEP --> INIT_TRY["Số lần thử: try = 0, MAX_TRIES = 10"]
    INIT_TRY --> READ_E1["Đọc epoch_start = info_epoch"]
    READ_E1 --> COLL_PROC["Thu thập snapshot Proc: collect_proc_info(...)"]
    COLL_PROC --> ACQ_META["acquire(&info_meta_lock)"]
    ACQ_META --> CHECK_E1{"info_epoch == epoch_start?"}
    
    CHECK_E1 -- "Có (Không bị race)" --> COLL_FILE["collect_file_info_locked(...)<br/>Chụp bảng ftable và liên kết ofile"]
    COLL_FILE --> REL_META["release(&info_meta_lock)"]
    REL_META --> MERGE["Khớp nối dữ liệu:<br/>Tính user_pids[], loại trùng PID, đếm nusers"]
    MERGE --> COPYOUT["copyout() dữ liệu sang User buffer"]
    COPYOUT --> REL_SLEEP["release(&sysinfo_sleeplock)"]
    REL_SLEEP --> SUCCESS["Trả về 0 (Thành công)"]

    CHECK_E1 -- "Không (Có tiến trình khác ghi)" --> REL_META_ERR["release(&info_meta_lock)"]
    REL_META_ERR --> INC_TRY["try++"]
    INC_TRY --> CHECK_MAX{"try < MAX_TRIES?"}
    CHECK_MAX -- "Còn lượt" --> READ_E1
    CHECK_MAX -- "Hết lượt" --> REL_SLEEP_ERR["release(&sysinfo_sleeplock)"]
    REL_SLEEP_ERR --> FAIL["Trả về -1 (Snapshot race timeout)"]
```

### Ý nghĩa của giao thức:
- **Tính nhất quán cấu trúc:** Nếu `info_epoch` không đổi trong suốt lượt quét, chắc chắn không có bất kỳ file nào bị mở, đóng, fork, hoặc pipe nào bị tái sử dụng xen giữa.
- **Không xảy ra Live-lock:** Bằng cách giới hạn `MAX_TRIES` (ví dụ 10 lần), hệ thống cam kết không bao giờ bị treo vô tận ngay cả trong kịch bản stress-test cực đoan.
- **An toàn địa chỉ:** Sau khi nhả spinlock, dữ liệu đã được sao chép toàn bộ vào bộ đệm tĩnh của kernel. Quá trình ghép `user_pids` và `copyout` hoàn toàn chỉ đọc từ vùng đệm này, tuyệt đối không dereference con trỏ kernel đang sống.

---

## 6. Cơ Chế Ngăn Chặn Tái Sử Dụng Slot (Slot Recycling Hazard)

Một nguy cơ nghiêm trọng trong hệ thống đa nhiệm là hiện tượng **ABA Problem**:
- Tiến trình A đóng file tại slot `k`.
- Một tiến trình B khác mở file mới và nhận đúng slot `k`.
- Nếu observer ghi nhận slot `k`, observer có thể tưởng lầm đó vẫn là file cũ.

Để khắc phục triệt để:
1. Trường `uint generation` được thêm vào `struct file`.
2. Mỗi lần `filealloc()` cấp phát một slot, `f->generation++`.
3. `collect_file_info()` khởi tạo sạch toàn bộ metadata (`type = FD_NONE`, `readable = 0`, `writable = 0`, `ref = 0`, `nusers = 0`, `user_pids = {0}`) cho mọi entry chưa dùng.
4. Trường `file_id` được gán chính xác bằng chỉ số slot `(int)(f - ftable.file)`. Nhờ đó, việc ánh xạ giữa `ofile[fd]` của tiến trình và phần tử trong mảng `files[]` luôn đạt độ chính xác 100%.
