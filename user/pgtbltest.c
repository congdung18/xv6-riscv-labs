#include "kernel/types.h"
#include "kernel/riscv.h"
#include "kernel/sysinfo.h"
#include "user/user.h"

static struct sysinfo info;

static void
check(int condition, char *message)
{
  if(!condition){
    printf("pgtbltest FAIL: %s\n", message);
    exit(1);
  }
}

static uint64
freemem(void)
{
  check(sysinfo(&info) == 0, "sysinfo");
  check(info.version == SYSINFO_VERSION && info.size == sizeof(info), "sysinfo ABI");
  check(info.freemem % PGSIZE == 0, "free memory page alignment");
  return info.freemem;
}

static void
freemem_test(void)
{
  uint64 before = freemem();
  char *memory = sbrk(4 * PGSIZE);
  check(memory != (char *)-1, "sbrk allocation");
  uint64 allocated = freemem();
  check(allocated <= before && before - allocated >= 4 * PGSIZE,
        "allocation reduces free bytes");
  check(sbrk(-4 * PGSIZE) != (char *)-1, "sbrk release");
  check(freemem() == allocated + 4 * PGSIZE, "release restores physical pages");
  printf("freemem_test: OK\n");
}

static void
pgaccess_test(void)
{
  // Same 32-page access pattern as the MIT 2023 pgtbl test.
  char *buffer = malloc(32 * PGSIZE);
  uint mask;
  check(buffer != 0, "malloc");
  check(pgaccess(buffer, 32, &mask) == 0, "initial pgaccess");
  buffer[PGSIZE] += 1;
  buffer[2 * PGSIZE] += 1;
  buffer[30 * PGSIZE] += 1;
  check(pgaccess(buffer, 32, &mask) == 0, "pgaccess");
  check(mask == ((1U << 1) | (1U << 2) | (1U << 30)), "access mask");
  check(pgaccess(buffer, 32, &mask) == 0 && mask == 0, "access bits cleared");
  free(buffer);
  printf("pgaccess_test: OK\n");
}

int
main(void)
{
  freemem_test();
  pgaccess_test();
  printf("pgtbltest: all tests succeeded\n");
  exit(0);
}
