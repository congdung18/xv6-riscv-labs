# Lab 0 — Người 2: Đường vào/ra Kernel, Trap, Dispatcher và In Log

Tài liệu này chuẩn bị riêng cho **Người 2** trong nhóm 3 người làm đồ án Lab 0 (System call `trace` trên xv6).
Nội dung bám sát:
- Phân công ở §Phụ lục A của [`Lab0_System_Call_Notes.md`](Lab0_System_Call_Notes.md).
- Kịch bản trình bày Người 2 ở §F của [`Lab0_Van_Dap.md`](Lab0_Van_Dap.md).
- Kiến thức sách xv6 RISC-V: Chapter 4 §4.3 (System call invocation) và phần Trap cơ bản (§4.1–§4.2).

---

## 1. Vai trò và ranh giới trách nhiệm của Người 2

- **Người 1 phụ trách:** Vòng đời process, `struct proc`, lưu trữ `trace_mask`, kế thừa qua `fork()`, bảo toàn qua `exec()` và lệnh user `trace.c`.
- **Người 2 (Bạn) phụ trách:** Trục xương sống điều phối — **từ lúc user gọi hàm `trace()` hoặc bất kỳ syscall nào, quá trình trap phần cứng/phần mềm vào kernel, giải mã số hiệu tại dispatcher `syscall()`, gọi handler và in log trace ra console.**
- **Người 3 phụ trách:** Trích xuất đối số bằng `argint()`, kiểm tra ranh giới bộ nhớ user/kernel (`copyin`/`copyout`), định dạng trả về và kiểm thử.

---

## 2. Toàn cảnh luồng thực thi (Sơ đồ Người 2)

```mermaid
sequenceDiagram
    autonumber
    actor User as User Program (trace.c/grep.c)
    participant Stub as usys.S (User Stub)
    participant Tramp as trampoline.S (uservec)
    participant Trap as trap.c (usertrap)
    participant Disp as syscall.c (syscall dispatcher)
    participant SysProc as sysproc.c (sys_trace/sys_read...)
    participant Ret as trampoline.S (userret)

    User->>Stub: Gọi trace(mask) hoặc read(fd, buf, n)
    Note over Stub: a0 = arg0, a7 = SYS_num (li a7, 22)
    Stub->>Tramp: Lệnh ecall (kích hoạt Hardware Trap)
    Note over Tramp: Đổi sang Kernel Page Table, lưu 32 thanh ghi user vào trapframe
    Tramp->>Trap: usertrap()
    Note over Trap: Tăng epc: p->trapframe->epc += 4
    Trap->>Disp: syscall()
    Note over Disp: Đọc num = p->trapframe->a7
    Disp->>SysProc: syscalls[num]() (Gọi kernel handler)
    SysProc-->>Disp: Trả về kết quả thực tế (uint64)
    Note over Disp: Ghi kết quả: p->trapframe->a0 = ret<br/>Kiểm tra bitmask: p->trace_mask & (1U << num)<br/>Nếu đúng bit: printf("%d: syscall %s -> %ld\n", ...)
    Disp-->>Trap: Quay lại usertrap()
    Trap->>Ret: usertrapret() gọi userret qua trampoline.S
    Note over Ret: Khôi phục thanh ghi user từ trapframe, sret về User mode
    Ret-->>User: Tiếp tục lệnh kế tiếp sau ecall, a0 chứa return value
```

---

## 3. Các tệp cần mở và giải thích chi tiết

### Tệp 1: `user/usys.pl` (và tệp sinh ra `user/usys.S`)
- **Mở tệp:** [`user/usys.pl`](user/usys.pl#L39)
- **Đoạn code:**
  ```perl
  entry("trace");
  ```
- **Ý nghĩa & giải thích:**
  - Script Perl này được `Makefile` chạy tự động để sinh ra tệp mã máy hợp ngữ `user/usys.S`.
  - Tuyệt đối **không sửa trực tiếp `usys.S`** vì mỗi lần `make clean` hoặc build lại, `usys.S` sẽ bị ghi đè.
  - Khi script chạy, nó sinh ra đoạn assembly tương ứng:
    ```asm
    .global trace
    trace:
     li a7, SYS_trace    # Nạp số hiệu 22 vào thanh ghi a7
     ecall               # Kích hoạt trap chuyển quyền sang Supervisor mode
     ret                 # Trở về hàm gọi sau khi syscall kết thúc
    ```
  - **Quy ước thanh ghi RISC-V:** Tham số hàm (ở đây là `mask`) đã được trình biên dịch C đặt sẵn vào thanh ghi `a0`. Stub chỉ cần nạp số hiệu syscall vào `a7` rồi gọi `ecall`.

---

### Tệp 2: `kernel/trap.c` và `kernel/trampoline.S` (Cơ chế chuyển giao Trap)
- **Mở tệp:** [`kernel/trap.c`](kernel/trap.c#L65-L70) và [`kernel/trampoline.S`](kernel/trampoline.S)
- **Đoạn code trong `usertrap()`:**
  ```c
  if(r_scause() == 8){
    // system call
    if(killed(p))
      exit(-1);

    // sepc points to the ecall instruction,
    // but we want to return to the next instruction.
    p->trapframe->epc += 4;

    // an interrupt will change sepc, scause, and sstatus,
    // so enable only now that we're done with those registers.
    intr_on();

    syscall();
  }
  ```
- **Ý nghĩa & giải thích:**
  1. **`ecall` làm gì:** CPU chuyển từ User mode sang Supervisor mode, ghi nguyên nhân ngắt vào thanh ghi `scause` (giá trị 8 = Environment call from U-mode), lưu PC hiện tại vào `sepc`, rồi nhảy vào vector ngắt `uservec` trong `trampoline.S`.
  2. **`trampoline.S` làm gì:** Lưu toàn bộ 32 thanh ghi user vào cấu trúc `p->trapframe`, chuyển con trỏ stack sang kernel stack của tiến trình, chuyển page table sang kernel page table và gọi hàm C `usertrap()`.
  3. **Tại sao phải `epc += 4`:** Thanh ghi `sepc` lúc ngắt đang lưu địa chỉ của chính lệnh `ecall`. Lệnh `ecall` trên RISC-V dài 4 byte. Nếu không cộng 4, khi lệnh `sret` khôi phục `sepc`, CPU sẽ nhảy lại đúng lệnh `ecall` và lặp vô tận. Do đó bắt buộc phải `p->trapframe->epc += 4` để khi trở về user mode sẽ chạy lệnh kế tiếp (`ret`).
  4. Sau khi chuẩn bị xong, `usertrap()` gọi dispatcher `syscall()`.

---

### Tệp 3: `kernel/syscall.c` (Dispatcher và In Trace Log)
- **Mở tệp:** [`kernel/syscall.c`](kernel/syscall.c#L101-L162)
- **Đoạn code:**
  ```c
  // 1. Khai báo prototype extern của handler kernel
  extern uint64 sys_trace(void);

  // 2. Bổ sung vào mảng con trỏ hàm syscalls[]
  static uint64 (*syscalls[])(void) = {
    ...
    [SYS_close]   sys_close,
    [SYS_trace]   sys_trace,
  };

  // 3. Mảng tên tương ứng phục vụ việc in log trace
  static char *syscall_names[] = {
    [SYS_fork] "fork", [SYS_exit] "exit", [SYS_wait] "wait",
    [SYS_pipe] "pipe", [SYS_read] "read", [SYS_kill] "kill",
    [SYS_exec] "exec", [SYS_fstat] "fstat", [SYS_chdir] "chdir",
    [SYS_dup] "dup", [SYS_getpid] "getpid", [SYS_sbrk] "sbrk",
    [SYS_sleep] "sleep", [SYS_uptime] "uptime", [SYS_open] "open",
    [SYS_write] "write", [SYS_mknod] "mknod", [SYS_unlink] "unlink",
    [SYS_link] "link", [SYS_mkdir] "mkdir", [SYS_close] "close",
    [SYS_trace] "trace",
  };

  void
  syscall(void)
  {
    int num;
    struct proc *p = myproc();

    num = p->trapframe->a7;
    if(num > 0 && num < NELEM(syscalls) && syscalls[num]) {
      // Gọi handler và lưu giá trị trả về vào trapframe->a0
      p->trapframe->a0 = syscalls[num]();

      // Kiểm tra bitmask của tiến trình hiện tại
      if(p->trace_mask & (1U << num))
        printf("%d: syscall %s -> %ld\n", p->pid, syscall_names[num],
               (long)p->trapframe->a0);
    } else {
      printf("%d %s: unknown sys call %d\n",
              p->pid, p->name, num);
      p->trapframe->a0 = -1;
    }
  }
  ```
- **Ý nghĩa & giải thích (Trọng tâm bảo vệ của Người 2):**
  1. **Lấy số hiệu syscall:** `num = p->trapframe->a7;` — lấy giá trị mà stub user đã nạp vào `a7`.
  2. **Kiểm tra biên an toàn:** `num > 0 && num < NELEM(syscalls) && syscalls[num]` để đảm bảo số hiệu do user đưa vào không gây lỗi tràn mảng hoặc gọi con trỏ NULL.
  3. **Thứ tự thực thi cực kỳ quan trọng:**
     - Gọi `syscalls[num]()` **trước**.
     - Lưu kết quả trả về vào `p->trapframe->a0`.
     - Sau đó **mới kiểm tra mask và in log**.
     - *Lý do:* Lúc chưa gọi handler, `trapframe->a0` vẫn đang chứa đối số thứ nhất của user. Chỉ sau khi handler hoàn tất mới có giá trị trả về thật sự (return value). Ngoài ra, nếu gọi `trace(...)` để bật chính bit của nó, nhờ gọi handler cập nhật mask trước nên chính lệnh `trace` sẽ được in ra ngay lập tức (`syscall trace -> 0`).
  4. **Giải thích phép toán Bitmask:** `p->trace_mask & (1U << num)`.
     - Phép dịch bit `1U << num` tạo ra một số chỉ có bit ở vị trí `num` bật lên 1.
     - Dùng `1U` (unsigned) để tránh hành vi tràn bit dấu của signed integer.
     - Phép `&` kiểm tra xem bit đó trong `trace_mask` có đang được bật hay không.
  5. **Định dạng in `%ld` và ép kiểu `(long)`:**
     - `p->trapframe->a0` có kiểu `uint64`. Nếu syscall thất bại trả về `-1`, bit của nó sẽ là `0xFFFFFFFFFFFFFFFF`.
     - Ép sang `(long)` và in bằng `%ld` để kernel `printf` in ra đúng số `-1` có dấu trên nền RISC-V 64-bit, thay vì in ra số nguyên dương khổng lồ.

---

## 4. Kịch bản trình bày mẫu của Người 2 (Khi đứng trước giảng viên)

> *"Thưa thầy/cô, em là Người 2 phụ trách đường đi từ User mode vào Kernel mode, cơ chế Trap, bộ điều phối Syscall Dispatcher và cơ chế in Trace Log.*
>
> *(Mở [user/usys.pl](user/usys.pl)): Đầu tiên, từ phía user space, khi một chương trình gọi `trace(mask)`, thư viện user không trực tiếp vào được kernel. Nhờ dòng `entry("trace")` trong `usys.pl`, script tự sinh ra stub assembly: nạp số hiệu syscall 22 vào thanh ghi `a7`, trong khi tham số `mask` nằm ở thanh ghi `a0`. Sau đó lệnh `ecall` được thực thi.*
>
> *(Mở [kernel/trap.c](kernel/trap.c)): Lệnh `ecall` kích hoạt trap phần cứng, chuyển CPU sang Supervisor mode. `trampoline.S` lưu toàn bộ thanh ghi của user vào `trapframe` rồi chuyển quyền cho `usertrap()`. Tại đây, tụi em thực hiện `p->trapframe->epc += 4` vì lệnh `ecall` dài 4 byte; tăng 4 giúp khi quay về user mode chương trình sẽ chạy lệnh tiếp theo thay vì lặp lại trap. Sau đó hàm gọi `syscall()`.*
>
> *(Mở [kernel/syscall.c](kernel/syscall.c)): Đây là trung tâm điều phối. `syscall()` đọc số hiệu từ `p->trapframe->a7`. Sau khi kiểm tra số hiệu hợp lệ, tụi em gọi handler qua bảng `syscalls[num]()` và lưu kết quả vào `p->trapframe->a0`. Ngay sau đó, tụi em kiểm tra bitmask bằng biểu thức `p->trace_mask & (1U << num)`. Nếu bit tương ứng được bật, hàm sẽ tra bảng `syscall_names[num]` và in ra `PID: syscall <tên> -> <kết quả>`. Việc in sau khi gọi handler đảm bảo log lấy được return value thực tế, và ép kiểu sang `(long)` với `%ld` giúp hiển thị chính xác các mã lỗi `-1` trên hệ thống RISC-V 64-bit."*

---

## 5. Bộ câu hỏi vấn đáp riêng dành cho Người 2 (Kèm câu trả lời ngắn gọn)

**Q1: Tại sao phải sửa `usys.pl` mà không sửa trực tiếp file `usys.S`?**
* **Trả lời:** Vì `usys.S` là file được Makefile tự động sinh ra bằng Perl từ `usys.pl`. Nếu sửa tay vào `usys.S`, khi chạy `make clean` hoặc build lại thì các chỉnh sửa sẽ bị xóa sạch.

**Q2: Thanh ghi `a7` và `a0` đóng vai trò gì lúc gọi syscall?**
* **Trả lời:** Trước `ecall`, `a7` chứa số hiệu syscall (ví dụ 22 cho `trace`), `a0` chứa tham số thứ nhất truyền vào (`mask`). Sau khi syscall hoàn tất trong kernel, kernel ghi giá trị trả về đè lên `trapframe->a0`, để khi quay về user mode, `a0` trở thành return value của hàm C.

**Q3: Tại sao lại cần `epc += 4` trong `trap.c`? Điều gì xảy ra nếu quên dòng này?**
* **Trả lời:** Khi `ecall` xảy ra, CPU ghi địa chỉ của chính lệnh `ecall` đó vào thanh ghi `sepc`. Lệnh `ecall` có độ dài 4 byte. Nếu không cộng 4, khi `sret` trả về user space, CPU sẽ lại thực thi lệnh `ecall` đó một lần nữa, dẫn đến vòng lặp vô tận (infinite loop).

**Q4: Vì sao lệnh in `printf` lại đặt ở `syscall()` trong `syscall.c` mà không đặt trong `sys_trace()`?**
* **Trả lời:** `sys_trace()` chỉ được gọi một lần duy nhất lúc thiết lập mask. Trong khi đó yêu cầu là phải in log của **tất cả** các syscall được chọn (như `read`, `open`, `fork`...). Dispatcher `syscall()` là cổng đi chung duy nhất của mọi syscall hợp lệ, nên đặt log ở đây sẽ bao quát được toàn bộ mà không cần sửa code từng handler.

**Q5: Tại sao đặt `printf` SAU lời gọi `syscalls[num]()` mà không đặt TRƯỚC?**
* **Trả lời:** Trước khi gọi handler, `trapframe->a0` vẫn đang là tham số đầu vào của user, chưa có kết quả trả về. Phải đợi handler chạy xong thì mới có return value để in ra. Ngoài ra, đặt sau handler giúp trường hợp người dùng trace chính syscall `trace` thì log của `trace -> 0` vẫn xuất hiện.

**Q6: Gọi `printf` trong kernel có làm phát sinh syscall `write` và gây đệ quy trace không?**
* **Trả lời:** Không. Hàm `printf` trong kernel ghi trực tiếp ra phần cứng UART/Console bằng `consputc()`. Nó không gọi qua stub user `write()` với lệnh `ecall` nên không bao giờ gây đệ quy.

**Q7: Tại sao lại dùng `%ld` và ép kiểu `(long)` cho `trapframe->a0`?**
* **Trả lời:** `a0` là thanh ghi 64-bit (`uint64`). Nếu syscall trả về lỗi `-1`, nó là chuỗi bit `0xFFFFFFFFFFFFFFFF`. Nếu in bằng `%d` hoặc không ép kiểu có dấu, nó sẽ in ra số dương 64-bit rất lớn. Ép sang `(long)` và dùng `%ld` (kernel `printf` của xv6 đã hỗ trợ `%ld`) giúp in đúng số `-1`.
