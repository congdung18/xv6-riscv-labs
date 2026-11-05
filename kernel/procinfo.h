#ifndef XV6_PROCINFO_H
#define XV6_PROCINFO_H

#include "param.h"

enum procstate { UNUSED, USED, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };

struct sysinfo_fd {
  int fd;
  int file_id;
};

struct sysinfo_proc {
  int pid;
  int state;
  int ppid;
  uint64 sched_count;
  int nfd;
  struct sysinfo_fd fds[NOFILE];
};

#endif
