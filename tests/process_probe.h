#include "kernel/procinfo.h"

struct process_probe {
  uint64 epoch;
  int nproc;
  int slots[NPROC];
  struct sysinfo_proc procs[NPROC];
};

int procprobe(struct process_probe*, int);
