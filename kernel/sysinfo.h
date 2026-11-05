// Lab 1 — ABI dùng chung giữa kernel và user cho syscall sysinfo().
//
// Hợp đồng (chi tiết trong docs/lab1-contract.md):
//   int sysinfo(struct sysinfo *out);
//   - 0  : kernel đã chép TOÀN BỘ sizeof(struct sysinfo) byte vào *out.
//   - -1 : con trỏ không ghi được / thu thập thất bại; user phải bỏ cả buffer
//          (copyout có thể đã ghi một phần trước khi gặp trang lỗi).
//
// File này được include bởi cả kernel và user, nên chỉ dùng kiểu trong
// kernel/types.h, không dùng con trỏ kernel, spinlock hay struct proc/file.
// Include kernel/types.h TRƯỚC file này.

#define SYSINFO_VERSION 1

// Dung lượng mảng = đúng kích thước bảng gốc của xv6 (kernel/param.h),
// nên không bao giờ phải cắt bớt danh sách. kernel/sysinfo.c kiểm tra
// bằng _Static_assert rằng các số này khớp NFILE/NPROC/NOFILE.
#define SI_NFILE   100   // = NFILE  : số open-file object tối đa toàn hệ thống
#define SI_NPROC    64   // = NPROC  : số slot tiến trình
#define SI_NOFILE   16   // = NOFILE : số FD tối đa của một tiến trình
#define SI_NAMELEN  16   // = sizeof(proc.name)

// Loại open-file object (mã ABI riêng, KHÔNG phải enum nội bộ của file.h
// và KHÔNG phải loại inode T_FILE/T_DIR/T_DEVICE).
#define SI_FD_NONE    0  // slot đã cấp nhưng chưa khởi tạo xong (open đang chạy)
#define SI_FD_PIPE    1
#define SI_FD_INODE   2  // file thường hoặc thư mục trên đĩa
#define SI_FD_DEVICE  3  // thiết bị, ví dụ console (major = 1)

// Trạng thái tiến trình (mã ABI riêng, ánh xạ từ enum procstate).
#define SI_UNUSED    0   // không bao giờ xuất hiện trong kết quả
#define SI_USED      1
#define SI_SLEEPING  2
#define SI_RUNNABLE  3
#define SI_RUNNING   4
#define SI_ZOMBIE    5

// Một liên kết FD -> open-file object của một tiến trình.
struct sysinfo_fd {
  int fd;        // số FD trong p->ofile[] (cục bộ theo tiến trình)
  int file_id;   // khớp sysinfo_file.file_id trong CÙNG snapshot
};

// Một open-file object đang dùng (ftable.file[k] có ref > 0).
struct sysinfo_file {
  int file_id;   // = chỉ số slot k trong ftable; chỉ có nghĩa trong snapshot này
  int type;      // SI_FD_*
  int readable;  // 0/1 — quyền hiệu lực lưu trong struct file
  int writable;  // 0/1
  int ref;       // f->ref thực tế (không phải inode.ref, không phải số PID)
  int major;     // chỉ với SI_FD_DEVICE, còn lại 0            (trường mở rộng)
  uint inum;     // inode number với SI_FD_INODE/DEVICE, còn lại 0 (trường mở rộng)
  int nusers;    // số tiến trình PHÂN BIỆT có ít nhất một FD trỏ tới object
  int user_pids[SI_NPROC]; // nusers PID đầu tiên có nghĩa, không trùng, phần còn lại = 0
};

// Một tiến trình có state != UNUSED.
struct sysinfo_proc {
  int pid;
  int state;     // SI_*
  int ppid;      // PID cha; 0 nếu không có cha (init)
  int nfd;       // số phần tử có nghĩa trong fds[]
  uint64 sched_count;      // số lần scheduler() chọn tiến trình này để chạy
  char name[SI_NAMELEN];   // tên tiến trình, luôn kết thúc bằng '\0' (trường mở rộng)
  struct sysinfo_fd fds[SI_NOFILE]; // theo thứ tự FD tăng dần, giữ cả alias
};

struct sysinfo {
  int version;   // = SYSINFO_VERSION
  int size;      // = sizeof(struct sysinfo) phía kernel, để user kiểm tra ABI
  int nfile;     // số open-file object đang dùng = số phần tử có nghĩa trong files[]
  int nproc;     // số tiến trình state != UNUSED = số phần tử có nghĩa trong procs[]
  int retries;   // số lần kernel phải chụp lại vì bảng tiến trình đổi giữa chừng
  int reserved;  // luôn 0
  struct sysinfo_file files[SI_NFILE];
  struct sysinfo_proc procs[SI_NPROC];
};
