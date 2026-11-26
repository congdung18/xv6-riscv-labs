#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/sysinfo.h"
#include "user/user.h"

static struct sysinfo sample;
static int failed_calls;
static int retries;

struct exec_report {
  int pid;
  int ppid;
  int file_id;
  uint64 count;
};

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
validate_snapshot(void)
{
  check(sample.version == SYSINFO_VERSION && sample.size == sizeof(sample), "ABI");
  check(sample.nproc > 0 && sample.nproc <= NPROC, "process count");
  check(sample.nfile > 0 && sample.nfile <= NFILE, "file count");
  check(sample.reserved == 0, "reserved field");
  check(sample.freemem % 4096 == 0 && sample.freemem < 128UL * 1024 * 1024,
        "free physical bytes");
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
    char *after_parent = (char *)&entry->ppid + sizeof(entry->ppid);
    zero_tail(after_parent, (char *)&entry->sched_count - after_parent);
    char *after_fds = (char *)(entry->fds + NOFILE);
    zero_tail(after_fds, (char *)(entry+1) - after_fds);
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
snapshot(void)
{
  int result = -1;
  for(int attempt = 0; attempt < 100 && result < 0; attempt++){
    result = sysinfo(&sample);
    if(result < 0){
      failed_calls++;
      sleep(1);
    }
  }
  check(result == 0, "snapshot succeeds");
  retries += sample.retries;
  validate_snapshot();
}

static void
reap(int pid)
{
  int status;
  check(wait(&status) == pid && status == 0, "child exit status");
}

static void
await_state(int pid, int state)
{
  for(int attempt = 0; attempt < 100; attempt++){
    snapshot();
    struct sysinfo_proc *entry = process(pid);
    if((state == SI_UNUSED && entry == 0) || (entry && entry->state == state))
      return;
    sleep(1);
  }
  check(0, "process state timeout");
}

static void
display(void)
{
  printf("FREE MEMORY %ld bytes\n", sample.freemem);
  printf("FILES id type R W ref users\n");
  for(int index = 0; index < sample.nfile; index++){
    struct sysinfo_file *entry = &sample.files[index];
    printf("%d %d %d %d %d", entry->file_id, entry->type,
           entry->readable, entry->writable, entry->ref);
    for(int owner = 0; owner < entry->nusers; owner++)
      printf(" %d", entry->user_pids[owner]);
    printf("\n");
  }
  printf("PROCESSES pid state ppid sched_count FD:file_id\n");
  for(int index = 0; index < sample.nproc; index++){
    struct sysinfo_proc *entry = &sample.procs[index];
    printf("%d %d %d %ld", entry->pid, entry->state, entry->ppid, entry->sched_count);
    for(int slot = 0; slot < entry->nfd; slot++)
      printf(" %d:%d", entry->fds[slot].fd, entry->fds[slot].file_id);
    printf("\n");
  }
}

static void
sharing(void)
{
  int pid = getpid();
  snapshot();
  int files = sample.nfile;
  int descriptors = process(pid)->nfd;
  int first = open("si-test", O_CREATE | O_RDWR | O_TRUNC);
  int second = open("si-test", O_RDONLY);
  check(first >= 0 && second >= 0, "open two objects");
  check(write(first, "abcdef", 6) == 6, "sharing file content");
  struct stat first_stat, second_stat;
  check(fstat(first, &first_stat) == 0 && fstat(second, &second_stat) == 0 &&
        first_stat.ino == second_stat.ino && first_stat.dev == second_stat.dev,
        "independent opens share inode");
  snapshot();
  check(sample.nfile == files+2 && process(pid)->nfd == descriptors+2,
        "open adds objects and descriptors");
  int alias = dup(first);
  check(first >= 0 && second >= 0 && alias >= 0, "open and dup");
  snapshot();
  int id = file_id(pid, first);
  check(sample.nfile == files+2 && process(pid)->nfd == descriptors+3,
        "dup adds descriptor, not object");
  check(id == file_id(pid, alias) && id != file_id(pid, second), "open versus dup");
  check(file(id)->ref == 2 && file(id)->nusers == 1, "dup ref and users");
  check(file(id)->type == SI_FD_INODE && file(id)->readable && file(id)->writable,
        "inode metadata");
  struct sysinfo_file *readonly = file(file_id(pid, second));
  check(readonly->readable && !readonly->writable, "read-only metadata");
  int writer = open("si-test", O_WRONLY);
  check(writer >= 0, "write-only open");
  snapshot();
  struct sysinfo_file *writeonly = file(file_id(pid, writer));
  check(!writeonly->readable && writeonly->writable, "write-only metadata");
  close(writer);
  int gate[2], reports[2];
  check(pipe(gate) == 0 && pipe(reports) == 0, "pipe");
  snapshot();
  struct sysinfo_file *reader = file(file_id(pid, gate[0]));
  check(reader->type == SI_FD_PIPE && reader->readable && !reader->writable,
        "pipe read metadata");
  struct sysinfo_file *output = file(file_id(pid, gate[1]));
  check(output->type == SI_FD_PIPE && !output->readable && output->writable,
        "pipe write metadata");
  check(file(file_id(pid, 1))->type == SI_FD_DEVICE, "console device metadata");
  int processes = sample.nproc;
  int child = fork();
  check(child >= 0, "fork");
  if(child == 0){
    char token;
    close(gate[1]);
    close(reports[0]);
    check(read(gate[0], &token, 1) == 1, "child handshake");
    close(second);
    check(write(reports[1], "x", 1) == 1, "report inherited close");
    check(read(gate[0], &token, 1) == 0, "hold child after close");
    exit(0);
  }
  close(gate[0]);
  close(reports[1]);
  snapshot();
  check(sample.nproc == processes+1, "fork increases process count");
  check(process(child)->ppid == pid, "child parent PID");
  check(file_id(child, first) == id && file(id)->ref == 4 && file(id)->nusers == 2,
        "fork sharing");
  check(file(file_id(pid, gate[1]))->type == SI_FD_PIPE, "pipe metadata");
  check(write(gate[1], "x", 1) == 1, "release child");
  char content[2];
  check(read(reports[0], content, 1) == 1, "inherited close acknowledged");
  await_state(child, SI_SLEEPING);
  struct sysinfo_proc *live = process(child);
  for(int index = 0; index < live->nfd; index++)
    check(live->fds[index].fd != second, "closed child FD absent while alive");
  int readonly_id = file_id(pid, second);
  check(file(readonly_id)->ref == 1 && file(readonly_id)->nusers == 1 &&
        file(readonly_id)->user_pids[0] == pid, "parent retains closed child object");
  check(read(second, content, 2) == 2 && memcmp(content, "ab", 2) == 0,
        "parent reads after child close");
  close(reports[0]);
  close(gate[1]);
  printf("F7 PASS: live child FD removed, parent object and read preserved\n");
  int zombie = 0;
  for(int attempt = 0; attempt < 100 && !zombie; attempt++){
    snapshot();
    zombie = process(child) && process(child)->state == SI_ZOMBIE;
    if(!zombie)
      sleep(1);
  }
  check(zombie && process(child)->nfd == 0 && sample.nproc == processes+1,
        "zombie remains counted with no descriptors");
  reap(child);
  snapshot();
  check(sample.nproc == processes && process(child) == 0 &&
        file(id)->ref == 2 && file(id)->nusers == 1,
        "wait removes process and inherited refs");
  uint64 before = process(pid)->sched_count;
  sleep(2);
  snapshot();
  check(process(pid)->sched_count > before, "scheduler counter grows");
  close(alias);
  check(unlink("si-test") == 0 && open("si-test", O_RDONLY) == -1,
        "unlink removes name, not open object");
  snapshot();
  check(file_id(pid, first) == id && file(id)->ref == 1, "unlinked object remains live");
  check(read(second, content, 2) == 2 && memcmp(content, "cd", 2) == 0,
        "unlinked open file remains readable");
  close(first);
  close(second);
  snapshot();
  check(sample.nfile == files && process(pid)->nfd == descriptors && file(id) == 0,
        "last close removes objects and descriptors");
  printf("F1-F4/F6/F9/F13/P1-P4/P6 PASS: metadata, sharing and lifecycle\n");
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
independent_open(void)
{
  int gate[2], reports[2];
  int descriptor = open("si-independent", O_CREATE | O_RDWR | O_TRUNC);
  check(descriptor >= 0 && write(descriptor, "abcdef", 6) == 6, "independent setup");
  close(descriptor);
  descriptor = open("si-independent", O_RDONLY);
  check(descriptor >= 0 && pipe(gate) == 0 && pipe(reports) == 0, "independent pipes");
  int child = fork();
  check(child >= 0, "independent fork");
  if(child == 0){
    close(gate[1]);
    close(reports[0]);
    close(descriptor);
    int own = open("si-independent", O_RDONLY);
    char bytes[2], token;
    check(own >= 0 && read(own, bytes, 2) == 2 && memcmp(bytes, "ab", 2) == 0,
          "independent child offset");
    check(write(reports[1], &own, sizeof(own)) == sizeof(own), "report child FD");
    check(read(gate[0], &token, 1) == 1, "hold independent child");
    exit(0);
  }
  close(gate[0]);
  close(reports[1]);
  int child_fd;
  check(read(reports[0], &child_fd, sizeof(child_fd)) == sizeof(child_fd), "child ready");
  char bytes[2];
  check(read(descriptor, bytes, 2) == 2 && memcmp(bytes, "ab", 2) == 0,
        "independent parent offset");
  snapshot();
  int parent_id = file_id(getpid(), descriptor);
  int child_id = file_id(child, child_fd);
  check(parent_id != child_id && file(parent_id)->inum == file(child_id)->inum,
        "two processes independently open same inode");
  check(file(parent_id)->nusers == 1 && file(child_id)->nusers == 1,
        "independent object owners");
  check(write(gate[1], "x", 1) == 1, "release independent child");
  reap(child);
  close(gate[1]);
  close(reports[0]);
  close(descriptor);
  unlink("si-independent");
  printf("F8 PASS: independent processes, same inode and independent offsets\n");
}

static void
process_lifecycle(void)
{
  snapshot();
  int init_pid = 0;
  for(int index = 0; index < sample.nproc; index++)
    if(sample.procs[index].ppid == 0)
      init_pid = sample.procs[index].pid;
  check(init_pid > 0 && init_pid != getpid(), "discover init PID");
  int gate[2], reports[2];
  check(pipe(gate) == 0 && pipe(reports) == 0, "orphan pipes");
  int child = fork();
  check(child >= 0, "orphan parent fork");
  if(child == 0){
    close(gate[1]);
    close(reports[0]);
    int orphan = fork();
    check(orphan >= 0, "orphan fork");
    if(orphan == 0){
      close(reports[1]);
      char token;
      check(read(gate[0], &token, 1) == 0, "orphan released by EOF");
      exit(0);
    }
    check(write(reports[1], &orphan, sizeof(orphan)) == sizeof(orphan), "orphan PID");
    exit(0);
  }
  close(gate[0]);
  close(reports[1]);
  int orphan;
  check(read(reports[0], &orphan, sizeof(orphan)) == sizeof(orphan), "receive orphan PID");
  reap(child);
  await_state(orphan, SI_SLEEPING);
  check(process(orphan)->ppid == init_pid, "orphan adopted by init");
  close(gate[1]);
  close(reports[0]);
  await_state(orphan, SI_UNUSED);
  printf("P5 PASS: orphan reparenting through sysinfo\n");

  check(pipe(reports) == 0, "exec pipe");
  child = fork();
  check(child >= 0, "exec fork");
  if(child == 0){
    close(reports[0]);
    for(int pause = 0; pause < 8; pause++)
      sleep(1);
    snapshot();
    struct sysinfo_proc *entry = process(getpid());
    struct exec_report report = {getpid(), entry->ppid,
                                 file_id(getpid(), reports[1]), entry->sched_count};
    check(write(reports[1], &report, sizeof(report)) == sizeof(report), "before exec");
    char descriptor[] = {'0' + reports[1]/10, '0' + reports[1]%10, 0};
    char *arguments[] = {"sysinfotest", "--after-exec", descriptor, 0};
    exec("sysinfotest", arguments);
    check(0, "exec failed");
  }
  close(reports[1]);
  struct exec_report before, after;
  check(read(reports[0], &before, sizeof(before)) == sizeof(before), "before exec report");
  check(read(reports[0], &after, sizeof(after)) == sizeof(after), "after exec report");
  check(before.pid == child && after.pid == child && before.ppid == getpid() &&
        after.ppid == before.ppid && after.file_id == before.file_id &&
        after.count >= before.count, "exec preserves identity, FD and counter");
  close(reports[0]);
  reap(child);
  printf("P7 PASS: exec preserves PID, PPID, FD and scheduling count\n");
}

static void
file_limit(void)
{
  int seed = open("si-global", O_CREATE | O_RDWR | O_TRUNC);
  check(seed >= 0, "create NFILE test inode");
  close(seed);
  int gate[2], reports[2];
  check(pipe(gate) == 0 && pipe(reports) == 0, "NFILE pipes");
  snapshot();
  int baseline = sample.nfile;
  // Dùng chung hai pipe và một inode để chạm NFILE trước giới hạn tài nguyên khác.
  for(int worker = 0; worker < 10; worker++){
    int child = fork();
    check(child >= 0, "NFILE worker fork");
    if(child == 0){
      close(gate[1]);
      close(reports[0]);
      int opened = 0;
      while(open("si-global", O_RDONLY) >= 0)
        opened++;
      int report[] = {getpid(), opened};
      check(write(reports[1], report, sizeof(report)) == sizeof(report), "NFILE report");
      char token;
      check(read(gate[0], &token, 1) == 1, "NFILE release");
      exit(0);
    }
  }
  int worker_pids[10], opened[10];
  for(int worker = 0; worker < 10; worker++){
    int report[2];
    check(read(reports[0], report, sizeof(report)) == sizeof(report), "NFILE worker ready");
    worker_pids[worker] = report[0];
    opened[worker] = report[1];
  }
  snapshot();
  check(sample.nfile == NFILE, "global file table full");
  int global_failure = 0;
  for(int worker = 0; worker < 10; worker++){
    struct sysinfo_proc *entry = process(worker_pids[worker]);
    check(entry && entry->nfd == opened[worker]+5, "NFILE per-process descriptors");
    if(entry->nfd < NOFILE)
      global_failure = 1;
  }
  check(global_failure && open("si-global", O_RDONLY) == -1,
        "NFILE failure while local slots remain");
  check(write(gate[1], "0123456789", 10) == 10, "release NFILE workers");
  for(int worker = 0; worker < 10; worker++){
    int status;
    check(wait(&status) > 0 && status == 0, "NFILE worker status");
  }
  snapshot();
  check(sample.nfile == baseline, "NFILE exit cleanup");
  seed = open("si-global", O_RDONLY);
  check(seed >= 0, "NFILE recovery");
  close(seed);
  close(gate[0]);
  close(gate[1]);
  close(reports[0]);
  close(reports[1]);
  unlink("si-global");
  printf("F11 PASS: NFILE exhaustion and recovery, distinct from NOFILE\n");
}

static void
recycled_processes(void)
{
  int gate[2], reports[2];
  int pid = getpid(), previous = -1;
  check(pipe(gate) == 0 && pipe(reports) == 0, "reuse pipes");
  snapshot();
  int processes = sample.nproc, files = sample.nfile;
  int descriptors = process(pid)->nfd;
  for(int round = 0; round < 8; round++){
    int child = fork();
    check(child >= 0, "reuse fork");
    if(child == 0){
      char token;
      close(gate[1]);
      close(reports[0]);
      check(read(gate[0], &token, 1) == 1, "hold fresh child");
      int source = open("README", O_RDONLY);
      check(source >= 0 && dup(source) >= 0, "reuse child private descriptors");
      for(int tick = 0; tick < 8; tick++)
        sleep(1);
      check(write(reports[1], "x", 1) == 1, "reuse child ready");
      check(read(gate[0], &token, 1) == 1, "hold aged child");
      exit(0);
    }
    await_state(child, SI_SLEEPING);
    check(process(previous) == 0 && sample.nproc == processes+1 &&
          process(child)->ppid == pid && process(child)->nfd == descriptors-2,
          "fresh child has no stale PID, parent or extra FD");
    struct sysinfo_proc *fresh = process(child);
    for(int index = 0; index < fresh->nfd; index++)
      check(fresh->fds[index].fd != gate[1] && fresh->fds[index].fd != reports[0] &&
            file_id(pid, fresh->fds[index].fd) == fresh->fds[index].file_id,
            "fresh child has exactly inherited FD mappings");
    uint64 count = fresh->sched_count;
    check(write(gate[1], "x", 1) == 1, "age reused child");
    char token;
    check(read(reports[0], &token, 1) == 1, "aged child acknowledged");
    await_state(child, SI_SLEEPING);
    check(process(child)->sched_count > count && process(child)->nfd == descriptors &&
          sample.nfile == files+1, "aged child counter and private FDs");
    check(write(gate[1], "x", 1) == 1, "exit reused child");
    await_state(child, SI_ZOMBIE);
    check(process(child)->nfd == 0, "reused zombie drops private FDs");
    reap(child);
    snapshot();
    check(process(child) == 0 && sample.nproc == processes && sample.nfile == files,
          "reuse wait restores baseline");
    previous = child;
  }
  close(gate[0]);
  close(gate[1]);
  close(reports[0]);
  close(reports[1]);
  printf("P8 PASS: eight create/reap cycles, inherited FD/parent and counter growth\n");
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
        int source = open("README", O_RDONLY);
        int alias = dup(descriptors[0]);
        check(source >= 0 && alias >= 0, "concurrent open/dup");
        if(attempt % 10 == 0){
          int nested = fork();
          check(nested >= 0, "concurrent nested fork");
          if(nested == 0){
            snapshot();
            exit(0);
          }
          reap(nested);
        }
        snapshot();
        close(source);
        close(alias);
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
main(int argc, char **argv)
{
  failed_calls = 0;
  retries = 0;
  if(argc == 3 && strcmp(argv[1], "--after-exec") == 0){
    int descriptor = atoi(argv[2]);
    snapshot();
    struct sysinfo_proc *entry = process(getpid());
    struct exec_report report = {getpid(), entry->ppid,
                                 file_id(getpid(), descriptor), entry->sched_count};
    check(write(descriptor, &report, sizeof(report)) == sizeof(report), "after exec");
    exit(0);
  }
  check(sysinfo(0) == -1, "null pointer");
  check(sysinfo((void *)~0UL) == -1, "invalid pointer");
  check(sysinfo((void *)main) == -1, "read-only text");
  check(sbrk(4096) != (char *)-1, "boundary test allocation");
  char *end = sbrk(0);
  check(sysinfo((void *)(end-8)) == -1, "unmapped boundary");
  check(sbrk(-4096) != (char *)-1, "boundary test cleanup");
  check(sysinfo((void *)(((uint64)&end & ~4095UL)-8)) == -1, "stack guard page");
  snapshot();
  display();
  sharing();
  independent_open();
  process_lifecycle();
  recycled_processes();
  rollback();
  printf("F10 PASS: descriptor exhaustion and rollback\n");
  file_limit();
  churn();
  printf("S5-S6/S8 PASS: concurrent callers and open/dup/pipe/fork/exit churn\n");
  char *buffer = sbrk(sizeof(sample)+2);
  check(buffer != (char *)-1, "heap buffer allocation");
  memset(buffer, 0xa5, sizeof(sample)+2);
  check(buffer != (char *)-1 && sysinfo((void *)(buffer+1)) == 0,
        "unaligned multipage buffer");
  check((uchar)buffer[0] == 0xa5 && (uchar)buffer[sizeof(sample)+1] == 0xa5,
        "copyout respects buffer boundaries");
  // Sao chép về địa chỉ thẳng hàng trước khi đọc uint64 của buffer lệch byte.
  memmove(&sample, buffer+1, sizeof(sample));
  validate_snapshot();
  check(sbrk(-(int)(sizeof(sample)+2)) != (char *)-1, "buffer cleanup");
  printf("S1-S4/S9 PASS: bad pointers, guard, multipage data and zero padding\n");
  printf("SYSINFO caller stats: failed_calls=%d retries=%d\n", failed_calls, retries);
  printf("LAB1 SYSINFO PASS\n");
  exit(0);
}
