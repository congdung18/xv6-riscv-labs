#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/memlayout.h"
#include "kernel/sysinfo.h"
#include "user/user.h"

static struct sysinfo info;
static uchar pages[32 * PGSIZE] __attribute__((aligned(PGSIZE)));
static volatile uint sink;

static void
check(int condition, char *message)
{
  if(!condition){
    printf("memorytest FAIL: %s\n", message);
    exit(1);
  }
}

static uint64
freebytes(void)
{
  int result = -1;
  for(int attempt = 0; attempt < 100 && result < 0; attempt++){
    result = sysinfo(&info);
    if(result < 0)
      sleep(1);
  }
  check(result == 0 && info.version == 2 && info.size == sizeof(info), "sysinfo ABI v2");
  check(info.freemem % PGSIZE == 0 && info.freemem < PHYSTOP - KERNBASE,
        "free bytes range");
  return info.freemem;
}

static void
access_bits(void)
{
  volatile uchar *memory = pages;
  uint mask;
  check(pgaccess(pages, 32, &mask) == 0, "clear initial bits");
  sink = memory[0];
  sink = memory[31 * PGSIZE];
  check(pgaccess(pages, 32, &mask) == 0 && mask == ((1U << 31) | 1U),
        "read detection and bits 0/31");
  check(pgaccess(pages, 32, &mask) == 0 && mask == 0, "clear after reads");
  memory[7 * PGSIZE] = 9;
  check(pgaccess(pages + 123, 32, &mask) == 0 && mask == (1U << 7),
        "write detection and unaligned base");

  uchar output[6];
  memset(output, 0xa5, sizeof(output));
  check(pgaccess(pages, 1, output + 1) == 0 && output[0] == 0xa5 && output[5] == 0xa5,
        "exact four-byte unaligned output");
  uint value;
  memmove(&value, output + 1, sizeof(value));
  check(value == 0, "zero mask encoding");
  printf("M1 PASS: reads, writes, reset, bits 0/31 and unaligned buffers\n");
}

static void
bad_arguments(void)
{
  uint mask = 0x12345678;
  check(pgaccess(pages, 0, &mask) == -1 && mask == 0x12345678, "zero pages");
  check(pgaccess(pages, -1, &mask) == -1, "negative count");
  check(pgaccess(pages, 33, &mask) == -1, "too many pages");
  check(pgaccess(pages, 0x7fffffff, &mask) == -1, "large count");
  check(pgaccess((void *)~0UL, 1, &mask) == -1, "overflow address");
  check(pgaccess((void *)MAXVA, 1, &mask) == -1, "MAXVA");
  check(pgaccess((void *)(MAXVA - PGSIZE), 32, &mask) == -1, "range past MAXVA");
  check(pgaccess((void *)TRAMPOLINE, 1, &mask) == -1, "supervisor trampoline");
  check(pgaccess((void *)TRAPFRAME, 1, &mask) == -1, "supervisor trapframe");
  uint64 guard = PGROUNDDOWN((uint64)&mask) - PGSIZE;
  check(pgaccess((void *)guard, 1, &mask) == -1, "stack guard source");
  check(pgaccess(pages, 1, (void *)guard) == -1, "stack guard destination");

  volatile uchar *memory = pages;
  check(pgaccess(pages, 1, &mask) == 0, "reset before copyout error");
  memory[0] = 1;
  check(pgaccess(pages, 1, (void *)~0UL) == -1, "bad output pointer");
  check(pgaccess(pages, 1, 0) == -1, "null read-only destination");
  check(pgaccess(pages, 1, (void *)TRAPFRAME) == -1, "supervisor destination");
  check(pgaccess(pages, 1, &mask) == 0 && mask == 1, "copyout errors retain A");
  printf("M2 PASS: counts, overflow, unmapped/supervisor/guard and output validation\n");
}

static void
boundaries(void)
{
  uint mask;
  char *memory = sbrk(PGSIZE);
  check(memory != (char *)-1 && (uint64)memory % PGSIZE == 0, "aligned heap");
  check(pgaccess(memory, 1, &mask) == 0, "clear heap");
  *(volatile char *)memory = 1;
  mask = 0x12345678;
  check(pgaccess(memory, 2, &mask) == -1 && mask == 0x12345678,
        "unmapped later page leaves output alone");
  check(pgaccess(memory, 1, &mask) == 0 && mask == 1, "range error retains A");
  *(volatile char *)memory = 2;
  check(pgaccess(memory, 1, memory + PGSIZE - 2) == -1, "partial copyout error");
  check(pgaccess(memory, 1, &mask) == 0 && mask == 1, "partial copyout retains A");
  check(sbrk(-PGSIZE) != (char *)-1, "free heap");
  check(pgaccess(memory, 1, &mask) == -1, "freed page rejected");

  memory = sbrk(2 * PGSIZE);
  check(memory != (char *)-1, "multipage output allocation");
  check(pgaccess(pages, 1, &mask) == 0, "clear static page");
  pages[0] = 3;
  check(pgaccess(pages, 1, memory + PGSIZE - 2) == 0, "cross-page copyout");
  memmove(&mask, memory + PGSIZE - 2, sizeof(mask));
  check(mask == 1, "cross-page output value");
  check(sbrk(-2 * PGSIZE) != (char *)-1, "multipage cleanup");
  check(pgaccess((void *)boundaries, 1, &mask) == 0, "read-only text is scannable");
  printf("M3 PASS: range errors preserve A, partial/cross-page copyout and text\n");
}

static void
isolation(void)
{
  int gate[2], report[2];
  uint mask;
  check(pipe(gate) == 0 && pipe(report) == 0, "isolation pipes");
  int child = fork();
  check(child >= 0, "isolation fork");
  if(child == 0){
    close(gate[1]);
    close(report[0]);
    check(pgaccess(pages, 32, &mask) == 0, "child clear");
    check(write(report[1], "x", 1) == 1, "child ready");
    char token;
    check(read(gate[0], &token, 1) == 1, "child wait");
    check(pgaccess(pages, 32, &mask) == 0 && mask == 0, "parent access invisible");
    pages[3 * PGSIZE] = 1;
    check(pgaccess(pages, 32, &mask) == 0 && mask == (1U << 3), "child local access");
    check(write(report[1], "x", 1) == 1, "child done");
    exit(0);
  }
  close(gate[0]);
  close(report[1]);
  char token;
  check(read(report[0], &token, 1) == 1, "wait child clear");
  check(pgaccess(pages, 32, &mask) == 0, "parent clear");
  pages[4 * PGSIZE] = 1;
  check(write(gate[1], "x", 1) == 1, "release child");
  check(read(report[0], &token, 1) == 1, "wait child access");
  check(pgaccess(pages, 32, &mask) == 0 && mask == (1U << 4), "child access invisible");
  int status;
  check(wait(&status) == child && status == 0, "child isolation status");
  close(gate[1]);
  close(report[0]);
  printf("M4 PASS: independent access bits across fork\n");
}

static void
memory_lifecycle(void)
{
  int gate[2], report[2];
  check(pipe(gate) == 0 && pipe(report) == 0, "memory pipes");
  uint64 baseline = freebytes();
  int child = fork();
  check(child >= 0, "memory fork");
  if(child == 0){
    check(sbrk(16 * PGSIZE) != (char *)-1, "child heap");
    check(write(report[1], "x", 1) == 1, "allocated report");
    char token;
    check(read(gate[0], &token, 1) == 1, "wait parent snapshot");
    exit(0);
  }
  char token;
  check(read(report[0], &token, 1) == 1, "child allocation ready");
  uint64 live = freebytes();
  check(live < baseline && baseline - live >= 16 * PGSIZE, "fork consumes memory");
  check(write(gate[1], "x", 1) == 1, "release memory child");
  int status;
  check(wait(&status) == child && status == 0, "reap memory child");
  check(freebytes() == baseline, "wait restores all child pages");
  close(gate[0]);
  close(gate[1]);
  close(report[0]);
  close(report[1]);

  for(int worker = 0; worker < 3; worker++){
    child = fork();
    check(child >= 0, "concurrent fork");
    if(child == 0){
      for(int round = 0; round < 20; round++){
        char *memory = sbrk(2 * PGSIZE);
        uint mask;
        check(memory != (char *)-1, "concurrent allocation");
        check(pgaccess(memory, 2, &mask) == 0, "concurrent clear");
        memory[PGSIZE] = 1;
        check(pgaccess(memory, 2, &mask) == 0 && mask == 2, "concurrent mask");
        freebytes();
        check(sbrk(-2 * PGSIZE) != (char *)-1, "concurrent release");
      }
      exit(0);
    }
  }
  for(int worker = 0; worker < 3; worker++)
    check(wait(&status) > 0 && status == 0, "concurrent worker status");
  printf("M5 PASS: free-memory fork/wait lifecycle and concurrent allocation/scanning\n");
}

static void
exec_errors(void)
{
  char *args[] = {"echo", "unexpected", 0};
  check(execprint("missing-lab2", args) == -1, "missing executable");
  check(execprint("README", args) == -1, "invalid ELF");
  check(execprint((void *)~0UL, args) == -1, "bad executable path");
  check(execprint("echo", (void *)~0UL) == -1, "bad argument vector");
  char *invalid[] = {(void *)~0UL, 0};
  check(execprint("echo", invalid) == -1, "bad argument string");
  printf("M6 PASS: execprint failure paths return to the original image\n");
}

static void
exec_nomem(void)
{
  uint64 baseline = freebytes();
  for(int available = 0; available < 3; available++){
    int child = fork();
    check(child >= 0, "OOM fork");
    if(child == 0){
      while(sbrk(PGSIZE) != (char *)-1)
        ;
      if(available > 0)
        check(sbrk(-available * PGSIZE) != (char *)-1, "OOM release");
      char *args[] = {"echo", "unexpected", 0};
      check(execprint("echo", args) == -1, "execprint allocation failure");
      exit(0);
    }
    int status;
    check(wait(&status) == child && status == 0, "OOM child survives");
    check(freebytes() == baseline, "OOM cleanup restores pages");
  }
  printf("M7 PASS: execprint out-of-memory rollback without leaked pages\n");
}

int
main(void)
{
  access_bits();
  bad_arguments();
  boundaries();
  isolation();
  memory_lifecycle();
  exec_errors();
  exec_nomem();
  printf("LAB2 MEMORY PASS\n");
  exit(0);
}
