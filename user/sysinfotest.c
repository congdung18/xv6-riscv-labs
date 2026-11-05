#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/sysinfo.h"
#include "user/user.h"

static struct sysinfo sample;

static void
check(int condition, char *message)
{
  if(!condition){
    printf("sysinfotest FAIL: %s\n", message);
    exit(1);
  }
}

static struct sysinfo_proc*
process(int pid)
{
  for(int index = 0; index < sample.nproc; index++)
    if(sample.procs[index].pid == pid)
      return &sample.procs[index];
  return 0;
}

static struct sysinfo_file*
file(int id)
{
  for(int index = 0; index < sample.nfile; index++)
    if(sample.files[index].file_id == id)
      return &sample.files[index];
  return 0;
}

static int
file_id(int pid, int fd)
{
  struct sysinfo_proc *entry = process(pid);
  check(entry != 0, "process present");
  for(int index = 0; index < entry->nfd; index++)
    if(entry->fds[index].fd == fd)
      return entry->fds[index].file_id;
  check(0, "FD present");
  return -1;
}

static void
zero_tail(void *buffer, int length)
{
  char *bytes = buffer;
  for(int index = 0; index < length; index++)
    check(bytes[index] == 0, "unused output is zero");
}

static void
snapshot(void)
{
  int result = -1;
  for(int attempt = 0; attempt < 100 && result < 0; attempt++)
    result = sysinfo(&sample);
  check(result == 0, "snapshot succeeds");
  check(sample.version == SYSINFO_VERSION && sample.size == sizeof(sample), "ABI");
  check(sample.nproc > 0 && sample.nproc <= NPROC, "process count");
  check(sample.nfile > 0 && sample.nfile <= NFILE, "file count");
  check(sample.reserved == 0, "reserved field");
  for(int index = 0; index < sample.nproc; index++){
    struct sysinfo_proc *entry = &sample.procs[index];
    check(entry->pid > 0 && entry->state > SI_UNUSED && entry->state <= SI_ZOMBIE,
          "process fields");
    check(entry->nfd >= 0 && entry->nfd <= NOFILE, "FD count");
    for(int slot = 0; slot < entry->nfd; slot++){
      check(entry->fds[slot].fd >= 0 && entry->fds[slot].fd < NOFILE, "FD range");
      if(slot > 0)
        check(entry->fds[slot-1].fd < entry->fds[slot].fd, "FD order");
      check(file(entry->fds[slot].file_id) != 0, "FD maps to live file");
    }
    zero_tail(entry->fds + entry->nfd, (NOFILE-entry->nfd)*sizeof(entry->fds[0]));
  }
  for(int index = 0; index < sample.nfile; index++){
    struct sysinfo_file *entry = &sample.files[index];
    int links = 0, users = 0;
    check(entry->file_id >= 0 && entry->file_id < NFILE, "file ID range");
    if(index > 0)
      check(sample.files[index-1].file_id < entry->file_id, "file ID order");
    check(entry->type >= SI_FD_NONE && entry->type <= SI_FD_DEVICE, "file type");
    check((entry->readable == 0 || entry->readable == 1) &&
          (entry->writable == 0 || entry->writable == 1), "file permissions");
    for(int proc_index = 0; proc_index < sample.nproc; proc_index++){
      struct sysinfo_proc *owner = &sample.procs[proc_index];
      int found = 0;
      for(int slot = 0; slot < owner->nfd; slot++){
        if(owner->fds[slot].file_id == entry->file_id){
          links++;
          found = 1;
        }
      }
      if(found){
        check(users < entry->nusers && entry->user_pids[users] == owner->pid,
              "reverse mapping and PID deduplication");
        users++;
      }
    }
    check(entry->ref > 0 && entry->ref >= links && users == entry->nusers,
          "reference counts");
    zero_tail(entry->user_pids + users, (NPROC-users)*sizeof(int));
  }
  zero_tail(sample.procs + sample.nproc, (NPROC-sample.nproc)*sizeof(sample.procs[0]));
  zero_tail(sample.files + sample.nfile, (NFILE-sample.nfile)*sizeof(sample.files[0]));
}

static void
sharing(void)
{
  int pid = getpid();
  int first = open("si-test", O_CREATE | O_RDWR | O_TRUNC);
  int second = open("si-test", O_RDONLY);
  int alias = dup(first);
  check(first >= 0 && second >= 0 && alias >= 0, "open and dup");
  snapshot();
  int id = file_id(pid, first);
  check(id == file_id(pid, alias) && id != file_id(pid, second), "open versus dup");
  check(file(id)->ref == 2 && file(id)->nusers == 1, "dup ref and users");
  check(file(id)->type == SI_FD_INODE && file(id)->readable && file(id)->writable,
        "inode metadata");
  int gate[2];
  check(pipe(gate) == 0, "pipe");
  int child = fork();
  check(child >= 0, "fork");
  if(child == 0){
    char token;
    close(gate[1]);
    check(read(gate[0], &token, 1) == 1, "child handshake");
    exit(0);
  }
  close(gate[0]);
  snapshot();
  check(process(child)->ppid == pid, "child parent PID");
  check(file_id(child, first) == id && file(id)->ref == 4 && file(id)->nusers == 2,
        "fork sharing");
  check(file(file_id(pid, gate[1]))->type == SI_FD_PIPE, "pipe metadata");
  check(write(gate[1], "x", 1) == 1, "release child");
  close(gate[1]);
  int zombie = 0;
  for(int attempt = 0; attempt < 100 && !zombie; attempt++){
    snapshot();
    zombie = process(child) && process(child)->state == SI_ZOMBIE;
    if(!zombie)
      sleep(1);
  }
  check(zombie && process(child)->nfd == 0, "zombie closes descriptors");
  check(wait(0) == child, "wait child");
  snapshot();
  check(process(child) == 0 && file(id)->ref == 2 && file(id)->nusers == 1,
        "wait removes process and inherited refs");
  uint64 before = process(pid)->sched_count;
  sleep(2);
  snapshot();
  check(process(pid)->sched_count > before, "scheduler counter grows");
  close(alias);
  close(first);
  close(second);
  unlink("si-test");
}

static void
rollback(void)
{
  int descriptors[NOFILE], count = 0;
  int ends[2];
  int pid = getpid();
  int created = open("si-limit", O_CREATE | O_RDWR);
  check(created >= 0, "create limit test file");
  close(created);
  snapshot();
  int files = sample.nfile;
  while(count < NOFILE){
    int descriptor = dup(1);
    if(descriptor < 0)
      break;
    descriptors[count++] = descriptor;
  }
  check(count > 0 && dup(1) == -1, "dup exhaustion");
  check(open("si-limit", O_RDONLY) == -1, "open exhaustion rollback");
  check(pipe(ends) == -1, "pipe exhaustion rollback");
  snapshot();
  check(process(pid)->nfd == NOFILE && sample.nfile == files, "no leaked file objects");
  close(descriptors[--count]);
  check(pipe(ends) == -1, "pipe partial allocation rollback");
  snapshot();
  check(process(pid)->nfd == NOFILE-1 && sample.nfile == files, "no leaked pipe FD");
  while(count > 0)
    close(descriptors[--count]);
  snapshot();
  int open_fds = process(pid)->nfd;
  check(pipe((void *)~0UL) == -1, "pipe copyout rollback");
  snapshot();
  check(process(pid)->nfd == open_fds && sample.nfile == files, "copyout frees pipe");
  unlink("si-limit");
}

static void
churn(void)
{
  int children[3];
  for(int index = 0; index < 3; index++){
    children[index] = fork();
    check(children[index] >= 0, "concurrent fork");
    if(children[index] == 0){
      for(int attempt = 0; attempt < 40; attempt++){
        int descriptors[2];
        check(pipe(descriptors) == 0, "concurrent pipe");
        snapshot();
        close(descriptors[0]);
        close(descriptors[1]);
      }
      exit(0);
    }
  }
  for(int attempt = 0; attempt < 40; attempt++)
    snapshot();
  for(int index = 0; index < 3; index++){
    int status;
    check(wait(&status) > 0 && status == 0, "concurrent callers finish");
  }
}

int
main(void)
{
  check(sysinfo(0) == -1, "null pointer");
  check(sysinfo((void *)~0UL) == -1, "invalid pointer");
  check(sysinfo((void *)main) == -1, "read-only text");
  check(sbrk(4096) != (char *)-1, "boundary test allocation");
  char *end = sbrk(0);
  check(sysinfo((void *)(end-8)) == -1, "unmapped boundary");
  check(sbrk(-4096) != (char *)-1, "boundary test cleanup");
  snapshot();
  sharing();
  rollback();
  churn();
  char *buffer = sbrk(sizeof(sample)+1);
  check(buffer != (char *)-1 && sysinfo((void *)(buffer+1)) == 0,
        "unaligned multipage buffer");
  check(sbrk(-(int)(sizeof(sample)+1)) != (char *)-1, "buffer cleanup");
  printf("LAB1 SYSINFO PASS\n");
  exit(0);
}
