# Lab 1 — Tiến trình và điều phối

Phạm Võ Đức — 24120041, người A. Nhánh `feat/lab1/duc` làm việc trực tiếp
trong repository, từ `origin/origin` tại
`d6c3845dc62fe7c55521441de467d60b8ea21ea0`. Mã kernel nền giống nhánh
`syscall` tại `fba0b79a3b657feb220c2f8d36a1ae86ca289a5f`.
Căn cứ: PDF Lab 1 §4.1–4.2, `notes`, hướng dẫn phân công §8.1.

## 1. PID, trạng thái và context

`proc[NPROC]` là bảng slot cố định. `allocproc()` tìm slot `UNUSED` dưới
`p->lock`, gọi `allocpid()`, đặt `USED`, cấp trapframe/pagetable và chuẩn bị
context chạy lần đầu tại `forkret`. Lỗi cấp bộ nhớ gọi `freeproc()` rồi trả 0.
`allocpid()` chỉ cấp số từ `nextpid`, được bảo vệ bởi `pid_lock`.
Slot được tái sử dụng sau `wait`; PID tăng trong lần boot, không chủ động tái
sử dụng PID đã giải phóng. Không khẳng định PID không bao giờ tràn kiểu `int`.

```text
UNUSED -> USED -> RUNNABLE -> RUNNING -> ZOMBIE -> UNUSED
                    ^          |
                    |          +-> RUNNABLE  (yield)
                    +-- SLEEPING            (sleep rồi wakeup)
```

`USED` chưa sẵn sàng chạy; scheduler chỉ chọn `RUNNABLE`. `ZOMBIE` đã exit,
nhưng còn slot và exit status cho cha lấy bằng `wait`. Collector tính mọi state
khác `UNUSED`, gồm cả `USED`, `SLEEPING`, `ZOMBIE`.

`context` lưu `ra`, `sp`, `s0`–`s11` của luồng kernel để `swtch.S` đổi giữa
proc và scheduler. `trapframe` lưu thanh ghi user khi trap, gồm `epc`, `a0`…
Hai cấu trúc phục vụ hai đường chuyển khác nhau; không đếm dispatch bằng số trap.

## 2. Luồng fork, exec và quan hệ cha–con

`user/usys.pl` sinh stub `fork`: đặt `a7=SYS_fork`, chạy `ecall`.
`usertrap()` nhận syscall, tiến `epc` qua lệnh ecall và gọi dispatcher;
`sys_fork()` gọi `fork()` trong `kernel/proc.c`.

Luồng chính của `fork()`:

1. `allocproc()` tạo slot/PID và counter riêng, bằng 0.
2. `uvmcopy()` sao chép không gian user; lỗi thì thu hồi con và trả -1.
3. Sao chép trapframe rồi đặt `np->trapframe->a0=0`: con thấy fork trả 0.
4. Giữ kế thừa `trace_mask`. Với mỗi FD, `filedup()` tăng ref và gắn cùng file
   object vào bảng FD của con; `idup()` giữ cwd, sao chép tên.
5. Nhả khóa con trước khi lấy `wait_lock`, gán parent rồi đặt con `RUNNABLE`.
6. Cha nhận PID con qua return của handler; con bắt đầu từ `forkret()`.

Fork sao chép bảng FD, không tạo file object mới cho từng FD. Cha và con dùng
chung offset trong file object. Hai lần `open` tạo hai file object; `dup` thêm
một FD trong cùng proc trỏ về object đang có.

`exec()` trong `kernel/exec.c` nạp ELF, chuẩn bị pagetable/stack/argv mới, rồi
thay `pagetable`, `sz`, `epc`, `sp` của chính proc hiện tại. Nó không cấp PID,
không thay parent/FD và không ghi `sched_count`: bộ đếm được giữ qua exec.
Nếu exec lỗi trước bước commit thì ảnh chương trình cũ vẫn còn.

`parent` được bảo vệ bởi `wait_lock`. `exit()` đóng FD, nhả cwd, lấy
`wait_lock`, chuyển con mồ côi cho `initproc`, đánh thức cha và chuyển thành
`ZOMBIE`. `wait()` giữ `wait_lock` rồi khóa từng con; khi gặp ZOMBIE, chép exit
status nếu cần, gọi `freeproc()`, trả PID. Không có con hoặc bị kill thì trả -1.
Init có PPID 0; proc `USED` chưa được gắn parent cũng có thể tạm có PPID 0.

## 3. Scheduler và bộ đếm

| Hàm | Trách nhiệm |
| --- | --- |
| `scheduler()` | Mỗi CPU quét bảng proc, khóa từng proc, chọn RUNNABLE và đổi sang RUNNING trước `swtch` |
| `sched()` | Proc chuyển về scheduler; yêu cầu chỉ giữ `p->lock`, interrupt tắt và state không RUNNING |
| `yield()` | Đặt RUNNABLE rồi gọi sched; không tự chọn proc tiếp theo |

Đây là cách điều phối quét vòng kiểu round-robin của xv6; không thêm priority
hoặc thay chính sách. Timer trong `usertrap`/`kerneltrap` có thể gọi `yield`.

`uint64 sched_count` nằm trong nhóm trường bảo vệ bởi `p->lock`:

- Reset về 0 ở `allocproc()` và `freeproc()`.
- Chỉ tăng một lần trong nhánh RUNNABLE của `scheduler()`, ngay trước `swtch`
  đi vào proc, vẫn giữ `p->lock`.
- Con bắt đầu riêng từ 0; không sao chép tổng của cha. Proc đã tới user thường
  có count ít nhất 1. `USED` chưa chạy có thể có count 0.
- Exec giữ tổng. Exit giữ tổng để ZOMBIE còn được quan sát; wait mới reset slot.

Đây là số lần được chọn chạy, không phải thời gian CPU, số syscall, số timer
interrupt hay số lần yield. Không cần sửa trap, exec hoặc assembly để đếm.

## 4. Hợp đồng bàn giao collector

Header `kernel/procinfo.h` chứa enum state và các hàng `sysinfo_proc`,
`sysinfo_fd` dùng chung; include `types.h` trước header. C có thể include header
này từ `kernel/sysinfo.h` khi chốt ABI đầy đủ, tránh định nghĩa trùng.

```c
int collect_proc_info(struct sysinfo_proc *out, int *slots, int capacity);
```

- Chỉ nhận địa chỉ kernel hợp lệ, đủ `capacity` phần tử cho mỗi mảng. Caller
  không giữ `wait_lock`, khóa proc hoặc `info_meta_lock` khi gọi.
- Trả số proc đã chụp, hoặc -1 nếu mảng NULL, capacity ngoài 0…NPROC, hoặc
  không đủ chỗ. Không cắt ngầm; nếu -1 phải bỏ toàn bộ kết quả.
- Xóa toàn bộ vùng output kể cả padding; slot chưa dùng là -1. Không cấp phát
  bộ nhớ, không in bảng, không copyout, không trả con trỏ kernel.
- Giữ `wait_lock` trong lượt quét, lấy và nhả từng `p->lock`. Chép
  pid/state/ppid/sched_count, bỏ UNUSED. Parent còn sống và PID parent ổn định
  dưới `wait_lock`; không lấy thêm khóa của parent và không giữ nhiều khóa proc.
- `slots[index]` là chỉ số bảng proc ứng với hàng output, chỉ dùng nội bộ để B
  ghép FD. Nó không phải PID và không phải định danh bền qua lần chụp khác.
- `nfd`/`fds` được xóa về 0 và **chưa được thu thập bởi A**. B phải điền FD
  từ slot sau khi kiểm epoch. Không được diễn giải placeholder là proc không có FD.
- Buffer lớn phải do C cấp đủ hoặc dùng static được sleeplock bảo vệ; không
  đặt cả danh sách trên kernel stack hoặc trong một trang kalloc.

State/count của mỗi hàng được đọc an toàn tại thời điểm khóa hàng đó; không
phải ảnh chụp nguyên tử của mọi CPU. Membership/parent thay đổi sau khi nhả khóa
phải được phát hiện bằng epoch khi tích hợp với FD.

## 5. Metadata và các điểm ghép với B/C

`info_meta_lock` và `info_epoch` được định nghĩa trong `proc.c`, khai báo trong
`defs.h`, khóa khởi tạo một lần ở `procinit()` trước user process. Chỉ có một
bản định nghĩa; B/C dùng lại thay vì tạo thêm khóa/epoch cùng tên.

Các hook của A đã tăng epoch cùng vùng khóa khi:

| Điểm | Thay đổi được công bố |
| --- | --- |
| allocproc | PID, USED, counter khởi tạo |
| freeproc | PID/parent được xóa, UNUSED và counter reset |
| fork | Mỗi FD được gắn vào con; parent được gán |
| reparent | Parent của con được chuyển về init |
| exit | Mỗi FD được gỡ khỏi proc trước fileclose |

`filedup()`/`fileclose()` ở ngoài metadata lock để B có thể tự khóa bên trong
và cleanup của fileclose không chạy dưới spinlock metadata. Fork giữ khóa con
khi công bố FD. Reparent nhả metadata trước `wakeup()` vì wakeup cần khóa proc.
Không giữ metadata qua cấp bộ nhớ, I/O, iput, begin/end_op, sched hoặc copyout.
`allocpid` lấy `pid_lock` như một khóa lá trong vùng allocproc.

Thứ tự khóa cần giữ: `wait_lock -> p->lock -> info_meta_lock -> ftable.lock`
khi có các khóa tương ứng; có thể bỏ qua khóa không cần. Không đi từ metadata
ngược về proc/wait. Không lấy wait_lock khi còn giữ khóa con ở fork.

B còn phải bảo vệ mọi cập nhật `ofile` trong `sysfile.c`, ref/type/mode trong
`file.c`/`pipe.c`, kể cả rollback. C đọc epoch, gọi collector, lấy metadata và
kiểm lại epoch trước khi chụp file/FD theo slots. Retry có giới hạn nếu khác;
nhả spinlock trước khi ghép user_pids và copyout. Sleeplock buffer độc lập.

**Giới hạn tích hợp hiện tại:** chưa có phần B/C nên chưa có snapshot file–FD
đồng bộ hoàn chỉnh và chưa có syscall sysinfo chính thức. Hook proc là phần
bàn giao, không phải bằng chứng hoàn thành toàn bộ PDF. Không dùng riêng
`p->lock` để đọc ofile của proc khác.

## 6. Kiểm thử và demo

Chạy từ thư mục gốc repository:

```sh
python3 tests/run_lab1_process.py
```

Runner tạo bản build tạm, thêm syscall probe **chỉ trong fixture**, giữ ABI
sysinfo chính thức cho C. Probe dùng static buffer + sleeplock, gọi đúng
collector production, kiểm epoch/retry và copyout. Bản production không chứa
syscall probe. Runner tự đóng QEMU và xóa thư mục build tạm, giữ log trong
`docs/lab1-process-tests/` cùng baseline và SHA256 nguồn kernel đã kiểm.

P1 kiểm caller/init/count, state, output zero, lỗi pointer/capacity và nhả khóa;
P2 fork/PPID/con ngủ/counter riêng; P3 ZOMBIE; P4 wait và epoch; P5 orphan về init;
P6 counter qua CPU-bound và sleep; P7 exec giữ PID/slot/count/FD; P8 tái sử dụng
slot; P9 fork/collector/exit/wait cạnh tranh. Mỗi lượt chạy trên 1 và 3 CPU,
thêm hồi quy trace và usertests forkfork/forktest/reparent/exitwait; forktest
ép fork tới giới hạn tài nguyên rồi kiểm tra thu hồi.

Demo 5–7 phút: chỉ allocproc/allocpid và nhánh RUNNABLE; giải thích hai giá trị
return của fork; chạy test; dùng log P2–P4 giải thích con ngủ/ZOMBIE/wait;
chỉ điểm khóa PPID và giải thích vì sao không đọc ofile bằng khóa proc đơn thuần.
