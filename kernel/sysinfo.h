#ifndef _SYSINFO_H_
#define _SYSINFO_H_

#include "param.h"

//
// Lab 1 Sysinfo ABI Contract
// Unified data contract between Person A (Proc), Person B (File/FD), and Person C (Integration/Syscall)
//

// File types for sysinfo ABI (matches kernel/file.h enum without exporting kernel pointers)
#define SYSINFO_TYPE_NONE   0
#define SYSINFO_TYPE_PIPE   1
#define SYSINFO_TYPE_INODE  2
#define SYSINFO_TYPE_DEVICE 3

// Process states for sysinfo ABI
#define SYSINFO_PROC_UNUSED   0
#define SYSINFO_PROC_USED     1
#define SYSINFO_PROC_SLEEPING 2
#define SYSINFO_PROC_RUNNABLE 3
#define SYSINFO_PROC_RUNNING  4
#define SYSINFO_PROC_ZOMBIE   5

// Represents an open file descriptor in a process
struct sysinfo_fd {
  int fd;                         // Local file descriptor number (0 .. NOFILE-1)
  int file_id;                    // Internal file table slot ID (0 .. NFILE-1)
};

// Represents an active open-file object in ftable
struct sysinfo_file {
  int file_id;                    // Slot index in ftable.file[] (0 .. NFILE-1)
  int type;                       // SYSINFO_TYPE_PIPE, SYSINFO_TYPE_INODE, SYSINFO_TYPE_DEVICE
  char readable;                  // 1 if opened with read permission, 0 otherwise
  char writable;                  // 1 if opened with write permission, 0 otherwise
  int ref;                        // Global reference count in ftable
  int nusers;                     // Number of distinct processes referring to this file
  int user_pids[NPROC];           // Deduplicated list of process IDs holding this file
};

// Represents an active process
struct sysinfo_proc {
  int pid;                        // Process ID
  int state;                      // SYSINFO_PROC_*
  int ppid;                       // Parent Process ID (0 for init / no parent)
  uint64 sched_count;             // Dispatch counter (incremented on each scheduler selection)
  int nfd;                        // Number of open file descriptors in fds[]
  struct sysinfo_fd fds[NOFILE];  // Open descriptors and their corresponding file_id
};

// Top-level snapshot returned to user space via sys_sysinfo
struct sysinfo {
  int version;                    // ABI version = 1
  int nfile;                      // Number of valid active entries in files[]
  int nproc;                      // Number of valid active entries in procs[]
  struct sysinfo_file files[NFILE];
  struct sysinfo_proc procs[NPROC];
};

#endif // _SYSINFO_H_
