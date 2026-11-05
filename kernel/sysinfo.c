//
// Lab 1 — sysinfo: buffer, khóa metadata/epoch, điều phối snapshot và ghép
// quan hệ file <-> tiến trình. (Lab1-C; thuật toán khóa do Lab1-B review.)
//
// Giao thức khóa (docs/lab1-contract.md §5):
//   Thứ tự bắt buộc:  wait_lock -> p->lock -> info_meta_lock -> ftable.lock
//
//   info_meta_lock bảo vệ:
//     (1) MỌI lần ghi p->ofile[] (open/dup/pipe/close/fork/exit);
//     (2) việc khởi tạo type/readable/writable/ip/major của một struct file
//         sau filealloc() (sys_open, pipealloc);
//     (3) mọi filedup()/giảm ref của file ĐÃ được gắn vào một FD;
//     (4) info_epoch.
//   info_epoch tăng mỗi khi một slot proc đổi chủ (allocproc/freeproc) hoặc
//   đổi cha (fork, reparent). Snapshot dùng epoch để biết danh sách tiến trình
//   chụp ở pha 1 còn đúng khi đọc ofile ở pha 2 hay không.
//
//   Không vùng nào giữ info_meta_lock được ngủ, gọi begin_op/ilock/iput/
//   pipeclose/kalloc/copyout. Các bước dọn dẹp đó luôn làm sau khi nhả khóa.
//

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "proc.h"
#include "sysinfo.h"
#include "defs.h"

// ABI phải phủ đủ bảng gốc; nếu ai đổi param.h mà quên sysinfo.h thì build lỗi.
_Static_assert(SI_NFILE == NFILE, "SI_NFILE phai bang NFILE");
_Static_assert(SI_NPROC == NPROC, "SI_NPROC phai bang NPROC");
_Static_assert(SI_NOFILE == NOFILE, "SI_NOFILE phai bang NOFILE");
_Static_assert(SI_NAMELEN == sizeof(((struct proc *)0)->name), "SI_NAMELEN");

// Số lần chụp lại tối đa khi bảng tiến trình đổi giữa pha 1 và pha 2.
#define SYSINFO_MAX_RETRY 64

static struct spinlock info_meta_lock;
static uint64 info_epoch;

// Buffer kernel dùng chung (~39 KB, lớn hơn một trang và lớn hơn kernel
// stack 4 KB), nằm trong .bss của kernel. info_buf_lock là sleeplock vì
// copyout có thể chạm nhiều trang; các lời gọi sysinfo được tuần tự hóa.
static struct sleeplock info_buf_lock;
static struct sysinfo info_buf;
static int info_slot[SI_NPROC];      // procs[i] chụp từ proc[info_slot[i]]
static int info_idx_of_id[SI_NFILE]; // file_id -> chỉ số trong files[]
static int info_links[SI_NFILE];     // số liên kết FD tới files[j]

// Gọi một lần từ main() trên hart 0, TRƯỚC userinit() (allocproc dùng epoch).
void
sysinfoinit(void)
{
  initlock(&info_meta_lock, "info_meta");
  initsleeplock(&info_buf_lock, "info_buf");
  info_epoch = 0;
}

void
sysinfo_meta_acquire(void)
{
  acquire(&info_meta_lock);
}

void
sysinfo_meta_release(void)
{
  release(&info_meta_lock);
}

int
sysinfo_meta_holding(void)
{
  return holding(&info_meta_lock);
}

// Báo một thay đổi vòng đời/cha của tiến trình. Caller có thể đang giữ
// wait_lock và/hoặc p->lock (đúng thứ tự), nhưng KHÔNG được giữ info_meta_lock.
void
sysinfo_epoch_bump(void)
{
  acquire(&info_meta_lock);
  info_epoch++;
  release(&info_meta_lock);
}

// Lấy buffer dùng chung; có thể ngủ chờ lời gọi sysinfo khác.
struct sysinfo*
sysinfo_buf_get(void)
{
  acquiresleep(&info_buf_lock);
  return &info_buf;
}

void
sysinfo_buf_put(void)
{
  releasesleep(&info_buf_lock);
}

// Bước ghép (Lab1-C): từ dữ liệu ĐÃ chép, không giữ khóa nào.
//  - mỗi FD phải trỏ tới một file_id có trong files[];
//  - user_pids của mỗi file = các PID phân biệt có ít nhất một FD tới file;
//  - ref của mỗi file >= số liên kết FD (ref có thể lớn hơn tạm thời khi
//    open/pipe vừa filealloc nhưng chưa gắn FD).
// Trả -1 nếu phát hiện bất nhất (lỗi lập trình), không trả dữ liệu sai.
static int
link_file_users(struct sysinfo *out)
{
  int i, j, k, id;

  for(id = 0; id < SI_NFILE; id++)
    info_idx_of_id[id] = -1;

  for(j = 0; j < out->nfile; j++){
    id = out->files[j].file_id;
    if(id < 0 || id >= SI_NFILE || info_idx_of_id[id] != -1){
      printf("sysinfo: file_id %d khong hop le\n", id);
      return -1;
    }
    info_idx_of_id[id] = j;
    info_links[j] = 0;
  }

  for(i = 0; i < out->nproc; i++){
    struct sysinfo_proc *sp = &out->procs[i];
    for(k = 0; k < sp->nfd; k++){
      id = sp->fds[k].file_id;
      if(id < 0 || id >= SI_NFILE || (j = info_idx_of_id[id]) < 0){
        printf("sysinfo: pid %d fd %d tro toi file_id %d khong co\n",
               sp->pid, sp->fds[k].fd, id);
        return -1;
      }
      info_links[j]++;
      struct sysinfo_file *sf = &out->files[j];
      // FD của cùng một proc được duyệt liền nhau, nên chỉ cần so với PID
      // vừa thêm gần nhất để loại trùng khi proc có nhiều alias.
      if(sf->nusers == 0 || sf->user_pids[sf->nusers - 1] != sp->pid)
        sf->user_pids[sf->nusers++] = sp->pid;
    }
  }

  for(j = 0; j < out->nfile; j++){
    if(info_links[j] > out->files[j].ref){
      printf("sysinfo: file_id %d ref %d < %d lien ket FD\n",
             out->files[j].file_id, out->files[j].ref, info_links[j]);
      return -1;
    }
  }
  return 0;
}

// Chụp toàn bộ thông tin vào out. Caller phải giữ buffer (sysinfo_buf_get)
// vì các mảng phụ info_slot/info_idx_of_id/info_links là dùng chung.
// Trả 0 nếu thành công, -1 nếu hết lượt thử hoặc phát hiện bất nhất.
int
collect_sysinfo(struct sysinfo *out)
{
  uint64 e0;
  int attempt, r;

  if(!holdingsleep(&info_buf_lock))
    panic("collect_sysinfo: buffer");

  for(attempt = 0; attempt < SYSINFO_MAX_RETRY; attempt++){
    // Xóa sạch mỗi lượt: phần không dùng và padding đều là 0 khi copyout.
    memset(out, 0, sizeof(*out));
    out->version = SYSINFO_VERSION;
    out->size = sizeof(*out);
    out->retries = attempt;

    sysinfo_meta_acquire();
    e0 = info_epoch;
    sysinfo_meta_release();

    // Pha 1 (Lab1-A): pid/state/ppid/sched_count/name, dưới wait_lock và
    // từng p->lock. Không giữ info_meta_lock để giữ đúng thứ tự khóa.
    collect_proc_info(out, info_slot);

    // Pha 2: nếu không slot nào đổi chủ/đổi cha từ đầu pha 1, chụp ftable
    // và mọi liên kết ofile trong CÙNG một vùng info_meta_lock, nên quan hệ
    // FD <-> file là nhất quán tuyệt đối.
    sysinfo_meta_acquire();
    if(info_epoch != e0){
      sysinfo_meta_release();
      continue;
    }
    collect_file_info(out);                 // Lab1-B, tự lấy ftable.lock
    r = collect_proc_fds(out, info_slot);   // Lab1-A, đọc ofile -> file_id
    sysinfo_meta_release();

    if(r < 0)
      return -1;
    return link_file_users(out);
  }
  return -1;
}
