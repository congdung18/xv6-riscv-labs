#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

//
// Tests F1-F13 for Person B (File, File Descriptors, and Sharing Semantics)
//

#define ASSERT(cond, msg) \
  do { \
    if (!(cond)) { \
      printf("FAIL: %s (line %d)\n", msg, __LINE__); \
      exit(1); \
    } \
  } while(0)

// Helper: create a test file with given content
void
create_test_file(const char *name, const char *content, int len)
{
  int fd = open(name, O_CREATE | O_WRONLY | O_TRUNC);
  ASSERT(fd >= 0, "create_test_file: open failed");
  int w = write(fd, content, len);
  ASSERT(w == len, "create_test_file: write failed");
  close(fd);
}

// F1: Open an existing file and close it
void
test_f1(void)
{
  printf("[TEST F1] Open existing file and close... ");
  create_test_file("f1.txt", "hello", 5);

  int fd = open("f1.txt", O_RDONLY);
  ASSERT(fd >= 0, "open f1.txt");
  char buf[6] = {0};
  int r = read(fd, buf, 5);
  ASSERT(r == 5, "read 5 bytes");
  ASSERT(strcmp(buf, "hello") == 0, "content matches hello");
  int c = close(fd);
  ASSERT(c == 0, "close fd");

  unlink("f1.txt");
  printf("PASS\n");
}

// F2: Open same path twice -> independent file objects and offsets
void
test_f2(void)
{
  printf("[TEST F2] Open same path twice (independent offsets)... ");
  create_test_file("f2.txt", "abcdef", 6);

  int fd1 = open("f2.txt", O_RDONLY);
  int fd2 = open("f2.txt", O_RDONLY);
  ASSERT(fd1 >= 0 && fd2 >= 0, "open both fds");
  ASSERT(fd1 != fd2, "distinct fds");

  char b1[3] = {0};
  char b2[3] = {0};

  read(fd1, b1, 2); // fd1 reads "ab", off1 = 2
  read(fd2, b2, 2); // fd2 reads "ab", off2 = 2 (independent offset!)

  ASSERT(strcmp(b1, "ab") == 0, "fd1 read ab");
  ASSERT(strcmp(b2, "ab") == 0, "fd2 independently read ab");

  close(fd1);
  close(fd2);
  unlink("f2.txt");
  printf("PASS\n");
}

// F3: Open R and W on same path -> mode enforcement
void
test_f3(void)
{
  printf("[TEST F3] Open R and W on same path (mode enforcement)... ");
  create_test_file("f3.txt", "abcdef", 6);

  int rfd = open("f3.txt", O_RDONLY);
  int wfd = open("f3.txt", O_WRONLY);
  ASSERT(rfd >= 0 && wfd >= 0, "open rfd and wfd");

  // Read from rfd must succeed, write to rfd must fail
  char buf[3] = {0};
  ASSERT(read(rfd, buf, 2) == 2, "read from rfd succeeds");
  ASSERT(write(rfd, "ZZ", 2) < 0, "write to rfd must fail");

  // Write to wfd must succeed, read from wfd must fail
  ASSERT(write(wfd, "XY", 2) == 2, "write to wfd succeeds");
  ASSERT(read(wfd, buf, 2) < 0, "read from wfd must fail");

  close(rfd);
  close(wfd);
  unlink("f3.txt");
  printf("PASS\n");
}

// F4 & F5: Dup an FD -> shared offset and ordered reads
void
test_f4_f5(void)
{
  printf("[TEST F4-F5] Dup and shared offset reading... ");
  create_test_file("f4.txt", "abcdef", 6);

  int fd1 = open("f4.txt", O_RDONLY);
  ASSERT(fd1 >= 0, "open f4.txt");

  int fd2 = dup(fd1);
  ASSERT(fd2 >= 0, "dup fd1");
  ASSERT(fd1 != fd2, "dup returns distinct fd");

  char b1[3] = {0};
  char b2[3] = {0};

  read(fd1, b1, 2); // reads "ab", off = 2
  read(fd2, b2, 2); // reads "cd" because off is shared!

  ASSERT(strcmp(b1, "ab") == 0, "fd1 reads ab");
  ASSERT(strcmp(b2, "cd") == 0, "fd2 reads cd via shared offset");

  close(fd1);
  // fd2 should still be able to read remaining "ef"
  char b3[3] = {0};
  ASSERT(read(fd2, b3, 2) == 2, "fd2 reads ef after fd1 closed");
  ASSERT(strcmp(b3, "ef") == 0, "fd2 read matches ef");

  close(fd2);
  unlink("f4.txt");
  printf("PASS\n");
}

// F6 & F7: Fork with open file -> shared offset, close in child does not affect parent
void
test_f6_f7(void)
{
  printf("[TEST F6-F7] Fork inheritance and close isolation... ");
  create_test_file("f6.txt", "abcdef", 6);

  int fd = open("f6.txt", O_RDONLY);
  ASSERT(fd >= 0, "open f6.txt");

  char buf[3] = {0};
  ASSERT(read(fd, buf, 2) == 2, "parent reads ab");
  ASSERT(strcmp(buf, "ab") == 0, "parent read ab");

  int sync_pipe[2];
  ASSERT(pipe(sync_pipe) == 0, "pipe created");

  int pid = fork();
  ASSERT(pid >= 0, "fork succeeded");

  if(pid == 0){
    // Child process
    close(sync_pipe[1]);
    char token;
    read(sync_pipe[0], &token, 1); // wait for parent
    close(sync_pipe[0]);

    char cbuf[3] = {0};
    int r = read(fd, cbuf, 2); // should read "cd"
    ASSERT(r == 2, "child read 2 bytes");
    ASSERT(strcmp(cbuf, "cd") == 0, "child read cd via inherited offset");

    close(fd); // child closes its descriptor
    exit(0);
  }

  // Parent process
  close(sync_pipe[0]);
  write(sync_pipe[1], "X", 1); // unblock child
  close(sync_pipe[1]);

  wait(0); // wait for child to complete

  // Parent reads next 2 bytes: should be "ef"
  char pbuf[3] = {0};
  int r = read(fd, pbuf, 2);
  ASSERT(r == 2, "parent reads 2 bytes after child exit");
  ASSERT(strcmp(pbuf, "ef") == 0, "parent read ef");

  close(fd);
  unlink("f6.txt");
  printf("PASS\n");
}

// F9: Pipe semantics and endpoint isolation
void
test_f9(void)
{
  printf("[TEST F9] Pipe communication and close semantics... ");
  int p[2];
  ASSERT(pipe(p) == 0, "pipe allocation");

  int pid = fork();
  ASSERT(pid >= 0, "fork");

  if(pid == 0){
    close(p[0]); // close read end
    write(p[1], "ping", 4);
    close(p[1]);
    exit(0);
  }

  close(p[1]); // close write end
  char buf[5] = {0};
  int r = read(p[0], buf, 4);
  ASSERT(r == 4, "read from pipe");
  ASSERT(strcmp(buf, "ping") == 0, "received ping");
  // Next read on closed pipe must return 0 (EOF)
  ASSERT(read(p[0], buf, 1) == 0, "EOF on closed pipe");
  close(p[0]);
  wait(0);
  printf("PASS\n");
}

// F10: NOFILE resource limit exhaust and recovery
void
test_f10(void)
{
  printf("[TEST F10] NOFILE limit exhaustion and recovery... ");
  int fds[20];
  int count = 0;

  // xv6 proc has NOFILE = 16 descriptors (0, 1, 2 already used for stdio)
  // We open files until open() returns -1
  create_test_file("f10.txt", "data", 4);
  for(int i = 0; i < 20; i++){
    int fd = open("f10.txt", O_RDONLY);
    if(fd < 0)
      break;
    fds[count++] = fd;
  }

  // Must have exhausted before 20 (typically 13 files opened, totaling 16 with stdio)
  ASSERT(count <= 16, "exhausted NOFILE");
  int failed_fd = open("f10.txt", O_RDONLY);
  ASSERT(failed_fd < 0, "open beyond NOFILE must fail with -1");

  // Clean up all opened descriptors
  for(int i = 0; i < count; i++){
    close(fds[i]);
  }

  // Verify that slots are recovered and open succeeds again
  int recovered_fd = open("f10.txt", O_RDONLY);
  ASSERT(recovered_fd >= 0, "open after recovery succeeds");
  close(recovered_fd);

  unlink("f10.txt");
  printf("PASS\n");
}

// F12: O_TRUNC effect on open file
void
test_f12(void)
{
  printf("[TEST F12] O_TRUNC on active file... ");
  create_test_file("f12.txt", "1234567890", 10);

  int fd_read = open("f12.txt", O_RDONLY);
  ASSERT(fd_read >= 0, "open fd_read");

  // Another open with O_TRUNC
  int fd_trunc = open("f12.txt", O_WRONLY | O_TRUNC);
  ASSERT(fd_trunc >= 0, "open fd_trunc");
  write(fd_trunc, "NEW", 3);
  close(fd_trunc);

  // fd_read now observes truncated/new file length
  char buf[10] = {0};
  int r = read(fd_read, buf, 10);
  ASSERT(r == 3, "read truncated content length");
  ASSERT(strcmp(buf, "NEW") == 0, "content matches NEW");

  close(fd_read);
  unlink("f12.txt");
  printf("PASS\n");
}

// F13: Unlink open file and verify read/close still works
void
test_f13(void)
{
  printf("[TEST F13] Unlink open file and verify continued access... ");
  create_test_file("f13.txt", "persist", 7);

  int fd = open("f13.txt", O_RDONLY);
  ASSERT(fd >= 0, "open f13.txt");

  // Unlink file while open
  ASSERT(unlink("f13.txt") == 0, "unlink succeeds");

  // Open should now fail for new callers
  ASSERT(open("f13.txt", O_RDONLY) < 0, "new open fails on unlinked path");

  // But existing open file descriptor must still be readable!
  char buf[8] = {0};
  int r = read(fd, buf, 7);
  ASSERT(r == 7, "existing fd can still read");
  ASSERT(strcmp(buf, "persist") == 0, "content intact");

  close(fd); // inode finally freed here
  printf("PASS\n");
}

int
main(int argc, char *argv[])
{
  printf("=== Person B (Nguyen Cong Dung - 24120043) File Tests Start ===\n");
  test_f1();
  test_f2();
  test_f3();
  test_f4_f5();
  test_f6_f7();
  test_f9();
  test_f10();
  test_f12();
  test_f13();
  printf("=== All Person B File Tests PASSED ===\n");
  exit(0);
}
