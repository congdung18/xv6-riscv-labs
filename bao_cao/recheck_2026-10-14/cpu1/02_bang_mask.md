| bit n | mask = 1<<n | syscall | số dòng log | tên thấy trong log |
|---|---|---|---|---|
| 1 | 2 | fork | 1 | fork |
| 2 | 4 | exit | 0 | (không có) |
| 3 | 8 | wait | 1 | wait |
| 4 | 16 | pipe | 1 | pipe |
| 5 | 32 | read | 1 | read |
| 6 | 64 | kill | 1 | kill |
| 7 | 128 | exec | 2 | exec |
| 8 | 256 | fstat | 1 | fstat |
| 9 | 512 | chdir | 2 | chdir |
| 10 | 1024 | dup | 1 | dup |
| 11 | 2048 | getpid | 1 | getpid |
| 12 | 4096 | sbrk | 1 | sbrk |
| 13 | 8192 | sleep | 1 | sleep |
| 14 | 16384 | uptime | 1 | uptime |
| 15 | 32768 | open | 1 | open |
| 16 | 65536 | write | 1 | write |
| 17 | 131072 | mknod | 1 | mknod |
| 18 | 262144 | unlink | 3 | unlink |
| 19 | 524288 | link | 1 | link |
| 20 | 1048576 | mkdir | 1 | mkdir |
| 21 | 2097152 | close | 3 | close |
| 22 | 4194304 | trace | 1 | trace |
