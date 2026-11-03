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

struct spinlock info_meta_lock;
uint64 info_epoch = 1;

void
fileinit(void)
{
  initlock(&ftable.lock, "ftable");
  initlock(&info_meta_lock, "info_meta");
  info_epoch = 1;
}

void
info_meta_init(void)
{
  initlock(&info_meta_lock, "info_meta");
  info_epoch = 1;
}

void
info_meta_bump(void)
{
  acquire(&info_meta_lock);
  info_epoch++;
  release(&info_meta_lock);
}

// Allocate a file structure.
// Invariant: acquire info_meta_lock before ftable.lock to preserve hierarchy:
// wait_lock -> p->lock -> info_meta_lock -> ftable.lock
struct file*
filealloc(void)
{
  struct file *f;

  acquire(&info_meta_lock);
  acquire(&ftable.lock);
  for(f = ftable.file; f < ftable.file + NFILE; f++){
    if(f->ref == 0){
      f->ref = 1;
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
      release(&info_meta_lock);
      return f;
    }
  }
  release(&ftable.lock);
  release(&info_meta_lock);
  return 0;
}

// Increment ref count for file f.
struct file*
filedup(struct file *f)
{
  acquire(&info_meta_lock);
  acquire(&ftable.lock);
  if(f->ref < 1)
    panic("filedup");
  f->ref++;
  info_epoch++;
  release(&ftable.lock);
  release(&info_meta_lock);
  return f;
}

// Close file f.  (Decrement ref count, close when reaches 0.)
// Cleanup operations (pipeclose, iput) are executed AFTER releasing locks
// to ensure no sleeping or transaction happens inside spinlocks.
void
fileclose(struct file *f)
{
  struct file ff;

  acquire(&info_meta_lock);
  acquire(&ftable.lock);
  if(f->ref < 1)
    panic("fileclose");
  if(--f->ref > 0){
    info_epoch++;
    release(&ftable.lock);
    release(&info_meta_lock);
    return;
  }
  ff = *f;
  f->ref = 0;
  f->type = FD_NONE;
  info_epoch++;
  release(&ftable.lock);
  release(&info_meta_lock);

  if(ff.type == FD_PIPE){
    pipeclose(ff.pipe, ff.writable);
  } else if(ff.type == FD_INODE || ff.type == FD_DEVICE){
    begin_op();
    iput(ff.ip);
    end_op();
  }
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

//
// File collector and ID translation functions for Person B
//

// Map internal struct file pointer to global table slot index (0 .. NFILE-1)
int
file_to_id(struct file *f)
{
  if(f == 0)
    return -1;
  int id = (int)(f - ftable.file);
  if(id < 0 || id >= NFILE)
    return -1;
  return id;
}

// Map slot index back to struct file pointer
struct file*
id_to_file(int file_id)
{
  if(file_id < 0 || file_id >= NFILE)
    return 0;
  return &ftable.file[file_id];
}

// Return total count of active file objects in ftable
int
count_active_files(void)
{
  int count = 0;
  acquire(&ftable.lock);
  for(int i = 0; i < NFILE; i++){
    if(ftable.file[i].ref > 0)
      count++;
  }
  release(&ftable.lock);
  return count;
}

// Map internal FD_* enum to user ABI SYSINFO_TYPE_*
static int
file_type_to_abi(int type)
{
  switch(type){
    case FD_PIPE:
      return SYSINFO_TYPE_PIPE;
    case FD_INODE:
      return SYSINFO_TYPE_INODE;
    case FD_DEVICE:
      return SYSINFO_TYPE_DEVICE;
    default:
      return SYSINFO_TYPE_NONE;
  }
}

// Collect active files into files buffer when caller already holds ftable.lock / metadata coordination
int
collect_file_info_locked(struct sysinfo_file *files, int max_files)
{
  if(files == 0 || max_files <= 0)
    return -1;

  int count = 0;
  for(int i = 0; i < NFILE && count < max_files; i++){
    struct file *f = &ftable.file[i];
    if(f->ref > 0){
      files[count].file_id = i;
      files[count].type = file_type_to_abi(f->type);
      files[count].readable = f->readable;
      files[count].writable = f->writable;
      files[count].ref = f->ref;
      files[count].nusers = 0;
      memset(files[count].user_pids, 0, sizeof(files[count].user_pids));
      count++;
    }
  }
  for(int i = count; i < max_files; i++){
    files[i].file_id = -1;
    files[i].type = SYSINFO_TYPE_NONE;
    files[i].readable = 0;
    files[i].writable = 0;
    files[i].ref = 0;
    files[i].nusers = 0;
    memset(files[i].user_pids, 0, sizeof(files[i].user_pids));
  }
  return count;
}

// Collect active files with proper ftable locking
int
collect_file_info(struct sysinfo_file *files, int max_files)
{
  acquire(&ftable.lock);
  int count = collect_file_info_locked(files, max_files);
  release(&ftable.lock);
  return count;
}


