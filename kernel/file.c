//
// Support functions for system calls that involve file descriptors.
//

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "fs.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "file.h"
#include "stat.h"
#include "proc.h"
#include "sysinfo.h"

struct devsw devsw[NDEV];
struct {
  struct spinlock lock;
  struct file file[NFILE];
} ftable;

void
fileinit(void)
{
  initlock(&ftable.lock, "ftable");
}

// Allocate a file structure.
struct file*
filealloc(void)
{
  struct file *f;

  sysinfo_meta_acquire();
  acquire(&ftable.lock);
  for(f = ftable.file; f < ftable.file + NFILE; f++){
    if(f->ref == 0){
      f->ref = 1;
      // Lab1-B: khởi tạo metadata sạch để snapshot không đọc mode/type còn
      // sót của lần dùng trước. Caller (sys_open, pipealloc) gán giá trị
      // thật dưới info_meta_lock.
      f->type = FD_NONE;
      f->readable = 0;
      f->writable = 0;
      f->pipe = 0;
      f->ip = 0;
      f->off = 0;
      f->major = 0;
      f->generation++;
      info_epoch++;
      release(&ftable.lock);
      sysinfo_meta_release();
      return f;
    }
  }
  release(&ftable.lock);
  sysinfo_meta_release();
  return 0;
}

// Caller giữ metadata: tăng ref và công bố FD phải cùng một vùng khóa.
struct file*
filedup(struct file *f)
{
  if(!sysinfo_meta_holding())
    panic("filedup metadata");
  acquire(&ftable.lock);
  if(f->ref < 1)
    panic("filedup");
  f->ref++;
  info_epoch++;
  release(&ftable.lock);
  return f;
}

// Lab1-B: phần "giảm ref" của fileclose, không ngủ, dùng được khi đang giữ
// info_meta_lock (thứ tự info_meta_lock -> ftable.lock).
// Trả 1 nếu đây là tham chiếu cuối: *ff nhận bản sao object để caller gọi
// filerelease(ff) SAU KHI nhả mọi spinlock; slot trong ftable đã được trả.
int
filedecref(struct file *f, struct file *ff)
{
  if(!sysinfo_meta_holding())
    panic("filedecref metadata");
  acquire(&ftable.lock);
  if(f->ref < 1)
    panic("fileclose");
  info_epoch++;
  if(--f->ref > 0){
    release(&ftable.lock);
    return 0;
  }
  *ff = *f;
  f->ref = 0;
  f->type = FD_NONE;
  f->readable = 0;
  f->writable = 0;
  release(&ftable.lock);
  return 1;
}

// Lab1-B: phần dọn dẹp có thể ngủ (pipeclose, iput trong transaction).
// ff là bản sao do filedecref trả về. Không được giữ spinlock nào.
void
filerelease(struct file *ff)
{
  if(ff->type == FD_PIPE){
    pipeclose(ff->pipe, ff->writable);
  } else if(ff->type == FD_INODE || ff->type == FD_DEVICE){
    begin_op();
    iput(ff->ip);
    end_op();
  }
}

// Close file f.  (Decrement ref count, close when reaches 0.)
// Dùng cho tham chiếu chưa công bố (đường lỗi của open/pipe);
// gỡ một FD đang công bố phải dùng fdrelease().
void
fileclose(struct file *f)
{
  struct file ff;

  sysinfo_meta_acquire();
  int last = filedecref(f, &ff);
  sysinfo_meta_release();
  if(last)
    filerelease(&ff);
}

// Lab1-B: gỡ p->ofile[fd] và giảm ref của object trong CÙNG một vùng
// info_meta_lock, nên mọi snapshot hoặc thấy cả FD lẫn ref cũ, hoặc không
// thấy FD và ref đã giảm. Dọn pipe/inode sau khi nhả khóa.
// p là tiến trình hiện tại (close/pipe) hoặc tiến trình đang exit.
void
fdrelease(struct proc *p, int fd)
{
  struct file *f, ff;
  int last = 0;

  sysinfo_meta_acquire();
  f = p->ofile[fd];
  p->ofile[fd] = 0;
  info_epoch++;
  if(f)
    last = filedecref(f, &ff);
  sysinfo_meta_release();

  if(last)
    filerelease(&ff);
}

// Lab1-B: chỉ số slot của f trong ftable (dùng làm file_id), -1 nếu f
// không thuộc ftable. Không đọc nội dung *f.
int
file_index(struct file *f)
{
  if(f < ftable.file || f >= ftable.file + NFILE)
    return -1;
  return f - ftable.file;
}

// Lab1-B: chép mọi open-file object có ref > 0 vào out->files[], đặt
// out->nfile. Caller giữ info_meta_lock; hàm tự lấy ftable.lock nên ref,
// type và mode được đọc nhất quán. Không gọi ilock (có thể ngủ): inum đọc
// được an toàn vì f giữ một tham chiếu tới inode và inum không đổi khi
// inode còn được tham chiếu. Không trả con trỏ kernel ra ngoài.
int
collect_file_info(struct sysinfo *out)
{
  struct file *f;
  int n = 0;

  if(!sysinfo_meta_holding())
    panic("collect_file_info");

  acquire(&ftable.lock);
  for(f = ftable.file; f < ftable.file + NFILE; f++){
    if(f->ref <= 0)
      continue;
    struct sysinfo_file *sf = &out->files[n++];
    sf->file_id = f - ftable.file;
    switch(f->type){
    case FD_PIPE:   sf->type = SI_FD_PIPE;   break;
    case FD_INODE:  sf->type = SI_FD_INODE;  break;
    case FD_DEVICE: sf->type = SI_FD_DEVICE; break;
    default:        sf->type = SI_FD_NONE;   break;
    }
    sf->readable = f->readable ? 1 : 0;
    sf->writable = f->writable ? 1 : 0;
    sf->ref = f->ref;
    if(f->type == FD_DEVICE)
      sf->major = f->major;
    if((f->type == FD_INODE || f->type == FD_DEVICE) && f->ip)
      sf->inum = f->ip->inum;
  }
  out->nfile = n;
  release(&ftable.lock);
  return n;
}

// Get metadata about file f.
// addr is a user virtual address, pointing to a struct stat.
int
filestat(struct file *f, uint64 addr)
{
  struct proc *p = myproc();
  struct stat st;
  
  if(f->type == FD_INODE || f->type == FD_DEVICE){
    ilock(f->ip);
    stati(f->ip, &st);
    iunlock(f->ip);
    if(copyout(p->pagetable, addr, (char *)&st, sizeof(st)) < 0)
      return -1;
    return 0;
  }
  return -1;
}

// Read from file f.
// addr is a user virtual address.
int
fileread(struct file *f, uint64 addr, int n)
{
  int r = 0;

  if(f->readable == 0)
    return -1;

  if(f->type == FD_PIPE){
    r = piperead(f->pipe, addr, n);
  } else if(f->type == FD_DEVICE){
    if(f->major < 0 || f->major >= NDEV || !devsw[f->major].read)
      return -1;
    r = devsw[f->major].read(1, addr, n);
  } else if(f->type == FD_INODE){
    ilock(f->ip);
    if((r = readi(f->ip, 1, addr, f->off, n)) > 0)
      f->off += r;
    iunlock(f->ip);
  } else {
    panic("fileread");
  }

  return r;
}

// Write to file f.
// addr is a user virtual address.
int
filewrite(struct file *f, uint64 addr, int n)
{
  int r, ret = 0;

  if(f->writable == 0)
    return -1;

  if(f->type == FD_PIPE){
    ret = pipewrite(f->pipe, addr, n);
  } else if(f->type == FD_DEVICE){
    if(f->major < 0 || f->major >= NDEV || !devsw[f->major].write)
      return -1;
    ret = devsw[f->major].write(1, addr, n);
  } else if(f->type == FD_INODE){
    // write a few blocks at a time to avoid exceeding
    // the maximum log transaction size, including
    // i-node, indirect block, allocation blocks,
    // and 2 blocks of slop for non-aligned writes.
    // this really belongs lower down, since writei()
    // might be writing a device like the console.
    int max = ((MAXOPBLOCKS-1-1-2) / 2) * BSIZE;
    int i = 0;
    while(i < n){
      int n1 = n - i;
      if(n1 > max)
        n1 = max;

      begin_op();
      ilock(f->ip);
      if ((r = writei(f->ip, 1, addr + i, f->off, n1)) > 0)
        f->off += r;
      iunlock(f->ip);
      end_op();

      if(r != n1){
        // error from writei
        break;
      }
      i += r;
    }
    ret = (i == n ? n : -1);
  } else {
    panic("filewrite");
  }

  return ret;
}

