# Lab 1 — Quản Lý File, File Descriptor và Quan Hệ Chia Sẻ

**Tác giả:** Nguyễn Công Dũng — MSSV: 24120043 (Người B)  
**Nhánh làm việc:** `feat/lab1/dung`  
**Căn cứ tài liệu:** `Lab1_File_Process.pdf` (§4.1 R1–R3, §4.2 I2–I4, I8), `Downloads/Lab1_Huong_Dan_Va_Phan_Cong.md` (§3, §4.2, §4.3, §8.2, §9.2).

---

## 1. Mô hình Ba Tầng Quản Lý Tập Tin Trong xv6

Hệ điều hành xv6 phân tách việc quản lý tệp tin thành 3 tầng trừu tượng độc lập:

| Tầng | Cấu trúc dữ liệu | Vị trí / Phạm vi | Vai trò và ngữ nghĩa |
| :--- | :--- | :--- | :--- |
| **1. File Descriptor (FD)** | `p->ofile[NOFILE]` | Mảng con trỏ riêng trong `struct proc` (Cục bộ mỗi tiến trình) | Chỉ số số nguyên nhỏ (0..15) ánh xạ từ user space vào kernel. FD 0, 1, 2 theo quy ước là stdin, stdout, stderr. |
| **2. Open-file Object** | `ftable.file[NFILE]` | Mảng toàn cục trong `kernel/file.c` (Dùng chung toàn OS) | Đại diện cho một phiên làm việc / lần mở file đang hoạt động. Lưu trữ: `type`, `ref`, `readable`, `writable`, `off` (con trỏ đọc/ghi hiện tại), con trỏ tới inode hoặc pipe. |
| **3. File Thực thể** | `struct inode` / `struct pipe` / Device | Disk Inode / RAM Buffer / Major Device | Đại diện cho thực thể dữ liệu thực sự trên đĩa (`dev`, `inum`), trong bộ nhớ (vòng đệm pipe), hoặc thiết bị ngoại vi (console). |

```mermaid
flowchart TD
    subgraph P1["Tiến trình Cha (PID 10)"]
        FD0_P1["FD 0 (stdin)"]
        FD1_P1["FD 1 (stdout)"]
        FD3_P1["FD 3 (open file1.txt)"]
        FD4_P1["FD 4 (dup FD 3)"]
    end

    subgraph P2["Tiến trình Con (PID 11 sau fork)"]
        FD0_P2["FD 0 (stdin)"]
        FD1_P2["FD 1 (stdout)"]
        FD3_P2["FD 3 (kế thừa)"]
    end

    subgraph P3["Tiến trình Độc lập (PID 12)"]
        FD3_P3["FD 3 (open riêng file1.txt)"]
    end

    subgraph FTABLE["Bảng ftable.file toàn OS"]
        F_CONSOLE["File Object 0: DEVICE (ref=4)"]
        F1["File Object 1: INODE (ref=3)<br/>readable=1, writable=0, off=2"]
        F2["File Object 2: INODE (ref=1)<br/>readable=0, writable=1, off=0"]
    end

    subgraph ENTITY["Thực thể bên dưới"]
        DEV["Console Device (major=1)"]
        INODE1["Inode (dev=1, inum=14)<br/>file1.txt trên đĩa"]
    end

    FD0_P1 --> F_CONSOLE
    FD1_P1 --> F_CONSOLE
    FD0_P2 --> F_CONSOLE
    FD1_P2 --> F_CONSOLE
    F_CONSOLE --> DEV

    FD3_P1 --> F1
    FD4_P1 --> F1
    FD3_P2 --> F1
    F1 --> INODE1

    FD3_P3 --> F2
    F2 --> INODE1
```

---

## 2. Lần Theo Luồng Mã Nguồn Các Lệnh Thao Tác File

### 2.1. `open(path, mode)`
- **Điểm vào:** User gọi `open(path, mode)` qua stub `usys.S` (`a7 = SYS_open`), trap chuyển vào `usertrap()` và dispatch tới `sys_open()` trong [sysfile.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/sysfile.c).
- **Tham số:** `argstr(0, path, MAXPATH)` lấy đường dẫn; `argint(1, &omode)` lấy cờ mở file (`O_RDONLY`, `O_WRONLY`, `O_RDWR`, `O_CREATE`, `O_TRUNC`).
- **Các bước thực thi:**
  1. `begin_op()`: Bắt đầu giao dịch nhật ký file system (logging).
  2. Tra cứu Inode: Nếu `omode & O_CREATE` thì gọi `create()`, ngược lại gọi `namei(path)` và khóa inode bằng `ilock(ip)`.
  3. Cấp phát Open-file Object: `filealloc()` trong [file.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/file.c) quét `ftable.file[]`, lấy slot `ref == 0`, gán `ref = 1`, `generation++`.
  4. Khởi tạo Metadata an toàn: Thiết lập `type = FD_INODE`, `ip = ip`, `off = 0`, `readable`, `writable`. Việc khởi tạo này được hoàn tất dưới `info_meta_lock` trước khi công bố vào tiến trình.
  5. Cấp phát File Descriptor: `fdalloc(f)` quét `p->ofile[]`, chọn slot nhỏ nhất chưa dùng, gán `p->ofile[fd] = f` và tăng `info_epoch++` dưới `info_meta_lock`.
  6. Xử lý `O_TRUNC`: Nếu cờ cắt ngắn tệp được bật, gọi `itrunc(ip)` để thu hồi các block dữ liệu.
  7. Giải phóng khóa: `iunlock(ip); end_op();` và trả về `fd`.
- **Nhánh lỗi và Rollback:**
  - Nếu `namei`/`create` thất bại: `end_op(); return -1;`.
  - Mở thư mục với quyền ghi: `iunlockput(ip); end_op(); return -1;`.
  - Thiết bị không hợp lệ (`major >= NDEV`): `iunlockput(ip); end_op(); return -1;`.
  - Hết file table (`filealloc` trả 0): `iunlockput(ip); end_op(); return -1;`.
  - Hết bảng descriptor (`fdalloc` trả -1): Gọi `fileclose(f); iunlockput(ip); end_op(); return -1;`. Không rò rỉ file object.

### 2.2. `dup(fd)`
- **Điểm vào:** `sys_dup()` trong [sysfile.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/sysfile.c).
- **Thực thi:**
  1. `argfd(0, 0, &f)` kiểm tra `fd` hợp lệ trong `p->ofile[fd]`.
  2. `filedup(f)` tăng `f->ref++` và tăng `info_epoch++` dưới `info_meta_lock` và `ftable.lock`.
  3. `fdalloc(f)` cấp slot descriptor mới trong cùng tiến trình và gán `p->ofile[new_fd] = f`.
  4. Trả về `new_fd`.
- **Nhánh lỗi và Rollback:**
  - Nếu `argfd` thất bại: Trả về -1.
  - Nếu `fdalloc` thất bại (tiến trình đã mở đủ 16 FD): Gọi `fileclose(f)` để hoàn lại `ref` đã tăng, trả về -1. Không rò rỉ tham chiếu.

### 2.3. `fork()`
- **Điểm vào:** `sys_fork()` gọi `fork()` trong [proc.c](file:///home/archlinux/Projects/OS/lab1_system-call/xv6-lab0/kernel/proc.c).
- **Xử lý bảng FD:**
  - Vòng lặp sao chép mảng descriptor:
    ```c
    for(i = 0; i < NOFILE; i++){
      if(p->ofile[i]){
        struct file *f = filedup(p->ofile[i]);
        acquire(&info_meta_lock);
        np->ofile[i] = f;
        info_epoch++;
        release(&info_meta_lock);
      }
    }
    ```
  - Mỗi FD mở của cha được kế thừa nguyên vẹn chỉ số sang con.
  - Con trỏ trong `np->ofile[i]` trỏ tới **cùng `struct file`** với `p->ofile[i]`.
  - `filedup` tăng `f->ref` cho từng liên kết; không tạo thêm file object mới.
- **Rollback khi fork thất bại:**
  - Nếu `uvmcopy` hoặc cấp phát con thất bại: Duyệt dọn các FD đã dup cho con bằng `fileclose`, giải phóng pagetable và trapframe.

---

## 3. Bảng So Sánh Chi Tiết `open`, `dup`, `fork`

| Tiêu chí | `open(path, mode)` | `dup(fd)` | `fork()` |
| :--- | :--- | :--- | :--- |
| **Tạo mới hay Dùng chung File Object?** | **Tạo mới** một `struct file` độc lập trong `ftable.file[]` | **Dùng chung** `struct file` hiện tại của tiến trình | **Dùng chung** `struct file` hiện tại của tiến trình cha |
| **Số File Descriptor (FD)** | Cấp 1 FD mới (slot trống nhỏ nhất trong proc hiện tại) | Cấp 1 FD mới (slot trống nhỏ nhất trong proc hiện tại) | Sao chép mảng FD: số FD ở con giống hệt số FD tương ứng ở cha |
| **Inode bên dưới** | Inode thực thể được trỏ tới; nếu cùng path thì chung Inode | Cùng Inode (thông qua cùng file object) | Cùng Inode (thông qua cùng file object) |
| **Con trỏ Offset (`f->off`)** | **Độc lập** (mỗi file object có trường `off` riêng bắt đầu từ 0) | **Dùng chung** (thay đổi ở FD này ảnh hưởng trực tiếp tới FD kia) | **Dùng chung** (tiến trình cha đọc/ghi sẽ dịch chuyển offset của con và ngược lại) |
| **Quyền truy cập (`readable`, `writable`)** | Thiết lập mới theo đối số `omode` | Kế thừa nguyên vẹn từ file object nguồn | Kế thừa nguyên vẹn từ file object nguồn |
| **Biến động Reference Count (`f->ref`)** | `f->ref` của file object mới khởi tạo bằng 1 | `f->ref` của file object đang có tăng thêm 1 | `f->ref` tăng thêm 1 cho mỗi FD kế thừa |
| **Số tiến trình tham chiếu (`nusers`)** | Khởi tạo bằng 1 (tiến trình gọi) | Không đổi (vẫn chỉ 1 tiến trình sở hữu cả 2 alias FD) | Tăng thêm 1 (cả tiến trình cha và con cùng tham chiếu) |

---

## 4. Phân Biệt Các Đại Lượng Đếm Tham Chiếu

Tránh tuyệt đối sự nhầm lẫn giữa 4 đại lượng:

1. **`file.ref` (Reference count của Open-file Object):**
   - Đếm tổng số lượng file descriptor (trên toàn bộ hệ thống) đang trỏ vào `struct file` này.
   - Được bảo vệ bởi `ftable.lock` và `info_meta_lock`.
   - Khi `file.ref == 0`, đối tượng file được thu hồi.
2. **`file.nusers` (Số tiến trình phân biệt):**
   - Đếm số lượng PID riêng biệt có ít nhất một descriptor trỏ tới file này.
   - Luôn thỏa mãn: $1 \le \text{nusers} \le \text{ref}$.
   - Ví dụ: 1 tiến trình mở 1 file rồi `dup` 3 lần $\rightarrow \text{ref} = 4$, nhưng $\text{nusers} = 1$.
3. **Tổng số FD trong hệ thống:**
   - Là tổng số lượng slot khác NULL trong mảng `ofile[]` của tất cả các tiến trình còn sống.
   - Luôn $\ge$ tổng số file object đang mở vì một file object có thể được nhiều FD trỏ tới (qua `dup` hoặc `fork`).
4. **`inode.ref` (In-memory Inode Reference Count):**
   - Đếm số lượng thực thể trong kernel RAM đang giữ con trỏ tới `struct inode` này (bao gồm các file object loại `FD_INODE`, thư mục hiện hành `cwd` của các tiến trình, và inode cache).
   - Khác hoàn toàn với `file.ref` và khác với `inode.nlink` (số hard link trên đĩa).

---

## 5. Trả Lời Chi Tiết 5 Câu Hỏi Bổ Sung Về FD

### 5.1. FD có độc quyền toàn hệ điều hành không?
**Trả lời: KHÔNG.**
- File descriptor chỉ là chỉ số cục bộ trong mảng `p->ofile[]` của từng tiến trình (không gian tên riêng biệt).
- Hai tiến trình khác nhau hoàn toàn có thể cùng sở hữu FD số 3. FD 3 của tiến trình A và FD 3 của tiến trình B có thể trỏ tới hai file hoàn toàn khác nhau, hoặc trỏ tới cùng một file object (nếu thừa kế qua fork).
- Để định danh duy nhất một luồng mở file trên toàn hệ thống, bắt buộc phải sử dụng bộ đôi `(PID, FD)`.

### 5.2. Fork có dùng chung FD của cha không?
**Trả lời: Con có bảng descriptor riêng, nhưng các entry kế thừa cùng trỏ về một file object.**
- Con được cấp bảng `np->ofile[]` độc lập. Giá trị số nguyên của FD sau fork là như nhau (ví dụ cha có FD 3 thì con cũng có FD 3).
- Tuy nhiên, `np->ofile[3]` và `p->ofile[3]` cùng chứa con trỏ tới cùng địa chỉ `struct file` trong `ftable`.
- Hệ quả: Con và cha **chia sẻ chung con trỏ offset** (`f->off`). Nếu con `close(3)`, chỉ có `np->ofile[3]` bị xóa và `f->ref` giảm đi 1; cha vẫn giữ `p->ofile[3]` hợp lệ và tiếp tục đọc/ghi bình thường.

### 5.3. Hai tiến trình cùng mở một file là một file hay hai file?
**Trả lời: Phải phân biệt rõ tầng xem xét:**
- **Ở tầng Open-file Object (`ftable.file`):** Là **HAI file object riêng biệt**. Mỗi lần gọi `open()` thành công sẽ cấp phát một `struct file` mới, có cờ quyền và con trỏ `off` độc lập (bắt đầu từ 0).
- **Ở tầng Thực thể tệp (`inode`):** Cả hai file object cùng trỏ vào **MỘT inode duy nhất** (xác định bởi cặp `(dev, inum)`). Cả hai cùng đọc/ghi lên cùng các khối dữ liệu thực trên đĩa.

### 5.4. Một tiến trình mở cùng file hai lần bằng hai mode khác nhau?
**Trả lời:**
- Giả sử mở `r = open("file", O_RDONLY)` và `w = open("file", O_WRONLY)`.
- Hệ thống cấp **hai file object riêng biệt** (F1 và F2) trong `ftable`, nhưng cùng trỏ về một Inode.
- F1 có `readable=1, writable=0, off=0`; F2 có `readable=0, writable=1, off=0`.
- Gọi `write(r, ...)` sẽ bị từ chối với mã lỗi -1 (do kiểm tra `f->readable == 0`).
- Gọi `write(w, "AB", 2)` sẽ ghi 2 byte vào inode và tăng `F2->off = 2`. Lúc này `F1->off` vẫn giữ nguyên bằng 0. Nếu sau đó gọi `read(r, buf, 2)`, tiến trình sẽ đọc được chính xác dữ liệu `"AB"` vừa được ghi.
- Lưu ý: Cờ `O_WRONLY` thuần túy không tự xóa nội dung file; chỉ khi kèm `O_TRUNC` thì dữ liệu cũ mới bị xóa.

### 5.5. Nhiều tiến trình dùng chung file được kiểm soát thế nào?
**Trả lời:** Được kiểm soát đa tầng bằng các cơ chế chuyên biệt trong kernel:
1. **Phạm vi quyền truy cập:** `fileread()` kiểm tra `f->readable`, `filewrite()` kiểm tra `f->writable`.
2. **Tuổi thọ file object:** `ftable.lock` và `info_meta_lock` bảo vệ `f->ref`. Đối tượng chỉ được giải phóng khi không còn tiến trình nào tham chiếu.
3. **Đồng bộ nội dung và con trỏ offset:** Trong `fileread()` và `filewrite()`, thao tác đọc/ghi và cập nhật `f->off` đối với file thông thường được bảo vệ bởi khóa inode: `ilock(f->ip)` ... `iunlock(f->ip)`.
4. **Đối với đường ống Pipe:** Được bảo vệ bởi `pipe->lock` cùng cơ chế `sleep()` / `wakeup()` khi bộ đệm đầy hoặc rỗng.
5. **Thứ tự nghiệp vụ giữa các tiến trình:** Kernel bảo đảm tính nhất quán cấu trúc dữ liệu, nhưng không ép buộc tiến trình nào phải chạy trước. Việc đồng bộ tuần tự đọc/ghi giữa cha và con phải do ứng dụng tự phối hợp (ví dụ: dùng pipe handshake).

---

## 6. Kịch Bản Demo Thực Nghiệm: File `demo.txt` Chứa `"abcdef"`

Xét một file trên đĩa chứa nội dung `"abcdef"` (6 bytes):

### Trường hợp 1: Hai lần `open()` độc lập
```c
int fd1 = open("demo.txt", O_RDONLY);
int fd2 = open("demo.txt", O_RDONLY);
char buf[3] = {0};

read(fd1, buf, 2); // buf = "ab", F1->off = 2
read(fd2, buf, 2); // buf = "ab", F2->off = 2 (do F2 có con trỏ offset riêng)
```
- **Kết quả `sysinfo`:** Tạo ra 2 file object khác nhau (`file_id_1 != file_id_2`). Cả hai đều có `ref = 1`, `nusers = 1`.

### Trường hợp 2: Thao tác `dup()`
```c
int fd1 = open("demo.txt", O_RDONLY);
int fd2 = dup(fd1);
char buf[3] = {0};

read(fd1, buf, 2); // buf = "ab", F1->off = 2
read(fd2, buf, 2); // buf = "cd", F1->off = 4 (do fd1 và fd2 dùng chung F1)
```
- **Kết quả `sysinfo`:** Chỉ có 1 file object trong `ftable`. `ref = 2`, `nusers = 1`. Tiến trình có 2 FD (`fd1` và `fd2`) cùng trỏ về một `file_id`.

### Trường hợp 3: Thao tác `fork()`
```c
int fd = open("demo.txt", O_RDONLY);
char buf[3] = {0};
read(fd, buf, 2); // Tiến trình cha đọc: buf = "ab", F->off = 2

int p[2];
pipe(p); // Dùng pipe để đồng bộ thứ tự

if(fork() == 0){
  close(p[1]);
  read(p[0], buf, 1); // Chờ tín hiệu từ cha
  read(fd, buf, 2);   // Con đọc tiếp: buf = "cd", F->off = 4
  close(fd);          // Con đóng FD kế thừa
  exit(0);
}
close(p[0]);
write(p[1], "GO", 1); // Bật đèn xanh cho con chạy
wait(0);
read(fd, buf, 2);     // Cha đọc tiếp sau khi con exit: buf = "ef", F->off = 6
```
- **Kết quả `sysinfo`:**
  - Lúc cha mở file: 1 file object, `ref = 1`, `user_pids = [PID_Cha]`.
  - Ngay sau `fork()`: Vẫn 1 file object, `ref = 2`, `nusers = 2`, `user_pids = [PID_Cha, PID_Con]`.
  - Sau khi con `close(fd)` và `exit()`: Vẫn còn 1 file object, `ref = 1`, `nusers = 1`, `user_pids = [PID_Cha]`. File không bị hủy và cha vẫn đọc tiếp được offset 4..6 (`"ef"`).

---

## 7. Đề Xuất Patch Cho Người A (`kernel/proc.c`)

Để hoàn tất tích hợp giữa Người A (Quản lý tiến trình) và Người B (Quản lý File/FD), Người B bàn giao đoạn hook chuẩn sau để Người A chèn vào `fork()` và `exit()` trong `kernel/proc.c`:

```diff
--- a/kernel/proc.c
+++ b/kernel/proc.c
@@ -298,7 +298,11 @@ fork(void)
 
   for(i = 0; i < NOFILE; i++){
     if(p->ofile[i]){
-      np->ofile[i] = filedup(p->ofile[i]);
+      struct file *f = filedup(p->ofile[i]);
+      acquire(&info_meta_lock);
+      np->ofile[i] = f;
+      info_epoch++;
+      release(&info_meta_lock);
     }
   }
   np->cwd = idup(p->cwd);
@@ -370,8 +374,13 @@ exit(int status)
   // Close all open files.
   for(int fd = 0; fd < NOFILE; fd++){
     if(p->ofile[fd]){
       struct file *f = p->ofile[fd];
+      acquire(&info_meta_lock);
+      p->ofile[fd] = 0;
+      info_epoch++;
+      release(&info_meta_lock);
       fileclose(f);
     }
   }
```

> [!IMPORTANT]
> - `filedup()` và `fileclose()` được gọi ngoài `info_meta_lock`.
> - Việc gỡ `p->ofile[fd] = 0` được thực hiện **trước** khi gọi `fileclose(f)` để ngăn chặn trường hợp observer nhìn thấy một descriptor trỏ vào đối tượng vừa bị giải phóng/tái sử dụng.
