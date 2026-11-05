#include "kernel/types.h"
#include "user/user.h"
#include "tests/process_probe.h"

static struct process_probe sample;

struct report {
  int pid;
  int slot;
  uint64 count;
};

static void
check(int condition, char *message)
{
  if(!condition){
    printf("FAIL: %s\n", message);
    exit(1);
  }
}

static void
snapshot(void)
{
  int result = -1;
  for(int attempt = 0; attempt < 100 && result < 0; attempt++){
    result = procprobe(&sample, NPROC);
    if(result < 0)
      sleep(1);
  }
  check(result == 0, "collector did not complete");
  check(sample.nproc > 0 && sample.nproc <= NPROC, "nproc bounds");
  for(int index = 0; index < sample.nproc; index++){
    struct sysinfo_proc *entry = &sample.procs[index];
    check(entry->pid > 0 && entry->state > UNUSED && entry->state <= ZOMBIE,
          "invalid process row");
    check(sample.slots[index] >= 0 && sample.slots[index] < NPROC,
          "invalid process slot");
    if(index > 0)
      check(sample.slots[index] > sample.slots[index-1], "duplicate slot");
    for(int earlier = 0; earlier < index; earlier++)
      check(entry->pid != sample.procs[earlier].pid, "duplicate PID");
    check(entry->nfd == 0, "FD placeholders must be empty before B integration");
  }
  for(int index = sample.nproc; index < NPROC; index++){
    char empty[sizeof(struct sysinfo_proc)] = {0};
    check(memcmp(&sample.procs[index], &empty, sizeof(empty)) == 0,
          "unused output bytes not cleared");
    check(sample.slots[index] == -1, "unused output slot not cleared");
  }
}

static int
find(int pid)
{
  for(int index = 0; index < sample.nproc; index++)
    if(sample.procs[index].pid == pid)
      return index;
  return -1;
}

static int
await_state(int pid, int state)
{
  for(int attempt = 0; attempt < 100; attempt++){
    snapshot();
    int index = find(pid);
    if(state == UNUSED && index < 0)
      return -1;
    if(index >= 0 && sample.procs[index].state == state)
      return index;
    sleep(1);
  }
  check(0, "process state timeout");
  return -1;
}

static struct report
self(void)
{
  snapshot();
  int index = find(getpid());
  check(index >= 0, "caller missing");
  struct report result = {getpid(), sample.slots[index],
                          sample.procs[index].sched_count};
  check(result.count >= 1, "first dispatch not counted");
  return result;
}

static void
send_report(int descriptor)
{
  struct report result = self();
  check(write(descriptor, &result, sizeof(result)) == sizeof(result), "report write");
}

static struct report
receive_report(int descriptor)
{
  struct report result;
  check(read(descriptor, &result, sizeof(result)) == sizeof(result), "report read");
  return result;
}

static void
reap(int pid)
{
  int status = -1;
  check(wait(&status) == pid && status == 0, "wait or child failure");
}

static void
number(char *buffer, int value)
{
  char reversed[16];
  int length = 0;
  do {
    reversed[length++] = '0' + value % 10;
    value /= 10;
  } while(value);
  for(int index = 0; index < length; index++)
    buffer[index] = reversed[length-index-1];
  buffer[length] = 0;
}

int
main(int argc, char **argv)
{
  if(argc == 3 && strcmp(argv[1], "exec") == 0){
    send_report(atoi(argv[2]));
    exit(0);
  }

  struct report initial = self();
  int baseline = sample.nproc;
  int init_pid = 0;
  for(int index = 0; index < sample.nproc; index++)
    if(sample.procs[index].ppid == 0)
      init_pid = sample.procs[index].pid;
  check(init_pid > 0 && init_pid != initial.pid, "init discovery");
  check(procprobe((void *)0xffffffffffffffffUL, NPROC) == -1, "bad user pointer");
  check(procprobe(&sample, -1) == -1, "negative capacity");
  check(procprobe(&sample, NPROC+1) == -1, "oversize capacity");
  check(procprobe(&sample, 0) == -1, "short capacity");
  snapshot();
  printf("P1 PASS: caller, init, counts, bounds, zeroed output, error cleanup\n");

  for(int round = 0; round < 20; round++)
    sleep(1);
  struct report before = self();
  int gate[2], reports[2];
  check(pipe(gate) == 0 && pipe(reports) == 0, "pipe setup");
  int child = fork();
  check(child >= 0, "fork");
  if(child == 0){
    close(gate[1]);
    close(reports[0]);
    send_report(reports[1]);
    char token;
    check(read(gate[0], &token, 1) == 0, "gate EOF");
    exit(0);
  }
  close(gate[0]);
  close(reports[1]);
  struct report fresh = receive_report(reports[0]);
  int index = await_state(child, SLEEPING);
  check(sample.nproc == baseline+1 && fresh.pid == child, "fork membership");
  check(sample.procs[index].ppid == initial.pid, "child PPID");
  check(fresh.count < before.count, "child inherited parent counter");
  printf("P2 PASS: fork, sleeping child, PPID, fresh counter\n");
  printf("  parent pid=%d count=%ld; child pid=%d ppid=%d count=%ld\n",
         initial.pid, before.count, child, sample.procs[index].ppid, fresh.count);
  close(gate[1]);
  index = await_state(child, ZOMBIE);
  check(sample.nproc == baseline+1, "zombie omitted");
  check(sample.procs[index].sched_count >= fresh.count, "counter decreased");
  uint64 zombie_epoch = sample.epoch;
  printf("P3 PASS: zombie remains until wait\n");
  reap(child);
  snapshot();
  check(find(child) < 0 && sample.nproc == baseline, "wait did not remove child");
  check(sample.epoch > zombie_epoch, "free lifecycle epoch unchanged");
  close(reports[0]);
  printf("P4 PASS: wait removes PID and updates lifecycle epoch\n");

  check(pipe(gate) == 0 && pipe(reports) == 0, "orphan pipes");
  child = fork();
  check(child >= 0, "orphan parent fork");
  if(child == 0){
    close(gate[1]);
    close(reports[0]);
    int orphan = fork();
    check(orphan >= 0, "orphan fork");
    if(orphan == 0){
      close(reports[1]);
      char token;
      check(read(gate[0], &token, 1) == 0, "orphan gate EOF");
      exit(0);
    }
    check(write(reports[1], &orphan, sizeof(orphan)) == sizeof(orphan), "orphan PID");
    exit(0);
  }
  close(gate[0]);
  close(reports[1]);
  int orphan;
  check(read(reports[0], &orphan, sizeof(orphan)) == sizeof(orphan), "read orphan PID");
  reap(child);
  index = await_state(orphan, SLEEPING);
  check(sample.procs[index].ppid == init_pid, "orphan not reparented to init");
  close(gate[1]);
  close(reports[0]);
  await_state(orphan, UNUSED);
  printf("P5 PASS: orphan reparented to discovered init PID\n");

  before = self();
  int start = uptime();
  volatile uint work = 0;
  while(uptime()-start < 3)
    work++;
  struct report after = self();
  check(after.pid == before.pid && after.count > before.count, "CPU dispatch not counted");
  before = after;
  sleep(2);
  after = self();
  check(after.count > before.count, "resume after sleep not counted");
  printf("P6 PASS: counter increases after timer preemption and sleep (%u iterations)\n", work);
  printf("  pid=%d count before sleep=%ld after=%ld\n",
         after.pid, before.count, after.count);

  check(pipe(reports) == 0, "exec pipe");
  child = fork();
  check(child >= 0, "exec fork");
  if(child == 0){
    close(reports[0]);
    for(int round = 0; round < 8; round++)
      sleep(1);
    send_report(reports[1]);
    char descriptor[16];
    number(descriptor, reports[1]);
    char *arguments[] = {"proctest", "exec", descriptor, 0};
    exec("proctest", arguments);
    check(0, "exec failed");
  }
  close(reports[1]);
  before = receive_report(reports[0]);
  after = receive_report(reports[0]);
  check(before.pid == child && after.pid == child && before.slot == after.slot,
        "exec changed process identity");
  check(after.count >= before.count, "exec reset counter");
  close(reports[0]);
  reap(child);
  printf("P7 PASS: exec preserves PID, slot, counter, pipe FD\n");

  struct report previous = {0};
  int reused = 0;
  for(int round = 0; round < 8; round++){
    check(pipe(reports) == 0, "reuse pipe");
    child = fork();
    check(child >= 0, "reuse fork");
    if(child == 0){
      close(reports[0]);
      send_report(reports[1]);
      for(int pause = 0; pause < 8; pause++)
        sleep(1);
      send_report(reports[1]);
      exit(0);
    }
    close(reports[1]);
    fresh = receive_report(reports[0]);
    after = receive_report(reports[0]);
    check(after.count > fresh.count, "child counter did not age");
    if(round > 0 && fresh.slot == previous.slot){
      check(fresh.count < previous.count, "reused slot retained old count");
      check(fresh.pid != previous.pid, "reused slot retained old PID");
      reused++;
    }
    previous = after;
    close(reports[0]);
    reap(child);
  }
  check(reused > 0, "slot reuse not exercised");
  printf("P8 PASS: reused slots reset counter and PID\n");
  printf("  verified slot reuse %d times\n", reused);

  for(int worker = 0; worker < 3; worker++){
    child = fork();
    check(child >= 0, "stress fork");
    if(child == 0){
      for(int round = 0; round < 12; round++){
        int nested = fork();
        check(nested >= 0, "nested stress fork");
        if(nested == 0){
          self();
          exit(0);
        }
        snapshot();
        reap(nested);
      }
      exit(0);
    }
  }
  for(int round = 0; round < 100; round++)
    snapshot();
  for(int worker = 0; worker < 3; worker++){
    int status;
    check(wait(&status) > 0 && status == 0, "stress worker failed");
  }
  snapshot();
  check(sample.nproc == baseline, "stress leaked process slots");
  printf("P9 PASS: concurrent fork, snapshot, exit, wait\n");
  printf("LAB1 PROCESS PASS\n");
  exit(0);
}
