// user/p3test.c -- kiểm thử phần việc của Người 3 (Lab 0, trace)
//
// Cách dùng trong shell xv6:
//   p3test args      : argint (nhận số nguyên) và thay thế mask trong cùng tiến trình
//   p3test ptr       : con trỏ xấu -> copyin/copyout/copyinstr/fetchaddr
//   p3test ret       : giá trị trả về -1 / 0 / dương (chạy dưới `trace MASK p3test ret`)
//   p3test seq       : gọi mỗi syscall ít nhất một lần (chạy dưới `trace MASK p3test seq`)
//   p3test inh       : cách ly + kế thừa (fork / exec / pipe)
//   p3test sys99     : số hiệu syscall không hợp lệ
//
// Dòng do chương trình này in bắt đầu bằng "PASS", "FAIL", "INFO" hoặc "A:".."G:".
// Dòng do kernel in có dạng "PID: syscall TÊN -> GIÁ_TRỊ".

#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/param.h"
#include "kernel/syscall.h"
#include "user/user.h"

#define PG 4096UL
#define BAD ((uint64)0xFFFFFFFFFFFFFFFFUL)   // lớn hơn MAXVA = 1<<38

static int fails;

static void
check(char *name, int ok)
{
  if(ok)
    printf("PASS %s\n", name);
  else {
    printf("FAIL %s\n", name);
    fails++;
  }
}

// Gọi thẳng ecall để tự đặt a0 (kể cả 64 bit) và a7.
static long
rawsys(long num, long a0, long a1)
{
  register long x0 asm("a0") = a0;
  register long x1 asm("a1") = a1;
  register long x7 asm("a7") = num;
  asm volatile("ecall" : "+r"(x0) : "r"(x1), "r"(x7) : "memory");
  return x0;
}

// ---------------------------------------------------------------- args
static void
test_args(void)
{
  long r;

  // 1. trace trả 0 khi thành công.
  check("trace(0) tra ve 0", trace(0) == 0);

  // 2. argint chỉ lấy 32 bit thấp của a0: phần cao 0xFFFFFFFF bị bỏ.
  //    Mask thật = 1<<SYS_getpid = 2048 -> chỉ getpid được in.
  printf("A1: raw a0 = 0xFFFFFFFF00000800 (chi bit %d o 32 bit thap)\n", SYS_getpid);
  r = rawsys(SYS_trace, (long)0xFFFFFFFF00000800UL, 0);
  check("rawsys trace tra ve 0", r == 0);
  getpid();      // KỲ VỌNG: có dòng "getpid"
  uptime();      // KỲ VỌNG: KHÔNG có dòng "uptime"
  printf("A1: done\n");

  // 3. Mỗi lần gọi THAY mask, không cộng dồn.
  trace(1 << SYS_getpid);
  printf("A2: mask=getpid\n");
  getpid();      // có
  uptime();      // không
  trace(1 << SYS_uptime);
  printf("A2: mask=uptime (thay the)\n");
  getpid();      // không
  uptime();      // có
  trace(0);      // lời gọi tắt trace: KHÔNG in "trace"
  printf("A2: mask=0\n");
  getpid();      // không
  uptime();      // không

  // 4. trace(1<<22) tự in chính nó.
  trace(1 << SYS_trace);   // có: mask MỚI bật bit 22 nên chính lời gọi này được in
  printf("A3: mask=trace\n");
  trace(1 << SYS_trace);   // có: "trace -> 0"
  trace(0);                // KHÔNG: mask MỚI = 0, lời gọi tắt trace không tự in
  printf("A3: done\n");

  // 5. trace(-1): int âm -> a0 = 0xFFFF...F -> argint = -1 -> mọi bit bật.
  printf("A4: trace(-1)\n");
  trace(-1);     // có "trace -> 0" (bit 22 bật)
  getpid();      // có
  trace(0);
  printf("A4: done\n");
}

// ---------------------------------------------------------------- ptr
static void
test_ptr(void)
{
  struct stat st;
  int fd, wfd, fdnum, r;
  uint64 cur, top;
  int p[2];

  fd = open("README", O_RDONLY);
  wfd = open("p3tmp", O_CREATE | O_RDWR);
  if(fd < 0 || wfd < 0){
    printf("FAIL setup open\n");
    exit(1);
  }

  // ---- fstat: copyout ghi struct stat (24 byte) ra địa chỉ user ----
  check("fstat(fd, &st) hop le -> 0", fstat(fd, &st) == 0 && st.type == T_FILE && st.size > 0);
  printf("INFO sizeof(struct stat)=%d, README size=%d\n", (int)sizeof(st), (int)st.size);

  check("fstat(fd, 0) -> -1 (trang text user khong co PTE_W)",
        fstat(fd, (struct stat*)0) == -1);
  check("fstat(fd, 0xFFFF..F) -> -1 (>= MAXVA)",
        fstat(fd, (struct stat*)BAD) == -1);
  check("fstat(99, &st) -> -1 (fd sai, khong cham den con tro)",
        fstat(99, &st) == -1);

  // Đặt p->sz về ranh giới trang: top = địa chỉ ngay sau trang heap cuối.
  cur = (uint64)sbrk(0);
  if(cur % PG)
    sbrk(PG - cur % PG);
  top = (uint64)sbrk(0);
  printf("INFO sz canh trang = 0x%lx\n", top);

  check("fstat(fd, sz) -> -1 (trang chua map)", fstat(fd, (struct stat*)top) == -1);

  // Thêm 1 trang rồi trỏ 8 byte trước hết trang: struct stat vắt qua trang chưa map.
  sbrk(PG);
  {
    uint64 a = top + PG - 8;
    memset((void*)(top + PG - 8), 0xAA, 8);
    r = fstat(fd, (struct stat*)a);
    check("fstat vat qua cuoi vung map -> -1", r == -1);
    int changed = 0;
    for(int i = 0; i < 8; i++)
      if(((unsigned char*)a)[i] != 0xAA)
        changed++;
    printf("INFO copyout khong nguyen tu: %d/8 byte dau da bi ghi truoc khi that bai\n", changed);
  }

  // Bảo vệ trang đệm (guard page) dưới stack: PTE_U bị xoá.
  {
    char local;
    uint64 guard = ((uint64)&local & ~(PG - 1)) - PG;
    check("fstat(fd, guard page duoi stack) -> -1", fstat(fd, (struct stat*)guard) == -1);
    r = write(wfd, (void*)guard, 4);
    printf("INFO write(file, guard, 4) = %d\n", r);
    check("write(file, guard page) -> -1 (copyin that bai)", r == -1);
  }

  // Trampoline và trapframe được ánh xạ trong page table user nhưng KHÔNG có PTE_U.
  {
    uint64 maxva = 1UL << 38;
    uint64 trampoline = maxva - PG;
    uint64 trapframe = trampoline - PG;
    check("fstat(fd, TRAPFRAME) -> -1 (co PTE_W nhung khong co PTE_U)",
          fstat(fd, (struct stat*)trapframe) == -1);
    check("write(file, TRAMPOLINE, 4) -> -1 (copyin: khong co PTE_U)",
          write(wfd, (void*)trampoline, 4) == -1);
    check("read(fd, TRAMPOLINE, 4) -> -1 (copyout: trang chi-doc, khong U)",
          read(fd, (void*)trampoline, 4) == -1);
  }

  // ---- read / write ----
  r = read(fd, (void*)0, 100);
  printf("INFO read(fd, 0, 100) = %d\n", r);
  check("read vao dia chi chi-doc -> -1", r == -1);
  r = read(fd, (void*)BAD, 100);
  check("read vao 0xFFFF..F -> -1", r == -1);

  r = write(wfd, (void*)BAD, 10);
  check("write(file, 0xFFFF..F, 10) -> -1", r == -1);

  pipe(p);
  r = write(p[1], (void*)BAD, 10);
  printf("INFO write(pipe, bad, 10) = %d\n", r);
  check("write(pipe, bad) -> 0 (pipewrite 'break', tra so byte da chep)", r == 0);
  close(p[0]); close(p[1]);

  r = write(1, (void*)BAD, 10);
  printf("\nINFO write(console, bad, 10) = %d\n", r);
  check("write(console, bad) -> 0 (consolewrite tra i = 0)", r == 0);

  // copyin KHÔNG kiểm tra p->sz, chỉ kiểm tra PTE (độ chi tiết theo trang).
  // Cắt sz xuống top+100 nhưng giữ nguyên trang đã map.
  sbrk(-(int)PG + 100);
  r = write(wfd, (void*)(top + 200), 4);
  printf("INFO write(file, sz+100, 4) = %d (sz = top+100, cung trang con map)\n", r);
  check("copyin vuot p->sz nhung con trong trang da map -> thanh cong (4)", r == 4);

  // ---- pipe: copyout fdarray; thất bại phải đóng 2 fd vừa cấp ----
  close(fd);                       // giải phóng 1 fd để so sánh
  fdnum = open("README", O_RDONLY);
  close(fdnum);
  r = pipe((int*)0);
  check("pipe(0) -> -1 (copyout vao text)", r == -1);
  r = pipe((int*)BAD);
  check("pipe(0xFFFF..F) -> -1", r == -1);
  check("pipe that bai khong ro ri fd", open("README", O_RDONLY) == fdnum);
  close(fdnum);

  // ---- exec: copyinstr (path), fetchaddr + copyinstr (argv) ----
  {
    char *av[2];
    av[0] = "echo"; av[1] = 0;
    check("exec(path=0xFFFF..F) -> -1 (argstr/copyinstr)", exec((char*)BAD, av) == -1);
    check("exec(argv=0xFFFF..F) -> -1 (fetchaddr)", exec("echo", (char**)BAD) == -1);

    char *av2[3];
    av2[0] = "echo"; av2[1] = (char*)BAD; av2[2] = 0;
    check("exec(argv[1]=0xFFFF..F) -> -1 (fetchstr/copyinstr)", exec("echo", av2) == -1);

    // 40 con trỏ khác NULL, không có NULL kết thúc -> vượt MAXARG(32)
    char *big[40];
    for(int i = 0; i < 40; i++) big[i] = "x";
    check("exec(40 doi so, > MAXARG=32) -> -1", exec("echo", big) == -1);

    check("exec(file khong ton tai) -> -1", exec("no_such_prog", av) == -1);
  }

  // ---- fetchaddr kiểm tra p->sz TƯỜNG MINH (khác copyin) ----
  // sz đang = top+100. argv đặt ở sz-4 = top+96: 8 byte nằm trong trang đã map
  // (toàn số 0), nên copyin một mình sẽ đọc được argv[0]=NULL (argc=0).
  {
    memset((void*)(top + 96), 0, 8);   // heap không được xoá sẵn -> tự đặt NULL
    int pid = fork();
    if(pid == 0){
      exec("p3test", (char**)(top + 96));   // nếu qua được -> main thấy argc==0 -> exit(7)
      exit(0);
    }
    int status = -1;
    wait(&status);
    check("fetchaddr tu choi addr+8 > sz du copyin se doc duoc (exec -> -1)", status == 0);
  }

  // ---- wait(addr xấu): copyout thất bại, con vẫn còn để wait tiếp ----
  {
    int pid = fork();
    if(pid == 0)
      exit(5);
    sleep(2);       // cho con thành zombie
    r = wait((int*)BAD);
    check("wait(0xFFFF..F) -> -1", r == -1);
    int st2 = -1;
    r = wait(&st2);
    check("con khong bi thu hoi khi copyout loi: wait lai -> pid con", r == pid && st2 == 5);
  }

  close(wfd);
  unlink("p3tmp");
  printf("%s ptr: %d that bai\n", fails ? "FAIL" : "PASS", fails);
}

// ---------------------------------------------------------------- sys99
static void
test_sys99(void)
{
  long r;
  r = rawsys(99, 0, 0);
  printf("INFO syscall 99 -> %d\n", (int)r);
  check("so hieu 99 -> -1", r == -1);
  r = rawsys(0, 0, 0);
  check("so hieu 0 -> -1 (num > 0 bi loai)", r == -1);
  r = rawsys(23, 0, 0);
  check("so hieu 23 (ngay sau SYS_trace) -> -1", r == -1);
}

// ---------------------------------------------------------------- ret
// Chạy dưới `trace MASK p3test ret`. Mỗi lệnh có kết quả biết trước.
static void
test_ret(void)
{
  char buf[16];
  int fd;

  open("/no/such/file", O_RDONLY);          // -1
  fd = open("README", O_RDONLY);            // 3 (fd trống đầu tiên)
  read(fd, buf, 0);                         // 0 (n = 0)
  close(99);                                // -1
  close(fd);                                // 0
  kill(9999);                               // -1
  chdir("/no/such/dir");                    // -1
  dup(99);                                  // -1
  unlink("/no/such/file");                  // -1
  read(99, buf, 4);                         // -1
  fd = open("p3empty", O_CREATE | O_RDWR);
  read(fd, buf, 4);                         // 0 (EOF, file rỗng)
  close(fd);
  unlink("p3empty");
  getpid();                                 // > 0
  sleep(0);                                 // 0
}

// ---------------------------------------------------------------- seq
// Gọi mỗi syscall (trừ exit của chính nó) ít nhất một lần.
static void
test_seq(void)
{
  char buf[32];
  int p[2], fd, pid;
  struct stat st;

  getpid();
  uptime();
  sbrk(0);
  sleep(0);
  pipe(p);
  write(p[1], "x", 1);
  read(p[0], buf, 1);
  dup(p[0]);
  close(p[0]); close(p[1]);
  fd = open("README", O_RDONLY);
  fstat(fd, &st);
  close(fd);
  mkdir("p3dir");
  chdir("p3dir");
  chdir("..");
  link("README", "p3link");
  unlink("p3link");
  unlink("p3dir");
  mknod("p3dev", 1, 1);
  unlink("p3dev");
  kill(9999);
  pid = fork();
  if(pid == 0){
    char *av[2];
    av[0] = "echo"; av[1] = 0;
    exec("echo", av);
    exit(1);
  }
  wait(0);
}

// ---------------------------------------------------------------- inh
static void
wait_pipe(int fd)
{
  char c;
  read(fd, &c, 1);
}

static void
inh_probe_mode(void)
{
  // chạy sau exec: gọi getpid, dòng log phải mang CÙNG PID với trước exec
  printf("E: sau exec, pid=%d\n", getpid());
}

static void
test_inh(void)
{
  int pid, p[2], q[2], st;
  int me = getpid();

  printf("INFO shell->p3test pid=%d\n", me);

  // A. Cách ly: chỉ con bật trace; cha KHÔNG bị ảnh hưởng.
  printf("A: begin\n");
  pid = fork();
  if(pid == 0){
    trace(1 << SYS_getpid);
    printf("A: con pid=%d goi getpid\n", getpid());   // CÓ log của con
    exit(0);
  }
  wait(0);
  printf("A: cha pid=%d goi getpid\n", getpid());     // KHÔNG log của cha
  printf("A: end\n");

  // B. Kế thừa: cha bật trace rồi fork; con tự tắt thì cha không bị tắt.
  printf("B: begin\n");
  trace(1 << SYS_getpid);
  pid = fork();
  if(pid == 0){
    printf("B: con pid=%d (ke thua mask)\n", getpid()); // CÓ log của con
    trace(0);
    printf("B: con pid=%d sau trace(0)\n", getpid());   // KHÔNG
    exit(0);
  }
  wait(0);
  printf("B: cha pid=%d van trace\n", getpid());         // CÓ log của cha
  trace(0);
  printf("B: end\n");

  // C. Sao chép giá trị, không chia sẻ: cha đổi mask sau fork, con giữ mask cũ.
  printf("C: begin\n");
  pipe(p);
  trace(1 << SYS_getpid);
  pid = fork();
  if(pid == 0){
    wait_pipe(p[0]);                    // chờ cha đổi mask
    printf("C: con pid=%d\n", getpid());   // CÓ getpid (mask cũ)
    uptime();                              // KHÔNG uptime (cha đặt cho cha, không phải con)
    exit(0);
  }
  trace(1 << SYS_uptime);               // chỉ ảnh hưởng cha
  write(p[1], "x", 1);
  wait(0);
  uptime();                               // CÓ uptime của cha
  getpid();                               // KHÔNG getpid của cha
  trace(0);
  close(p[0]); close(p[1]);
  printf("C: end\n");

  // D. Cháu: kế thừa qua hai đời fork.
  printf("D: begin\n");
  trace(1 << SYS_getpid);
  pid = fork();
  if(pid == 0){
    int pid2 = fork();
    if(pid2 == 0){
      printf("D: chau pid=%d\n", getpid());   // CÓ log của cháu
      exit(0);
    }
    wait(0);
    exit(0);
  }
  wait(0);
  trace(0);
  printf("D: end\n");

  // E. exec giữ mask và PID.
  printf("E: begin\n");
  pid = fork();
  if(pid == 0){
    char *av[3];
    trace(1 << SYS_getpid);
    printf("E: truoc exec, pid=%d\n", getpid());   // CÓ log
    av[0] = "p3test"; av[1] = "probe"; av[2] = 0;
    exec("p3test", av);
    exit(1);
  }
  wait(0);
  printf("E: end\n");

  // F. Con đã trace thoát, con mới (slot proc được tái dùng) không bị trace.
  printf("F: begin\n");
  pid = fork();
  if(pid == 0){
    trace(0x7FFFFFFF);
    exit(0);
  }
  wait(0);
  pid = fork();
  if(pid == 0){
    printf("F: con moi pid=%d\n", getpid());   // KHÔNG log
    exit(0);
  }
  wait(0);
  printf("F: end\n");

  // G. Hai tiến trình độc lập: con1 bật trace, con2 (anh em) không bị ảnh hưởng.
  printf("G: begin\n");
  pipe(p);   // con1 báo "đã trace xong"
  pipe(q);   // con2 báo "đã chạy xong"
  int c2 = fork();
  if(c2 == 0){
    wait_pipe(p[0]);                          // đợi con1 đã bật trace
    printf("G: con2 pid=%d (anh em)\n", getpid());  // KHÔNG log
    write(q[1], "y", 1);
    exit(0);
  }
  int c1 = fork();
  if(c1 == 0){
    trace(1 << SYS_getpid);
    write(p[1], "x", 1);
    wait_pipe(q[0]);                          // đợi con2 chạy xong
    printf("G: con1 pid=%d\n", getpid());           // CÓ log
    exit(0);
  }
  wait(0); wait(0);
  printf("G: end\n");
  (void)pid; (void)st;
}

int
main(int argc, char *argv[])
{
  // Lab này biên dịch với -DLAB_SYSCALL: uvmalloc() KHÔNG xoá trang về 0
  // (phục vụ bài attack), nên bss và heap mới có thể chứa rác -> khởi tạo tường minh.
  fails = 0;
  if(argc == 0){                       // chỉ đến đây nếu fetchaddr KHÔNG kiểm tra sz
    printf("FAIL exec chay voi argv[0]==NULL (argc=0)\n");
    exit(7);
  }
  if(argc < 2){
    fprintf(2, "usage: p3test args|ptr|ret|seq|inh|sys99\n");
    exit(1);
  }
  if(strcmp(argv[1], "args") == 0)       test_args();
  else if(strcmp(argv[1], "ptr") == 0)   test_ptr();
  else if(strcmp(argv[1], "ret") == 0)   test_ret();
  else if(strcmp(argv[1], "seq") == 0)   test_seq();
  else if(strcmp(argv[1], "inh") == 0)   test_inh();
  else if(strcmp(argv[1], "sys99") == 0) test_sys99();
  else if(strcmp(argv[1], "probe") == 0) inh_probe_mode();
  else { fprintf(2, "p3test: unknown mode\n"); exit(1); }
  exit(0);
}
