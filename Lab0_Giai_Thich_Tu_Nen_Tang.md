# Hiểu Lab 0 từ nền tảng: xv6, system call và toàn bộ luồng `trace`

Tài liệu này dành cho thành viên đã biết C cơ bản nhưng chưa quen đọc hệ điều hành. Mục tiêu là khi gặp một dòng code, bạn trả lời được: **nó dùng dữ liệu nào, ai tạo dữ liệu đó, tại sao phải đặt ở đây, và sau dòng này chương trình đi đâu**.

Các sơ đồ được dựng lại để giải thích source trong repo. Sơ đồ Mermaid hiển thị được trên trình xem Markdown có hỗ trợ Mermaid; ngay dưới sơ đồ có phần diễn giải để vẫn đọc được khi trình xem chỉ hiện mã sơ đồ. Đoạn code ghi “trích” lấy từ source; đoạn ghi “mô hình” chỉ dùng để diễn giải, không phải phần đã thêm vào kernel.

<a id="muc-0"></a>

## 0. Cách đọc và cách kiểm chứng nguồn

### 0.1. Ba tài liệu của nhóm dùng vào việc gì?

| Tài liệu | Dùng khi nào? |
| --- | --- |
| **Tệp đang đọc** | Học từ khái niệm đến source, đi xuyên suốt luồng chạy, có hình và giải thích chi tiết. |
| [Lab0_System_Call_Notes.md](Lab0_System_Call_Notes.md) | Đối chiếu đề, tệp đã sửa, kết quả đã kiểm thử và phân công nhóm. |
| [Lab0_Van_Dap.md](Lab0_Van_Dap.md) | Luyện 35 câu hỏi, mở source khi trình bày và diễn tập demo. |

Học theo thứ tự mục 1 → 15 để không phải đoán các khái niệm xuất hiện về sau. Các mục 16–20 giúp kiểm chứng, mở rộng và chuẩn bị trình bày. Tên hàm là mốc tìm trong source; số dòng có thể thay đổi khi sửa file.

Mục lục để mở nhanh:

| Nền tảng | Đường đi của code | Quan sát và trình bày |
| --- | --- | --- |
| [1. Yêu cầu](#muc-1) | [7. C và thanh ghi](#muc-7) | [14. Đọc output](#muc-14) |
| [2. Máy và repo](#muc-2) | [8. Một lần syscall](#muc-8) | [15. Chuyển process và khóa](#muc-15) |
| [3. OS và mức quyền](#muc-3) | [9. Đối số và copy](#muc-9) | [16. Kiểm thử](#muc-16) |
| [4. Process](#muc-4) | [10. Fork, exec, exit, wait](#muc-10) | [17. GDB](#muc-17) |
| [5. Bộ nhớ](#muc-5) | [11. Bitmask](#muc-11) | [18. Kiến thức bổ trợ](#muc-18) |
| [6. Khởi động](#muc-6) | [12. Giải thích code đã thêm](#muc-12) | [19. Học nhóm và nộp bài](#muc-19) |
| [0. Nguồn và cách đọc](#muc-0) | [13. Grep đọc file](#muc-13) | [20. Chứng cứ và checklist](#muc-20) |

### 0.2. Quy ước dẫn tài liệu

- **Đề**: [Lab0_System_Call.pdf](Lab0_System_Call.pdf), có 5 trang; số trang tính từ trang đầu PDF.
- **Sách**: *xv6: a simple, Unix-like teaching operating system*, Russ Cox, Frans Kaashoek, Robert Morris, bản **31/08/2024, rev4** của MIT. Trong tài liệu này, “tr.” là số in trên trang sách; các liên kết `#page=` mở trang tương ứng của bản PDF này.
- **MIT Lab**: [Lab: system calls, 2023][MIT]. Trang web không có số trang nên dẫn bằng tên mục.
- **Source**: file ngay trong repo hiện tại. Khi sách hoặc ví dụ cũ khác source, phần mô tả hành vi đang chạy lấy source này làm căn cứ.

Trang MIT 2023 dẫn bản sách `book-riscv-rev1.pdf`, nhưng liên kết đó không truy cập được qua công cụ tra cứu khi soạn tài liệu. Vì vậy, **các trích dẫn trang sách bên dưới đều thuộc rev4 năm 2024**, không gán số trang rev4 cho bản rev1. Đã đối chiếu mục lục và các mục tương ứng. Các diễn giải, mô hình và ví dụ được viết lại cho bài này, không phải bản dịch nguyên văn toàn bộ sách.

### 0.3. Bản đồ bao phủ phần đề yêu cầu đọc

| Phần tài liệu gốc | Nội dung cần hiểu | Nơi giải thích trong tệp này |
| --- | --- | --- |
| Đề §1–§3, tr.1 | Nhóm, cách nộp, chấm hiểu code | Mục 1, 19 |
| Đề §4, tr.2–3 | Thêm syscall từ user đến kernel | Mục 7, 12 |
| Đề §5, tr.3 | Đối số, `sys_fstat`, `sys_exec`, `filestat`, `copyout` | Mục 9 |
| Đề §6, tr.3–5 | Bài trace và source liên quan | Mục 10–16 |
| Đề §7–§8, tr.5 | Điểm và link tham khảo | Mục 1, 19–20 |
| Sách §2.1, tr.22 | Vì sao cần OS quản lý tài nguyên | Mục 3 |
| Sách §2.2, tr.22–23 | User/kernel và quyền của CPU | Mục 3, 8 |
| Sách §2.3, tr.23–25 | Cách tổ chức kernel | Mục 3 |
| Sách §2.4, tr.25–26 | Bản đồ source xv6 | Mục 2 |
| Sách §2.5, tr.26–27 | Tiến trình, bộ nhớ, stack | Mục 4–5 |
| Sách §2.6, tr.28 | Khởi động, tiến trình đầu, syscall đầu | Mục 6 |
| Sách §2.7, tr.29 | Những gì kernel phải kiểm tra ở user | Mục 5, 9, 17 |
| Sách §2.8, tr.29–30 | xv6 và hệ điều hành có nhiều luồng | Mục 4, 15 |
| Sách §2.9, tr.30 | Bài tập syscall đếm bộ nhớ trống | Mục 18 |
| Sách §4.3, tr.47 | Cách gọi syscall | Mục 7–8, 12 |
| Sách §4.4, tr.47–48 | Lấy đối số, đọc/ghi vùng nhớ user | Mục 9 |

Kiến thức bổ trợ ở Chương 1, 3, 4.1–4.2, 5–8 được dẫn tại chỗ dùng. Chúng giải thích những việc gặp trong luồng trace: file descriptor, page table, console, chờ I/O và khóa.

<a id="muc-1"></a>

## 1. Đề muốn chương trình làm gì?

Từ [đề §6, tr.4–5](Lab0_System_Call.pdf#page=4), ta cần hai thành phần:

| Thành phần | Ai dùng? | Công việc |
| --- | --- | --- |
| Syscall `trace(int mask)` | Một chương trình user bất kỳ | Nói cho kernel biết các syscall nào cần theo dõi cho tiến trình đó. |
| Lệnh `trace mask command ...` | Người dùng gõ ở shell xv6 | Đọc mask, bật trace, chạy chương trình được chỉ định với các đối số còn lại. |

Ví dụ `trace 32 grep hello README`: `trace` bật theo dõi `read`, rồi chạy `grep` tìm `hello` trong tệp `README`. Kernel báo mỗi lần `read` trả về bao nhiêu byte. Một byte là một đơn vị dữ liệu; với văn bản ASCII, một ký tự thường chiếm một byte, nhưng không được dùng quy tắc đó cho mọi văn bản Unicode.

Đề yêu cầu tên syscall và giá trị trả về. [MIT Lab, mục System call tracing][MITTRACE] bổ sung PID và việc con tạo sau đó bằng `fork()` kế thừa mask. Cài đặt trong repo có cả hai chi tiết này. Quy tắc “không ảnh hưởng tiến trình khác” nghĩa là cấu hình không lan tới những tiến trình không liên quan; kế thừa cho con là hành vi có chủ đích theo trang tham khảo.

Đề §4 dùng `hello` để minh họa cách thêm syscall; bài chấm ở §7 chỉ ghi `trace`, 10 điểm. `sysinfo` và bài luyện GDB xuất hiện trên trang MIT là tài liệu học thêm. Yêu cầu nộp của lớp lấy theo PDF: nhóm tối đa ba người, báo cáo PDF ngắn, patch và source đã `make clean`, nộp Moodle. Không lấy quy trình Gradescope của MIT thay cho Moodle của đề.

<a id="muc-2"></a>

## 2. Máy đang chạy cái gì? Đọc repo từ đâu?

### 2.1. Phân biệt máy thật, QEMU và xv6

```mermaid
flowchart TB
  H["Máy đang dùng: terminal và hệ điều hành chủ"] --> B["make + compiler RISC-V"]
  B --> K["kernel/kernel: mã máy kernel xv6"]
  B --> F["fs.img: đĩa ảo chứa chương trình và README"]
  H --> Q["QEMU mô phỏng CPU RISC-V, RAM và thiết bị"]
  K --> Q
  F --> Q
  Q --> X["xv6 khởi động và hiện shell $"]
```

Bạn gõ `make qemu` trong terminal máy chủ. QEMU chạy một máy RISC-V được mô phỏng; bên trong máy đó, kernel xv6 khởi động và chạy shell. Khi dấu `$` của xv6 xuất hiện, `trace` và `grep` là chương trình của xv6. File `README` được đọc lúc đó nằm trong `fs.img`, không phải tự động đọc trực tiếp từ thư mục máy chủ.

Compiler thường thấy ở máy này là `riscv64-linux-gnu-gcc`; nó tạo lệnh cho CPU RISC-V. Tên toolchain không biến chương trình thành một chương trình Linux: Makefile dùng các cờ, thư viện user và linker script của xv6. Trong [Makefile](Makefile), QEMU được cấu hình `-machine virt`, `-m 128M`, mặc định `CPUS := 3` và dùng `fs.img` làm đĩa.

Đối chiếu: [sách Chương 2, tr.21][B2], phần nền tảng QEMU/RISC-V; [Makefile](Makefile), target `qemu` và biến `QEMUOPTS`.

### 2.2. Biên dịch, liên kết và tạo đĩa là ba việc khác nhau

```text
trace.c + user.h                  usys.pl
       | compiler                   | Perl
       v                            v
    trace.o                      usys.S → usys.o
       \                          /
        + ulib.o + printf.o + umalloc.o
                        |
                      linker
                        v
                    user/_trace
                        |
                    mkfs/mkfs
                        v
                      fs.img → chương trình tên trace trong xv6
```

Compiler chuyển source thành file `.o`. Linker nối các file `.o` thành chương trình có thể chạy và giải quyết tên hàm: ví dụ tìm nơi định nghĩa `trace()`. `mkfs` đưa các chương trình trong `UPROGS` vào đĩa ảo. Vì vậy một file `trace.c` biên dịch được chưa chứng minh lệnh `trace` đã có trong đĩa.

| Khu vực | Đọc để biết gì? |
| --- | --- |
| [user/trace.c](user/trace.c), [user/grep.c](user/grep.c), [user/sh.c](user/sh.c) | Chương trình user gọi gì và theo thứ tự nào. |
| [user/user.h](user/user.h), [user/usys.pl](user/usys.pl) | Giao diện syscall cho user và cách tạo stub. |
| [kernel/syscall.h](kernel/syscall.h), [kernel/syscall.c](kernel/syscall.c) | Số hiệu, đọc đối số, chọn hàm xử lý. |
| [kernel/sysproc.c](kernel/sysproc.c), [kernel/proc.h](kernel/proc.h), [kernel/proc.c](kernel/proc.c) | Syscall về process, dữ liệu và vòng đời process. |
| [kernel/trampoline.S](kernel/trampoline.S), [kernel/trap.c](kernel/trap.c) | Chuyển giữa user và kernel. |
| [kernel/vm.c](kernel/vm.c), [kernel/exec.c](kernel/exec.c) | Bộ nhớ và nạp chương trình mới. |
| [kernel/sysfile.c](kernel/sysfile.c), [kernel/file.c](kernel/file.c) | Syscall về file và thao tác với file đang mở. |
| [kernel/defs.h](kernel/defs.h) | Khai báo hàm nội bộ để các file kernel gọi nhau. |
| [kernel/param.h](kernel/param.h), [kernel/riscv.h](kernel/riscv.h) | Giới hạn và các hằng số liên quan CPU. |

Đây là cách đọc lại bản đồ source trong [sách §2.4, Hình 2.2, tr.25–26][B24] bằng các file đang có trong repo.

<a id="muc-3"></a>

## 3. Vì sao cần hệ điều hành và hai mức quyền?

Nếu mọi chương trình tự điều khiển CPU, RAM và đĩa, chương trình bị lỗi có thể chiếm CPU mãi hoặc ghi đè dữ liệu chương trình khác. Kernel chịu trách nhiệm chia tài nguyên, bảo vệ các chương trình với nhau và cho phép chúng trao đổi qua những cách được quy định. Ví dụ: chương trình yêu cầu đọc một file bằng số descriptor, kernel quyết định descriptor đó có hợp lệ và có quyền đọc hay không.

| Khái niệm | Cách hiểu bằng việc đang làm trong lab |
| --- | --- |
| Chia tài nguyên | Shell và grep có thể thay phiên chạy trên cùng CPU. |
| Cách ly | Grep không được tự ghi vào mask của shell trong kernel. |
| Tương tác có kiểm soát | Grep gọi `read`; kernel kiểm tra rồi cung cấp dữ liệu. |
| Che bớt chi tiết phần cứng | Grep cần tên `README` và `read`, không cần biết sector nào trên đĩa ảo. |

Liên hệ: [sách §2.1, tr.22][B21] và [§2.2, tr.22–23][B22].

```mermaid
flowchart LR
  U["User: trace, grep, sh"] -->|"ecall: yêu cầu dịch vụ"| G["Cửa vào do kernel thiết lập"]
  G --> K["Kernel: kiểm tra và thực hiện"]
  K -->|"sret: trở lại user"| U
  K --> R["RAM, file, CPU, thiết bị"]
```

CPU có các chế độ quyền. Với xv6, **U-mode** dùng cho chương trình user, **S-mode** dùng cho phần kernel hoạt động thường xuyên, **M-mode** dùng ở giai đoạn thiết lập ban đầu. Kernel được phép dùng các lệnh/thanh ghi mà user không được tùy ý dùng. Cùng một CPU có thể chạy mã của một tiến trình trong user mode rồi chuyển vào kernel để làm syscall; điều đó không tự tạo ra một tiến trình mới.

`ecall` không cho user chọn một địa chỉ C bất kỳ trong kernel để nhảy tới. CPU đi qua địa chỉ đã được kernel cài trong thanh ghi điều khiển. Nhờ đó, ứng dụng không thể bỏ qua các bước kiểm tra ở đầu syscall bằng cách tự nhảy vào giữa handler.

### 3.1. Kernel nguyên khối là gì?

Trong xv6, quản lý tiến trình, bộ nhớ, file và driver đều nằm trong một chương trình kernel, gọi trực tiếp các hàm nội bộ của nhau. Cách tổ chức đó được gọi là kernel nguyên khối (*monolithic kernel*). File source được chia nhỏ để dễ quản lý, nhưng việc có nhiều file `.c` không biến chúng thành những tiến trình riêng.

Một cách tổ chức khác là giữ kernel nhỏ và đưa một số dịch vụ thành chương trình user riêng; chúng trao đổi thông điệp để làm việc. Sách gọi cách đó là *microkernel*. Điểm cần rút ra cho lab: trong xv6, `sys_trace()` sửa `struct proc` bằng lời gọi C trong kernel; nó không gửi yêu cầu sang một máy chủ process khác. Lỗi ghi bộ nhớ trong kernel có thể ảnh hưởng toàn bộ hệ thống. [Sách §2.3, tr.23–25][B23].

<a id="muc-4"></a>

## 4. Tiến trình là “một chương trình đang chạy” gồm những gì?

File chương trình trên đĩa chỉ chứa mã và dữ liệu ban đầu. Khi chạy, nó cần bộ nhớ, các thanh ghi hiện tại, stack, danh sách file đang mở, nơi đang thực hiện và trạng thái chờ/chạy. Kernel quản lý tập hợp đó bằng một tiến trình (*process*).

```mermaid
flowchart TB
  P["struct proc của tiến trình P"] --> ID["pid, name, state"]
  P --> M["pagetable, sz: bộ nhớ user"]
  P --> T["trapframe: thanh ghi user được lưu"]
  P --> C["context, kstack: chỗ chạy kernel và chỗ tiếp tục"]
  P --> F["ofile, cwd: file mở và thư mục hiện tại"]
  P --> TM["trace_mask: cấu hình trace của P"]
```

Sơ đồ này được dựng từ [kernel/proc.h](kernel/proc.h), `struct proc`; nền tảng tương ứng [sách §2.5, tr.26–27][B25]. `trace_mask` là phần thêm của bài, không phải trường có sẵn trong sách.

| Trường | Giải thích ngắn | Vai trò đối với trace |
| --- | --- | --- |
| `pid` | Số nhận diện tiến trình | Đầu dòng log. |
| `name` | Tên để hỗ trợ debug | Phân biệt với tên syscall; log dùng tên syscall. |
| `state` | Tiến trình đang rảnh, chờ hay chạy | Con phải được chuẩn bị xong trước `RUNNABLE`. |
| `pagetable`, `sz` | Bảng ánh xạ bộ nhớ, kích thước vùng user | Lấy chuỗi/địa chỉ user an toàn. |
| `trapframe` | Vùng lưu thanh ghi user qua trap | Đọc `a7`, đối số và ghi return value. |
| `kstack`, `context` | Stack kernel và trạng thái để tiếp tục chạy kernel | Giải thích vì sao process có thể chờ rồi chạy tiếp. |
| `ofile[]`, `cwd` | Bảng file mở, thư mục hiện tại | `grep` mở và đọc `README`. |
| `trace_mask` | Các bit bật/tắt theo dõi | Tồn tại qua nhiều syscall và qua `exec`. |

**PID không phải số thứ tự dòng log, số hiệu syscall hay descriptor của file.** Một dòng `5: syscall open -> 3` có PID 5, syscall tên `open`, kết quả descriptor 3.

### 4.1. Stack, heap, thanh ghi và hai loại chỗ lưu trạng thái

Thanh ghi là những ô nhỏ nằm trong CPU, giữ toán hạng và địa chỉ đang dùng. Stack là vùng bộ nhớ chứa dữ liệu phục vụ lời gọi hàm; local variable có thể nằm trên stack hoặc được compiler giữ trong thanh ghi. Heap là vùng chương trình có thể xin thêm cho dữ liệu cần sống lâu hơn một lần gọi hàm.

Trong xv6 mỗi tiến trình có user stack và kernel stack. Khi chạy `main()` của `trace`, nó dùng user stack. Khi xử lý `sys_trace()`, nó dùng kernel stack. `int mask` trong handler là biến của kernel, nên `&mask` không phải con trỏ lấy từ user.

| Nơi lưu | Mục đích | Những gì liên quan |
| --- | --- | --- |
| `struct trapframe` | Khôi phục việc chạy chương trình user sau trap | `a0`…`a7`, `sp`, `epc`, các thanh ghi khác; có thêm dữ liệu giúp vào kernel. |
| `struct context` | Tiếp tục một luồng thực thi kernel khi scheduler đổi người chạy | `ra`, `sp`, `s0`…`s11` mà `swtch()` cần lưu. |

Hai cấu trúc không thay thế nhau. Trap có thể xảy ra giữa các lệnh user nên phải giữ trạng thái user cần thiết; `swtch()` chạy theo quy ước gọi hàm C nên lưu nhóm thanh ghi phục vụ đổi luồng kernel. Xem [kernel/proc.h](kernel/proc.h), [kernel/swtch.S](kernel/swtch.S); [sách §7.2, tr.72–73][B72].

Xv6 của lab có một luồng thực thi cho mỗi process. Hệ điều hành lớn có thể cho nhiều luồng trong cùng process dùng chung không gian bộ nhớ; khi đó kết luận “chỉ process này sửa mask nên không có hai người sửa cùng lúc” phải xem lại. Đây là điểm mở rộng trong [sách §2.8, tr.29–30][B28], không nên áp dụng máy móc cách khóa của bài sang mọi hệ điều hành.

<a id="muc-5"></a>

## 5. Địa chỉ user không phải địa chỉ có thể tùy ý dùng trong kernel

### 5.1. Bảng trang bằng một ví dụ

Địa chỉ ảo là số mà lệnh trong chương trình dùng để chỉ vị trí bộ nhớ. Địa chỉ vật lý chỉ vị trí trong RAM. Bảng trang (*page table*) cho biết một vùng địa chỉ ảo ứng với vùng RAM nào và được đọc/ghi/chạy hay không.

Ví dụ dưới là **số giả định để học**, không phải địa chỉ đo được từ lần chạy:

| Process | Địa chỉ ảo chương trình dùng | Trang RAM được ánh xạ | Kết quả |
| --- | --- | --- | --- |
| P | `0x1000` | `0x80200000` | P đọc vùng của P. |
| Q | `0x1000` | `0x80300000` | Q dùng cùng số địa chỉ nhưng đọc vùng khác. |

Đó là lý do chỉ thấy một con trỏ có giá trị `0x1000` chưa biết nó trỏ dữ liệu nào: phải biết đang dùng page table nào. [Sách §3.1, tr.31–33][B31]; source [kernel/vm.c](kernel/vm.c), `walk()` và `walkaddr()`.

Trang cơ bản ở đây có 4096 byte. Sv39 tra bảng ba cấp: mỗi cấp chọn một mục bằng 9 bit địa chỉ; 12 bit cuối là vị trí byte trong trang. `satp` cho CPU biết bảng gốc đang dùng. `walk()` là code kernel lần theo cây bảng; CPU cũng có cơ chế phần cứng thực hiện việc dịch địa chỉ khi chạy chương trình.

```text
Địa chỉ ảo dùng trong xv6
   chỉ số cấp 2    chỉ số cấp 1    chỉ số cấp 0    vị trí trong trang
      9 bit           9 bit           9 bit              12 bit
        |                |               |
      bảng gốc ------> bảng giữa -----> mục trang ----> RAM + vị trí
```

Các cờ thường gặp trong một mục bảng trang: `PTE_V` là mục hợp lệ, `PTE_R` cho đọc, `PTE_W` cho ghi, `PTE_X` cho chạy, `PTE_U` cho truy cập từ user. “Có ánh xạ trong page table user” chưa có nghĩa là user có quyền truy cập nếu thiếu `PTE_U`.

### 5.2. Mô hình vùng nhớ một process

```text
Địa chỉ cao
  TRAMPOLINE : code chuyển user/kernel, không cho U-mode truy cập tùy ý
  TRAPFRAME  : chỗ lưu thanh ghi của process, không có PTE_U
  ... vùng địa chỉ chưa dùng ...
  heap       : có thể tăng bằng sbrk
  user stack : stack của chương trình
  guard page : chặn truy cập user để phát hiện stack đi quá giới hạn
  data       : dữ liệu chương trình
  text       : lệnh máy chương trình
Địa chỉ thấp
```

Đây là mô hình giản lược từ [sách Hình 2.3, tr.26][B25] và [§3.6, tr.38–39][B36]. Thứ tự/kích thước vùng cụ thể do file ELF và `exec()` tạo. Trong source hiện tại, `MAXVA` là giới hạn trên không bao gồm (`1L << 38`), địa chỉ lớn nhất bên dưới là `MAXVA - 1`; xem [kernel/riscv.h](kernel/riscv.h). Không nhầm ký hiệu giới hạn này với một trang RAM thực đã được cấp.

Trampoline được ánh xạ ở cùng địa chỉ ảo trong page table user và kernel, giúp CPU vẫn chạy tiếp đúng đoạn chuyển tiếp sau khi thay `satp`. Trapframe nằm trong page table user để code chuyển tiếp có thể lưu thanh ghi khi chưa đổi bảng, nhưng quyền truy cập của nó dành cho kernel. Xem `proc_pagetable()` trong [kernel/proc.c](kernel/proc.c).

### 5.3. Kernel phải kiểm tra những gì?

User có thể đưa số hiệu syscall sai, descriptor không mở, con trỏ chưa ánh xạ hoặc con trỏ tới vùng chỉ đọc. Kernel cần kiểm tra trước khi dùng. Một địa chỉ là số nguyên đủ lớn không có nghĩa nó hợp lệ. Nếu kernel dùng ngay `*(char *)user_addr` trong bảng trang của kernel, nó có thể đọc sai vùng hoặc gây lỗi.

Vì vậy có các hàm `copyin`, `copyout`, `copyinstr`: chúng dùng page table của process để dịch và kiểm tra rồi chép dữ liệu. Chi tiết ở mục 9. Đây là cách áp dụng [sách §2.7, tr.29][B27] vào code thực tế, không phải một bước riêng chỉ dành cho trace.

<a id="muc-6"></a>

## 6. Từ lúc bật xv6 đến lúc gõ lệnh trace

```mermaid
flowchart TD
  A["QEMU nạp kernel"] --> B["entry.S: đặt stack ban đầu"]
  B --> C["start: chuẩn bị rồi mret sang S-mode"]
  C --> D["main: khởi tạo bộ nhớ, trap, file, thiết bị"]
  D --> E["userinit: tạo process đầu tiên"]
  E --> F["scheduler cho process chạy"]
  F --> G["initcode.S gọi exec để nạp init"]
  G --> H["init mở console, fork và exec sh"]
  H --> I["sh đọc lệnh, fork con, exec trace"]
  I --> J["trace bật mask rồi exec grep"]
```

Mỗi mũi tên có source để kiểm chứng:

| Bước | Source | Điều cần nhìn |
| --- | --- | --- |
| Tạo stack cho C | [kernel/entry.S](kernel/entry.S), [kernel/start.c](kernel/start.c) | `sp`, `stack0`, gọi `start`. |
| Chuyển M-mode sang S-mode | [kernel/start.c](kernel/start.c), `start()` | Đặt `mepc` đến `main`, thiết lập quyền, `mret`. |
| Khởi tạo hệ thống | [kernel/main.c](kernel/main.c) | Các hàm `kinit`, `kvminit`, `procinit`, `trapinit`, `userinit`, `scheduler`. |
| Process user đầu tiên | [kernel/proc.c](kernel/proc.c), `userinit()` | Cấp proc, nạp `initcode`, đặt `epc = 0`, `sp = PGSIZE`, chuyển `RUNNABLE`. |
| Syscall đầu tiên | [user/initcode.S](user/initcode.S) | `a0` là đường dẫn `/init`, `a1` là argv, `a7 = SYS_exec`, `ecall`. |
| Có terminal và shell | [user/init.c](user/init.c) | Mở console, `dup(0)` hai lần cho fd 1 và 2, tạo shell. |
| Chạy lệnh user | [user/sh.c](user/sh.c), `main()` và `runcmd()` | Shell giữ vòng nhập lệnh; con chạy lệnh và cha chờ. |

Đối chiếu toàn bộ: [sách §2.6, tr.28][B26]. Các chi tiết cấp timer ở `start.c` có thể khác giữa các phiên bản xv6; không cần chép code khởi động từ sách sang repo để thêm trace.

Điều cần hiểu: shell thường tạo con để chạy lệnh. Nếu shell tự `exec` thành `grep`, shell cũ bị thay mất, không còn vòng lặp sẵn để nhận lệnh tiếp theo. Còn chương trình `trace` có nhiệm vụ bật mask rồi chạy một chương trình đích, nên chính nó có thể `exec` sang chương trình đó. Cả hai cách dùng `exec` đều hợp lý vì vai trò chương trình khác nhau.

<a id="muc-7"></a>

## 7. Kiến thức C và thanh ghi cần có để đọc source

### 7.1. Các ký hiệu xuất hiện ngay trong bài

| Code | Đọc bằng lời | Không nhầm với |
| --- | --- | --- |
| `struct proc *p` | `p` giữ địa chỉ một cấu trúc proc | Bản sao toàn bộ cấu trúc. |
| `p->trace_mask` | Trường mask của cấu trúc được `p` trỏ tới | Một biến có tên chung cho mọi process. |
| `&mask` | Địa chỉ biến `mask` | Giá trị mask. |
| `*ip = value` | Ghi value vào chỗ `ip` trỏ tới | Thay đổi địa chỉ đang chứa trong `ip`. |
| `argv[i]` | Phần tử thứ i, đánh số từ 0 | Ký tự thứ i trong một chuỗi. |
| `argv[i][0]` | Ký tự đầu của chuỗi đối số i | Giá trị số nguyên đã phân tích từ chuỗi. |
| `a & b` | AND trên từng bit | `a && b`, phép AND điều kiện đúng/sai. |
| `a \| b` | OR trên từng bit | `a \|\| b`, phép OR điều kiện. |
| `1U << n` | Đặt một bit ở vị trí n | Nhân mask với số hiệu syscall. |
| `sizeof(x)` | Kích thước đối tượng/kiểu theo byte | Độ dài chuỗi, vốn dùng `strlen`. |

Ví dụ trong `argint()`:

```c
void
argint(int n, int *ip)
{
  *ip = argraw(n);
}
```

Trích [kernel/syscall.c](kernel/syscall.c). Khi gọi `argint(0, &mask)`, tham số `ip` nhận địa chỉ biến `mask` của caller. Phép gán `*ip = ...` cập nhật chính biến đó. `argint` trả `void`, nhưng vẫn có thể truyền dữ liệu ra bằng cách ghi qua con trỏ.

Con trỏ cộng 1 sẽ tăng một **phần tử**, không luôn tăng một byte. Với `char **argv`, `argv + 1` tiến qua một ô chứa con trỏ; trên RV64 ô đó có 8 byte. Trong `sys_exec`, `uargv` lại là số nguyên `uint64` chứa địa chỉ user nên code cộng rõ `sizeof(uint64) * i` để tới con trỏ thứ i. Xem [kernel/sysfile.c](kernel/sysfile.c), `sys_exec()`; lời nhắc về phép cộng con trỏ có ở [MIT Lab guidance, Debugging tips][GUIDE].

### 7.2. Mảng con trỏ hàm đọc thế nào?

Trích [kernel/syscall.c](kernel/syscall.c):

```c
static uint64 (*syscalls[])(void) = {
  // Các mục khác có trong source đầy đủ.
  [SYS_fork]    sys_fork,
  [SYS_read]    sys_read,
  [SYS_trace]   sys_trace,
};
```

Đọc từ `syscalls`: đây là một mảng, mỗi phần tử là con trỏ tới hàm không nhận tham số C và trả `uint64`. `syscalls[num]()` nghĩa là lấy con trỏ hàm ở ô `num` và gọi hàm đó. Cú pháp `[SYS_trace] sys_trace` là cách khởi tạo theo chỉ số kiểu GNU C đang dùng trong repo; dạng viết C phổ biến có dấu `=` là `[SYS_trace] = sys_trace`. Tên số hiệu tránh phụ thuộc thứ tự các dòng trong bảng.

`extern uint64 sys_trace(void);` khai báo rằng hàm được định nghĩa ở chỗ khác, ở đây là `sysproc.c`. `static` trước bảng ở phạm vi file giới hạn việc truy cập tên bảng từ file khác và bảng sống trong suốt thời gian kernel chạy. Nó **không** biến bảng thành dữ liệu riêng của mỗi process. Bảng handler/tên dùng chung là hợp lý vì ánh xạ syscall giống nhau; mask cần riêng từng process.

### 7.3. Quy ước gọi hàm liên quan gì đến syscall?

Compiler và hàm được gọi phải thống nhất tham số nằm đâu và kết quả trả ở đâu. Thỏa thuận đó thường gọi là ABI. Trong giao diện syscall xv6:

| Thanh ghi | Vai trò ở thời điểm đi vào kernel |
| --- | --- |
| `a0`–`a5` | Tối đa sáu đối số mà `argraw()` của xv6 hỗ trợ lấy. |
| `a7` | Số hiệu syscall do stub đặt. |
| `a0` khi quay ra | Giá trị trả về của syscall. |
| `ra` | Địa chỉ tiếp tục khi stub thực hiện `ret` trong user. |
| `sp` | Con trỏ stack hiện tại. |
| `pc` | Địa chỉ lệnh đang chạy; được lưu qua cơ chế trap. |

RISC-V C có các quy ước truyền đối số rộng hơn, nhưng giao diện syscall của repo chủ động dành `a7` cho số hiệu và `argraw()` chỉ lấy `a0`–`a5`. Kernel không cần biết tên biến `mask` trong chương trình user; nó chỉ đọc giá trị theo vị trí đã thống nhất. [Sách §§4.3–4.4, tr.47–48][B43]; [kernel/syscall.c](kernel/syscall.c), `argraw()`.

<a id="muc-8"></a>

## 8. Một lần `trace(32)` đi vào và ra kernel như thế nào?

### 8.1. Phân biệt các loại sự kiện đi vào trap

*Trap* là tên chung cho việc CPU chuyển sang code xử lý một sự kiện. Đừng dịch nó thành “lỗi” trong mọi trường hợp:

| Sự kiện | Ví dụ | Xv6 làm gì? |
| --- | --- | --- |
| Yêu cầu syscall | User chạy `ecall` | `usertrap()` nhận nguyên nhân 8, gọi `syscall()`. |
| Lỗi lúc thực hiện lệnh | Truy cập địa chỉ không có quyền | Trong nhánh bài hiện tại, lỗi user không được xử lý riêng thường khiến tiến trình bị kết thúc. |
| Ngắt thiết bị/timer | Thiết bị báo hoàn thành, đến thời điểm chia CPU | Gọi xử lý thiết bị; timer có thể khiến process nhường CPU. |

Syscall là một ngoại lệ đồng bộ do lệnh `ecall` gây ra; ngắt thiết bị có thể đến trong lúc đang chạy một lệnh bất kỳ. Trap cũng có thể xảy ra khi đã ở kernel; lúc đó xv6 dùng đường `kernelvec`/`kerneltrap`. Tham khảo [sách Chương 4, tr.43 và §4.5, tr.48][B4]; code [kernel/trap.c](kernel/trap.c).

### 8.2. CPU làm gì, xv6 tự làm gì?

| Bước | Ai làm? | Ý nghĩa |
| --- | --- | --- |
| Ghi nơi đang chạy vào `sepc` | CPU khi trap | Để biết chỗ cần tiếp tục. |
| Ghi lý do vào `scause`, lưu mức quyền trước vào `sstatus` | CPU | Để kernel biết chuyện gì xảy ra. |
| Đi tới địa chỉ trong `stvec`, vào S-mode trên đường trap user này | CPU | Vào cửa xử lý đã cấu hình. |
| Lưu các thanh ghi user vào trapframe | `uservec` của xv6 | Kernel sắp dùng những thanh ghi đó cho việc của nó. |
| Chuyển stack và page table | Code trampoline của xv6 | Để chạy các hàm C kernel với môi trường phù hợp. |
| Chọn handler, xử lý và đặt kết quả | `usertrap`, `syscall`, `sys_trace` | Thực hiện dịch vụ. |
| Chuẩn bị thanh ghi điều khiển, phục hồi thanh ghi user | `usertrapret`, `userret` | Đặt điều kiện để trở lại chương trình. |
| Thực hiện trở về bằng `sret` | CPU theo lệnh xv6 phát ra | Tiếp tục user ở địa chỉ đã chuẩn bị. |

CPU **không tự đổi page table, stack hay lưu toàn bộ thanh ghi thông thường** khi nhận trap. Nếu gộp hết thành “`ecall` tự làm”, sẽ không giải thích được lý do tồn tại của `trampoline.S`. [Sách §4.1, tr.44–45 và §4.2, tr.45–46][B41].

### 8.3. Sơ đồ gọi và bảng biến đổi dữ liệu

```mermaid
sequenceDiagram
  participant U as main trong trace.c
  participant S as Stub trace
  participant T as uservec và usertrap
  participant D as syscall
  participant H as sys_trace
  U->>S: trace(32), đối số ở a0
  S->>T: a7 = 22; ecall
  T->>T: Lưu thanh ghi, đổi môi trường, epc += 4
  T->>D: syscall()
  D->>H: syscalls[22]()
  H->>H: argint đọc mask; proc.trace_mask = 32
  H-->>D: 0
  D->>D: trapframe.a0 = 0; bit 22 tắt nên không in
  D-->>T: Xử lý xong
  T-->>S: usertrapret, userret, sret
  S-->>U: ret, kết quả 0 trong a0
```

| Thời điểm | Nơi chứa đối số/kết quả | `trace_mask` |
| --- | --- | --- |
| Trước lần gọi | Thanh ghi CPU `a0 = 32`, `a7 = 22` | 0, nếu đây là lần bật đầu tiên. |
| Sau `uservec` lưu thanh ghi | `p->trapframe->a0 = 32`, `a7 = 22` | 0. |
| Trong `sys_trace` | Biến cục bộ `mask = 32`; `a0` đã lưu vẫn chứa đối số | Đổi thành 32. |
| Handler trả về dispatcher | Dispatcher ghi `p->trapframe->a0 = 0` | 32. |
| Sau `sret` và `ret` | CPU `a0 = 0`, caller nhận return value | 32, còn giữ trong kernel. |

Hai lần dùng `a0` phục vụ hai giai đoạn khác nhau. Việc ghi kết quả vào trapframe ở dispatcher diễn ra sau khi handler đã đọc xong đối số cần thiết.

### 8.4. Đọc `usertrap()` theo mục đích từng nhóm dòng

Trong [kernel/trap.c](kernel/trap.c), trước tiên hàm xác nhận trap đến từ user, chuyển `stvec` sang handler kernel và lưu `sepc` vào `trapframe->epc`. Nhánh syscall có các dòng trích sau:

```c
if(r_scause() == 8){
  if(killed(p))
    exit(-1);
  p->trapframe->epc += 4;
  intr_on();
  syscall();
}
```

`epc += 4` bỏ qua chính lệnh `ecall`, vì nó dài 4 byte. Nếu trở lại đúng lệnh đó, syscall có thể được gọi lại liên tục. Kernel lưu vị trí trước khi bật lại ngắt để ngắt sau đó không làm mất vị trí của lần gọi đang xử lý. Nếu process đã bị đánh dấu cần kết thúc, nó không tiếp tục syscall như bình thường.

Khi quay ra, `usertrapret()` thiết lập lại `stvec` cho lần vào từ user kế tiếp, chuẩn bị kernel stack/page table cho lần trap sau, đặt `sstatus` để trở lại U-mode và đưa `epc` vào `sepc`. `userret` đổi sang bảng trang user, khôi phục thanh ghi và chạy `sret`. Tiếp đó stub thường chạy `ret` về caller. Trường hợp `exec` thành công có `epc` mới nên không quay lại stub của ảnh chương trình cũ.

### 8.5. Vì sao `sscratch` xuất hiện trong assembly?

Khi vừa vào `uservec`, các thanh ghi vẫn thuộc chương trình user. Muốn lưu chúng ra bộ nhớ lại cần một thanh ghi chứa địa chỉ chỗ lưu. Code cất `a0` tạm vào `sscratch`, dùng `a0` để trỏ `TRAPFRAME`, lưu các thanh ghi khác, rồi lấy lại giá trị cũ của `a0` từ `sscratch` để lưu đúng ô. Đây là cách tạo một chỗ làm việc mà không đánh mất đối số thứ nhất. Mở [kernel/trampoline.S](kernel/trampoline.S), đầu `uservec`; [sách §4.2, tr.45–46][B42].

Các lệnh như `sd a7, 168(a0)` dùng số byte tính từ đầu trapframe. Những số 112 cho `a0` hay 168 cho `a7` khớp thứ tự các trường 64 bit trong `struct trapframe` ở `proc.h`. Thay bố cục cấu trúc đó phải sửa assembly tương ứng. Bài này thêm trường vào `struct proc`, nên không dịch vị trí các thanh ghi trong `struct trapframe`.

Quanh việc đổi `satp` còn có `sfence.vma`. CPU có thể giữ lại kết quả dịch địa chỉ cũ để không phải tra bảng mỗi lần; bộ nhớ đệm đó thường gọi là TLB. Lệnh này giúp đồng bộ việc dùng ánh xạ để code không tiếp tục dùng bản dịch cũ sau thay đổi liên quan. Mở các dòng cạnh `csrw satp` trong [kernel/trampoline.S](kernel/trampoline.S), hoặc `kvminithart()` trong [kernel/vm.c](kernel/vm.c). Đây là lý do đổi page table không chỉ là gán một con trỏ trong C.

<a id="muc-9"></a>

## 9. Lấy đối số và trả dữ liệu: số nguyên khác con trỏ

### 9.1. Các hàm đọc đối số đang có trong repo

| Hàm | Lấy dữ liệu gì? | Có đọc vùng nhớ user không? |
| --- | --- | --- |
| `argraw(n)` | Giá trị thanh ghi đã lưu của đối số n | Không; đọc trapframe của kernel. |
| `argint(n, &x)` | Số nguyên 32 bit | Không; lấy từ `argraw`, lưu vào biến kernel. |
| `argaddr(n, &a)` | Một giá trị 64 bit biểu diễn địa chỉ | Chưa; chưa chứng minh con trỏ hợp lệ. |
| `argstr(n, buf, max)` | Chuỗi từ địa chỉ trong đối số n | Có, qua `fetchstr` và `copyinstr`. |
| `fetchaddr(addr, &value)` | Một giá trị 64 bit nằm tại địa chỉ user | Có, qua `copyin`; dùng khi đọc từng con trỏ của mảng argv. |
| `fetchstr(addr, buf, max)` | Chuỗi kết thúc bằng NUL | Có, qua `copyinstr`. |
| `argfd(...)` | Descriptor và đối tượng file tương ứng | Lấy số rồi kiểm tra trong bảng `ofile`. |

Source: [kernel/syscall.c](kernel/syscall.c), [kernel/sysfile.c](kernel/sysfile.c), `argfd()`; nền tảng [sách §4.4, tr.47–48][B44]. Trong source hiện tại, `fetchstr` trả độ dài chuỗi không tính NUL khi thành công; comment của `argstr` có chỗ ghi “including nul” không khớp đường trả `strlen` này. Khi phân tích cần theo thân hàm thực thi.

### 9.2. Vì sao trace trả 0 qua a0 mà không cần copyout?

Có hai cách “trả dữ liệu”, tùy giao diện:

```text
trace(mask):
  kết quả duy nhất là số trạng thái 0
  → handler return 0 → trapframe.a0 → thanh ghi a0 user

fstat(fd, địa_chỉ_stat):
  cấu trúc stat có nhiều trường
  → copyout vào vùng nhớ user
  đồng thời return 0 hoặc -1 qua a0 để báo thành công/thất bại
```

Không phải mọi kết quả đều cần `copyout`. Syscall trace chỉ nhận số nguyên và trả trạng thái; `copyout` cần thiết khi giao diện yêu cầu ghi vào vùng nhớ do caller chỉ định. Đây là cách hiểu chính xác hướng dẫn ở [đề §5, tr.3](Lab0_System_Call.pdf#page=3).

### 9.3. Theo source `sys_fstat()` → `filestat()`

Trích [kernel/sysfile.c](kernel/sysfile.c):

```c
uint64
sys_fstat(void)
{
  struct file *f;
  uint64 st;
  argaddr(1, &st);
  if(argfd(0, 0, &f) < 0)
    return -1;
  return filestat(f, st);
}
```

Đối số 0 là `fd`, đối số 1 là địa chỉ vùng kết quả. `st` ở đây là **số chứa địa chỉ user**. Trong `filestat()` ở [kernel/file.c](kernel/file.c), biến `struct stat st` lại là **cấu trúc cục bộ trong kernel**; hai biến trùng tên ở hai hàm nhưng khác kiểu và ý nghĩa.

```mermaid
flowchart LR
  U["User: fstat(fd, địa chỉ buf)"] --> S["sys_fstat: lấy địa chỉ và kiểm tra fd"]
  S --> F["filestat: đọc thông tin inode vào struct stat kernel"]
  F --> C["copyout theo page table của caller"]
  C --> B["buf trong vùng nhớ user"]
  C --> R["return 0 hoặc -1 qua a0"]
```

`filestat()` khóa inode, lấy thông tin bằng `stati`, mở khóa rồi gọi `copyout(p->pagetable, addr, (char *)&st, sizeof(st))`. Kernel không ghi trực tiếp `*user_pointer = st` vì cần kiểm tra và dịch địa chỉ đúng process.

### 9.4. `copyin`, `copyout`, `copyinstr` đi qua từng trang

| Hàm | Chiều chép | Dừng khi nào? |
| --- | --- | --- |
| `copyin` | User → kernel | Đủ số byte được yêu cầu hoặc gặp lỗi. |
| `copyout` | Kernel → user | Đủ số byte hoặc gặp lỗi; bản repo còn kiểm tra quyền ghi. |
| `copyinstr` | Chuỗi user → kernel | Gặp `\0`; nếu hết giới hạn mà chưa có NUL thì báo lỗi. |

Ví dụ mô hình: cần chép 20 byte từ một địa chỉ nằm cách cuối trang 10 byte. Hàm phải chép 10 byte ở trang đầu, dịch địa chỉ trang kế tiếp rồi chép 10 byte còn lại. Hai trang ảo liền nhau không nhất thiết nằm liền nhau trong RAM. Nếu trang kế tiếp không hợp lệ, hàm có thể đã chép một phần rồi trả lỗi; không được hiểu các hàm chép này tự rollback dữ liệu đã chép.

`walkaddr()` trong repo kiểm tra địa chỉ thuộc miền dùng được và mục trang có `PTE_V`, `PTE_U`. `copyout()` còn kiểm tra `PTE_W` để không ghi đè trang user chỉ đọc. Không nên nói “argaddr đã kiểm tra con trỏ” hoặc “mọi helper kiểm mọi cờ giống nhau”. Kiểm tra nằm ở đúng các hàm trong [kernel/vm.c](kernel/vm.c).

### 9.5. `exec` cần đọc mảng của các con trỏ

Với `exec("grep", nargv)`, cả tên đường dẫn, mảng `nargv` và từng chuỗi trong mảng đều ở user. Trong [kernel/sysfile.c](kernel/sysfile.c), `sys_exec()`:

1. Lấy địa chỉ mảng đối số bằng `argaddr(1, &uargv)`.
2. Lấy đường dẫn bằng `argstr(0, path, MAXPATH)`.
3. Dùng `fetchaddr(uargv + sizeof(uint64)*i, &uarg)` để đọc con trỏ thứ i trong mảng user.
4. Nếu con trỏ bằng 0 thì kết thúc mảng; nếu không thì cấp vùng kernel và `fetchstr()` chuỗi đó.
5. Gọi `exec(path, argv)` với các bản sao đã nằm trong kernel, rồi giải phóng vùng tạm.

```text
User:
  nargv[0] ──> "grep\0"
  nargv[1] ──> "hello\0"
  nargv[2] ──> "README\0"
  nargv[3] = NULL

Kernel:
  fetchaddr đọc từng mũi tên → fetchstr đọc chuỗi tại đầu mũi tên
  → argv bản kernel → exec nạp ảnh mới → chép argv vào stack user mới
```

Đọc một con trỏ và đọc dữ liệu mà nó trỏ đến là hai thao tác khác nhau. Đây là điểm quan trọng nhất để hiểu vì sao `exec` cần nhiều helper hơn `trace`.

<a id="muc-10"></a>

## 10. `fork`, `exec`, `exit`, `wait`: bốn việc khác nhau

### 10.1. So sánh theo dữ liệu thay đổi

| Thao tác | PID | Bộ nhớ user | `trace_mask` trong bài | Kết quả quan trọng |
| --- | --- | --- | --- | --- |
| `fork()` | Tạo PID con mới | Bản sao cho con ở nhánh hiện tại | Sao chép giá trị cha → con | Cha nhận PID con, con nhận 0; lỗi trả -1 cho cha. |
| `exec()` thành công | Giữ PID | Thay bằng ảnh chương trình mới | Giữ nguyên | Về user tại entry point mới. |
| `exit(status)` | Chuyển sang chờ thu hồi | Chưa thu hồi hết ngay | Không còn ý nghĩa thực thi | Không trở về caller. |
| `wait(&status)` | Caller vẫn cùng PID | Thu hồi tài nguyên của con đã kết thúc | `freeproc` xóa mask của slot con | Caller nhận PID con hoặc -1 nếu không chờ được. |

Đối chiếu giao diện: [sách §1.1, tr.10–12][B11]; source [kernel/proc.c](kernel/proc.c), [kernel/exec.c](kernel/exec.c).

### 10.2. Vòng đời slot trong bảng process

```mermaid
stateDiagram-v2
  UNUSED --> USED: allocproc
  USED --> RUNNABLE: khởi tạo xong
  USED --> UNUSED: khởi tạo lỗi và freeproc
  RUNNABLE --> RUNNING: scheduler chọn
  RUNNING --> RUNNABLE: yield
  RUNNING --> SLEEPING: chờ sự kiện
  SLEEPING --> RUNNABLE: wakeup
  RUNNING --> ZOMBIE: exit
  ZOMBIE --> UNUSED: cha wait và freeproc
```

`ZOMBIE` nghĩa là tiến trình đã kết thúc chạy nhưng còn giữ thông tin để cha biết nó kết thúc thế nào. Nó không phải một tiến trình vẫn dùng CPU trong vòng lặp. `wait()` thu nhận thông tin rồi gọi `freeproc()` để slot có thể dùng lại. Cài đặt mask phải tính tới lần dùng lại này; không được chỉ trông chờ vùng global đã bằng 0 từ lúc boot. [Sách §7.8, tr.79–81][B78]; [kernel/proc.c](kernel/proc.c), `exit`, `wait`, `freeproc`.

### 10.3. Vì sao cần dòng sao chép mask trong fork?

Trích [kernel/proc.c](kernel/proc.c), `fork()`:

```c
*(np->trapframe) = *(p->trapframe);
np->trapframe->a0 = 0;
np->trace_mask = p->trace_mask;
```

`p` là cha, `np` là con. Dòng đầu sao chép cấu trúc trapframe, không sao chép `struct proc` và không chép trường mask nằm bên ngoài. Dòng thứ hai làm cho con thấy `fork()` trả 0. Dòng thứ ba cho con một bản mask riêng có cùng giá trị ban đầu.

Ví dụ mô hình:

| Thời điểm | Mask cha | Mask con |
| --- | --- | --- |
| Cha gọi `trace(32)` | 32 | Chưa có con. |
| Sau `fork()` thành công | 32 | 32. |
| Con gọi `trace(0)` | 32 | 0. |
| Cha đổi mask sau đó | Giá trị cha mới chọn | Vẫn 0. |

Con không giữ con trỏ tới mask của cha. Việc tắt mask của một bên không tắt bên kia. Các con đã tồn tại trước lúc cha bật trace cũng không được tự cập nhật.

### 10.4. Hai đường trở về của fork không đi qua cùng đoạn kernel

Cha gọi `sys_fork` → `fork` → nhận PID con → quay lại `syscall()` → in log. Con lần đầu được scheduler chọn chạy theo `context.ra = forkret`; `forkret()` gọi `usertrapret()`. Nó đã có `a0 = 0` nhưng không đi qua phần in sau `syscalls[num]()` mà cha vừa chạy.

Vì vậy một lần `fork` có thể chỉ tạo dòng `cha: syscall fork -> PID_con`, không có dòng `con: syscall fork -> 0`. Các syscall con tự gọi về sau vẫn được trace theo mask nó đã nhận. Mở `allocproc()`, `fork()`, `forkret()` trong [kernel/proc.c](kernel/proc.c) để chứng minh thay vì suy từ câu “fork trả về hai lần”.

### 10.5. Exec thay những gì để chạy chương trình mới?

Trong [kernel/exec.c](kernel/exec.c), `exec()` mở file chương trình, kiểm tra định dạng ELF, tạo page table mới, nạp các phần mã/dữ liệu, tạo stack và chép các chuỗi argv lên stack mới. ELF là định dạng file chứa thông tin để biết phần mã/dữ liệu cần nạp ở đâu và bắt đầu chạy tại địa chỉ nào.

Chỉ sau khi chuẩn bị thành công, hàm thay `p->pagetable`, `p->sz`, `p->trapframe->epc` và `p->trapframe->sp`, rồi giải phóng ảnh cũ. Nếu lỗi trước bước thay thế, nó thu hồi ảnh mới đang làm dở và để caller nhận -1. Cách làm “chuẩn bị xong mới đổi” tránh phá chương trình cũ trước khi biết chương trình mới có thể chạy.

```text
Trước exec: PID 5, tên trace, page table A, mask 2147483647
                                  |
                 chuẩn bị ELF grep và stack trong page table B
                                  |
Sau thành công: PID 5, tên grep, page table B, mask 2147483647
```

Trích những dòng chốt ảnh mới:

```c
p->pagetable = pagetable;
p->sz = sz;
p->trapframe->epc = elf.entry;
p->trapframe->sp = sp;
proc_freepagetable(oldpagetable, oldsz);
return argc;
```

`return argc` đưa số đối số vào `a0` để chương trình mới nhận được `main(argc, argv)`; `a1` đã được đặt tới mảng argv trên stack mới. Vì thế `exec -> 3` cho `grep hello README` là bình thường. Kernel handler có trả về dispatcher, nhưng chương trình user cũ không chạy tiếp sau `exec` thành công. [Sách §3.8, tr.40–41][B38], và chú thích trực tiếp trong `kernel/exec.c`.

<a id="muc-11"></a>

## 11. Bitmask: tự tính để không học thuộc số

Đánh số bit từ phải sang trái, bắt đầu từ 0. `SYS_read = 5` nên bit chọn read nằm ở vị trí 5:

```text
Vị trí bit:       7 6 5 4 3 2 1 0
Mask 32:          0 0 1 0 0 0 0 0
1U << SYS_read:   0 0 1 0 0 0 0 0
AND:              0 0 1 0 0 0 0 0   → khác 0 → in read

1U << SYS_exec:   1 0 0 0 0 0 0 0
AND với mask 32:  0 0 0 0 0 0 0 0   → bằng 0 → không in exec
```

| Muốn theo dõi | Cách tính | Số dùng ở CLI |
| --- | --- | --- |
| Không syscall nào | 0 | `0` |
| `fork` | `1U << 1` | `2` |
| `read` | `1U << 5` | `32` |
| `exec` | `1U << 7` | `128` |
| `open` | `1U << 15` | `32768` |
| `exec` và `open` | `(1U << 7) \| (1U << 15)` | `32896` |
| `close` | `1U << 21` | `2097152` |
| `read` và `close` | `(1U << 5) \| (1U << 21)` | `2097184` |
| Chính `trace` | `1U << 22` | `4194304` |
| 31 bit thấp | `2^31 - 1` | `2147483647` |

“Tất cả” trong ví dụ cuối nghĩa là các syscall hiện có đều nằm trong các bit được bật, không phải một số thần kỳ tự hỗ trợ mọi syscall sẽ thêm trong tương lai. Bit 0 cũng bật nhưng syscall số 0 không hợp lệ ở dispatcher.

`int`/`unsigned int` có 32 bit trên môi trường của repo; `long`, con trỏ và `uint64` có 64 bit. `1U` làm phép dịch trên số không dấu. Nếu `num >= 32`, dịch `1U << num` không hợp lệ trong C; cần đổi thiết kế mask và cả giao diện nếu mở rộng đến đó. Cài đặt hiện có số hiệu tối đa 22 nên không gặp trường hợp ấy.

Các phép toán giúp hiểu hoặc mở rộng: bật bit `mask | bit`, tắt bit `mask & ~bit`, kiểm tra `mask & bit`. Tuy nhiên syscall đang cài thực hiện **gán mask mới**, không tự OR với mask cũ. `trace(32)` rồi `trace(128)` trong cùng process chỉ còn theo dõi exec. Source: [kernel/sysproc.c](kernel/sysproc.c), `sys_trace()`; [kernel/syscall.h](kernel/syscall.h).

<a id="muc-12"></a>

## 12. Từ từng yêu cầu đến từng phần code đã thêm

### 12.1. Nối tên hàm user với một số hiệu kernel

```c
// kernel/syscall.h
#define SYS_trace 22

// user/user.h
int trace(int);
```

Trong [user/usys.pl](user/usys.pl) có `entry("trace");`; khi build, hàm `entry` sinh nhãn toàn cục `trace`, nạp `SYS_trace` vào `a7`, chạy `ecall`, rồi `ret`.

Prototype làm compiler biết kiểu lời gọi. Stub cung cấp mã thực thi để linker tìm thấy. Số hiệu làm user và kernel cùng hiểu lời yêu cầu là gì. Thiếu một trong ba thì vấn đề xuất hiện ở giai đoạn khác nhau: lỗi biên dịch, lỗi liên kết hoặc lỗi chọn syscall lúc chạy.

### 12.2. Có chỗ giữ mask và quy tắc tạo/thu hồi

Trong [kernel/proc.h](kernel/proc.h) thêm `int trace_mask;` vào nhóm dữ liệu riêng. Trong [kernel/proc.c](kernel/proc.c):

```c
// allocproc và freeproc:
p->trace_mask = 0;

// fork:
np->trace_mask = p->trace_mask;
```

Lý do: slot có thể tái sử dụng, nên process mới phải bắt đầu từ trạng thái xác định. Gán ở `allocproc` bảo đảm điều đó; xóa thêm ở `freeproc` giúp slot đã thu hồi không còn trạng thái cũ. Hai lần gán 0 là lựa chọn cài đặt, không phải đề yêu cầu bắt buộc phải có cả hai. Kế thừa chỉ xảy ra khi `fork` chủ động sao chép.

### 12.3. Handler nhỏ vì công việc của trace chỉ là đặt cấu hình

Trích [kernel/sysproc.c](kernel/sysproc.c):

```c
uint64
sys_trace(void)
{
  int mask;
  argint(0, &mask);
  myproc()->trace_mask = mask;
  return 0;
}
```

| Dòng | Dữ liệu và lý do |
| --- | --- |
| `uint64 sys_trace(void)` | Cùng kiểu với các handler trong bảng dispatcher. Đối số user ở trapframe nên tham số C là `void`. |
| `int mask` | Biến tạm nhận số nguyên 32 bit. |
| `argint(0, &mask)` | Đọc đối số đầu tiên, tức giá trị `a0` đã lưu. |
| `myproc()->trace_mask = mask` | Chọn đúng process đang gọi rồi thay cấu hình của nó. |
| `return 0` | Thông báo handler thực hiện thành công; dispatcher sẽ đưa kết quả về user. |

Handler không chạy `grep` và không in mọi syscall ở đây. Nó chỉ đặt cấu hình để điểm xử lý chung dùng về sau.

### 12.4. Nối handler vào dispatcher và in đúng thời điểm

Trong [kernel/syscall.c](kernel/syscall.c) thêm khai báo `extern uint64 sys_trace(void);`, mục `[SYS_trace] sys_trace` vào bảng `syscalls`, và bảng `syscall_names` cho các syscall 1–22. Mọi tên phải ứng đúng số hiệu; bảng tên không tự suy ra từ tên hàm C lúc chạy.

Trích phần xử lý chính:

```c
num = p->trapframe->a7;
if(num > 0 && num < NELEM(syscalls) && syscalls[num]) {
  p->trapframe->a0 = syscalls[num]();
  if(p->trace_mask & (1U << num))
    printf("%d: syscall %s -> %ld\n", p->pid, syscall_names[num],
           (long)p->trapframe->a0);
} else {
  printf("%d %s: unknown sys call %d\n", p->pid, p->name, num);
  p->trapframe->a0 = -1;
}
```

`NELEM` lấy số phần tử mảng. Ba điều kiện đầu chặn số âm/0, chỉ số vượt mảng và ô chưa có handler. `syscalls[num]()` hoàn tất trước khi in để có kết quả thực. Kiểm tra mask **sau** handler giúp `trace` tự được in nếu mask mới bật bit của nó, và giúp `trace(0)` tắt log ngay.

`%d` in PID; `%s` in tên; `%ld` đọc một giá trị dài 64 bit trên nền này. Kết quả `-1` từ handler được mang qua `uint64` dưới dạng mẫu bit; ép `(long)` để hiển thị có dấu. Kernel `printf` của repo hỗ trợ `%ld`; không mặc định rằng mọi bản xv6 cũ đều hỗ trợ giống nhau. Nếu thêm syscall mới phải thêm tên và xem lại giới hạn bitmask.

### 12.5. Chương trình `trace.c`: bỏ hai đối số đầu rồi exec

Mô hình mảng đối số trước/sau:

| Chỉ số | `argv` của trace | `nargv` chuyển cho grep |
| --- | --- | --- |
| 0 | `"trace"` | `"grep"` |
| 1 | `"32"` | `"hello"` |
| 2 | `"grep"` | `"README"` |
| 3 | `"hello"` | NULL |
| 4 | `"README"` | — |
| 5 | NULL | — |

Trích phần cốt lõi từ [user/trace.c](user/trace.c), bỏ các nhánh báo lỗi đã có trong source:

```c
trace(atoi(argv[1]));
for(i = 2; i < argc; i++){
  nargv[i-2] = argv[i];
}
nargv[argc-2] = 0;
exec(nargv[0], nargv);
```

Vòng lặp sao chép **con trỏ**, không chép từng ký tự chuỗi. Các chuỗi cũ vẫn còn trong ảnh user lúc kernel đọc đối số cho exec. `nargv[argc-2] = 0` là con trỏ kết thúc mảng; không được nhầm nó với byte `'0'` trong chuỗi.

Điều kiện `argc - 2 < MAXARG` bảo đảm mảng `nargv[MAXARG]` còn một ô chứa NULL. Nhánh kiểm tra đầu vào cũng bảo đảm có mask và tên lệnh. Khi `exec` thất bại, chương trình ghi lỗi vào descriptor 2 và `exit(1)`; sau `exec` thành công thì các dòng đó không chạy.

**Giới hạn thật của CLI hiện tại:** kiểm tra mask mới xét ký tự đầu là chữ số rồi dùng `atoi` của xv6. Nó chưa kiểm tra toàn chuỗi hoặc tràn số; `32abc` có thể được đọc thành 32. Các ví dụ số hợp lệ trong đề chạy được, nhưng khi trình bày không nên khẳng định đã xử lý mọi đầu vào. Kernel `sys_trace` cũng chưa từ chối mask âm; một chương trình C gọi trực tiếp `trace(-1)` sẽ có hành vi khác với CLI từ chối dấu `-` ở ký tự đầu.

### 12.6. Đưa chương trình vào đĩa xv6

Trong [Makefile](Makefile) thêm `$U/_trace` vào `UPROGS`. Target `fs.img` phụ thuộc các chương trình đó rồi chạy `mkfs/mkfs`; tên file trong đĩa được bỏ dấu `_` đầu bởi [mkfs/mkfs.c](mkfs/mkfs.c). Vì thế lệnh trong xv6 là `trace`, không phải `_trace`.

Tổng cộng, các tệp triển khai được thay đổi là: `Makefile`, `kernel/proc.c`, `kernel/proc.h`, `kernel/syscall.c`, `kernel/syscall.h`, `kernel/sysproc.c`, `user/trace.c`, `user/user.h`, `user/usys.pl`. Trap và bộ nhớ đã có cơ chế cần thiết, nên chúng là phần phải hiểu để giải thích, dù không cần thay đổi cho tính năng trace này.

<a id="muc-13"></a>

## 13. `grep` đọc file thế nào và vì sao có các kết quả đó?

### 13.1. Descriptor, file đang mở và inode là ba thứ khác nhau

| Tên | Hiểu đơn giản | Chỗ thấy trong source |
| --- | --- | --- |
| File descriptor, viết tắt fd | Số nguyên dùng để chọn một ô trong bảng file của process | `p->ofile[fd]` trong [kernel/proc.h](kernel/proc.h). |
| `struct file` | Trạng thái một file đang mở: loại, quyền đọc/ghi, vị trí đọc hiện tại, số tham chiếu | [kernel/file.h](kernel/file.h). |
| Inode | Thông tin nhận diện và dữ liệu quản lý file trên hệ thống tệp | `struct inode` trong [kernel/file.h](kernel/file.h), code [kernel/fs.c](kernel/fs.c). |

```mermaid
flowchart LR
  G["grep gọi read với fd = 3"] --> O["proc.ofile[3]"]
  O --> F["struct file: readable, off, ip"]
  F --> I["inode của README: size, nơi chứa dữ liệu"]
  I --> C["buffer cache / đĩa ảo khi cần"]
  C --> U["copyout dữ liệu vào buf của grep"]
```

Fd là số riêng trong mỗi process, không phải địa chỉ RAM và không phải PID. Với phiên shell thường gặp, `init` đã tạo fd 0/1/2 cho console và các process con kế thừa chúng; `open("README", ...)` chọn ô trống đầu tiên nên thường trả 3. Hai process có thể cùng dùng fd 3 nhưng trỏ file khác nhau. Khi `fork`, các ô có thể cùng trỏ tới một `struct file` được tăng số tham chiếu, nên vị trí file có thể được chia sẻ giữa cha/con. Điều đó khác với `trace_mask`, vốn là bản sao số nguyên riêng.

Tham khảo [sách §1.2, tr.13–15][B12] và [§8.13, tr.97–98][B813]; source `fdalloc()`, `sys_open()` trong [kernel/sysfile.c](kernel/sysfile.c), `filedup()` trong [kernel/file.c](kernel/file.c).

### 13.2. Theo một lần `read` xuyên xuống phần file

```text
grep: read(fd, buf + m, số byte còn chỗ)
  → stub read, a7 = SYS_read
  → trap → syscall
  → sys_read: argfd(0), argaddr(1), argint(2)
  → fileread: chọn xử lý file thường / thiết bị / pipe
  → với README: readi ở vị trí f->off
  → lấy block qua bread, chép về vùng user, trả số byte thực
  → fileread tăng f->off nếu đã đọc được byte
  → syscall ghi return value, in trace nếu bit read bật
  → grep nhận n và xử lý các dòng
```

Mở [kernel/sysfile.c](kernel/sysfile.c), `sys_read()`; [kernel/file.c](kernel/file.c), `fileread()`; [kernel/fs.c](kernel/fs.c), `readi()`. File đang ở buffer cache có thể không cần một lần truy cập đĩa vật lý mới cho mỗi syscall. Vì thế “một `read` = một lần đọc đĩa” là suy luận không đúng.

`readi` giới hạn số byte bởi kích thước file. Nếu chỉ còn 298 byte mà caller xin 961, nó trả 298. `read` trả số byte **thực sự đọc**, không hứa luôn trả đúng số byte yêu cầu. File thường có `off` ở cuối thì lần đọc với độ dài dương trả 0, nghĩa là EOF. Các loại pipe/console có điều kiện chờ và kết thúc riêng; không dùng ví dụ file thường để suy mọi thiết bị hoạt động giống nhau.

### 13.3. Tính từng lượt đọc của README trong repo

Đoạn quan trọng từ [user/grep.c](user/grep.c):

```c
char buf[1024];
// ... bên trong grep():
while((n = read(fd, buf+m, sizeof(buf)-m-1)) > 0){
  m += n;
  buf[m] = '\0';
  // tìm các dòng hoàn chỉnh kết thúc bằng '\n' và xét pattern
  // phần đuôi chưa có '\n' được memmove về đầu buf
}
```

`m` lúc bắt đầu một lượt là số byte chưa xử lý hết từ lượt trước. Cần giữ lại chúng vì một dòng có thể nằm vắt qua hai lần đọc. `-1` chừa chỗ cho byte `\0`, để các hàm chuỗi không đọc quá vùng dữ liệu hợp lệ.

Bảng dưới đã đối chiếu với byte của [README](README) hiện tại và mô phỏng cách giữ đuôi của `grep`:

| Lượt | Đuôi giữ lại trước đọc (`m`) | Số byte xin: `1024 - m - 1` | File trả về | Tổng byte đã đọc từ file | Đuôi sau xử lý dòng |
| --- | --- | --- | --- | --- | --- |
| 1 | 0 | 1023 | 1023 | 1023 | 52 |
| 2 | 52 | 971 | 971 | 1994 | 62 |
| 3 | 62 | 961 | 298 | 2292 | 0 |
| 4 | 0 | 1023 | 0 | 2292 | — |

Tổng `1023 + 971 + 298 = 2292`, đúng kích thước file hiện tại. Mẫu trong PDF dùng nội dung khác nên số byte khác. Việc `grep hello README` không in kết quả là vì file này không có dòng khớp `hello`; các dòng `syscall read` ở lệnh trace là kernel in ra để theo dõi, không phải các dòng tìm thấy.

Nếu thay nội dung file, số byte và thậm chí số lần đọc có thể đổi. Chạy `make fs.img`/`make qemu` để Makefile cập nhật ảnh đĩa khi nguồn thay đổi; đang chạy một QEMU với ảnh đĩa cũ thì không tự thấy file máy chủ mới.

`grep` trong xv6 còn có giới hạn cố ý đơn giản: bộ đệm 1024 byte và xử lý dựa trên newline. Với một dòng quá dài, chỗ trống có thể về 0; với dòng cuối không có newline, code này không xử lý đuôi giống mọi grep đầy đủ. Cần hiểu trường hợp file bình thường của đề trước; không tuyên bố trace sửa những giới hạn của grep.

<a id="muc-14"></a>

## 14. Đọc toàn bộ output bằng trạng thái của một process

### 14.1. Khi mask chỉ có read

```text
$ trace 32 grep hello README
3: syscall read -> 1023
3: syscall read -> 971
3: syscall read -> 298
3: syscall read -> 0
```

Đây là output đã quan sát trước đó trong repo. PID 3 là process lần lượt chạy ảnh `trace` rồi ảnh `grep`. `trace` số 22, `exec` số 7, `open` số 15, `close` số 21 đều có bit tắt trong mask 32, nên vẫn hoạt động bình thường nhưng không được in. Trace chỉ thay việc quan sát; nó không ngăn các syscall có bit tắt thực hiện.

### 14.2. Khi bật 31 bit thấp

| Dòng quan sát | Giải thích trực tiếp từ source |
| --- | --- |
| `5: syscall trace -> 0` | Handler đặt mask mới; bit 22 bật; trạng thái thành công là 0. |
| `5: syscall exec -> 3` | Ba đối số `grep`, `hello`, `README` được đưa cho ảnh mới. |
| `5: syscall open -> 3` | Descriptor trống đầu tiên trong tình huống này là 3. |
| Các dòng `read` | Số byte thực đọc, theo bảng ở mục 13. |
| `5: syscall close -> 0` | Grep đóng fd; handler báo thành công. |

Hai số 3 của exec và open tình cờ giống nhau, nhưng một số là `argc`, số còn lại là fd. Không có dòng `write` của grep vì không tìm thấy dòng cần xuất. Kernel `printf` dùng để trace không chạy qua syscall `write` của user, nên không tạo vòng trace đệ quy.

Không có `exit` vì `sys_exit()` gọi `exit()` và không quay lại đoạn code in phía sau handler. Tương tự, không nên yêu cầu một dòng return trace cho một syscall đã bị kết thúc tiến trình giữa chừng và không còn quay lại dispatcher. Mở [kernel/sysproc.c](kernel/sysproc.c), `sys_exit()` và [kernel/proc.c](kernel/proc.c), `exit()`.

### 14.3. Vì sao shell và lệnh grep kế tiếp không bị trace?

```mermaid
flowchart TB
  S["Shell: mask 0"] -->|"fork lần 1"| T["Con A: bắt đầu mask 0"]
  T --> A["Chạy trace: đặt mask 32"]
  A --> G["exec grep: vẫn con A, mask 32"]
  G --> E["exit; shell wait thu hồi"]
  S -->|"fork lần 2"| N["Con B chạy grep trực tiếp: mask 0"]
```

Việc con A đặt mask không ghi vào mask của shell. Khi shell tạo con B, nó sao chép mask 0 của shell. Trong source shell hiện tại, một dòng lệnh rỗng cũng có thể đi qua việc tạo con rồi con thoát; vì vậy khoảng nhảy PID không phải lỗi trace. PID cho biết lịch sử cấp tiến trình, không cần liên tiếp giữa hai output bạn đang quan tâm.

<a id="muc-15"></a>

## 15. Chờ, chuyển tiến trình và khóa liên quan đến trace ra sao?

### 15.1. Syscall không đồng nghĩa chuyển sang process khác

Khi process P thực hiện syscall, kernel có thể phục vụ P và quay về P ngay. Nếu syscall cần chờ I/O, nó có thể đánh dấu P ngủ, nhường CPU cho process Q, rồi tiếp tục phục vụ P sau khi sự kiện tới. **Đổi mức quyền** là user → kernel; **đổi process đang chạy** là P → Q. Hai việc có liên quan nhưng không phải lần nào cũng xảy ra cùng nhau.

Trong [kernel/proc.c](kernel/proc.c), `scheduler()` tìm process `RUNNABLE`, đặt nó `RUNNING`, cập nhật `c->proc`, gọi `swtch()` để chạy. `sleep()`/`wakeup()` giúp không phải liên tục hỏi “đĩa đã xong chưa”; `yield()` cho process nhường CPU. Nền tảng: [sách §§7.1–7.6, tr.71–79][B7].

| Cấu trúc | Thuộc về ai? | Vì sao trace quan tâm? |
| --- | --- | --- |
| `struct cpu` | Một CPU/hart | `c->proc` cho biết process CPU đang phục vụ. |
| `struct proc` | Một process | PID/mask không thay chỉ vì process được chạy trên CPU khác. |
| `trapframe` | Process | Đối số/kết quả user còn giữ qua lúc process tạm dừng. |

`myproc()` tạm tắt ngắt khi đọc CPU hiện tại và `c->proc`, rồi khôi phục trạng thái ngắt. Tắt ngắt cục bộ ở một CPU không khóa mọi CPU khác. Xem [kernel/proc.c](kernel/proc.c), `myproc()`, `mycpu()`; [sách §7.4, tr.74–75][B74].

### 15.2. Vì sao có khóa và vì sao mask không có khóa riêng?

Một lỗi tranh chấp xảy ra khi hai CPU cùng sửa dữ liệu chung và kết quả phụ thuộc ai xen vào thời điểm nào. Ví dụ hai CPU cùng cấp PID phải thống nhất ai lấy số trước. `pid_lock` bảo vệ `nextpid`; `p->lock` giúp không có hai scheduler cùng nhận một process đang chờ chạy. Khóa cho phép code giữ một quy tắc đúng trong lúc dữ liệu đang được cập nhật. [Sách Chương 6, §§6.1–6.3, tr.59–64][B6].

`trace_mask` nằm trong nhóm dữ liệu riêng của process. Với xv6 hiện tại, một process không thực thi đồng thời trên hai CPU, handler sửa mask của chính process đó, và con được chép mask trước khi công bố `RUNNABLE`. Bởi vậy không cần thêm một khóa toàn cục cho mask. Mảng `proc[NPROC]` thực tế là biến global, nhưng **mỗi ô có mask riêng**. Vấn đề của “mask global” là một số mask dùng chung cho mọi process, không phải mọi dữ liệu có nơi lưu global đều sai.

Khi thêm khóa tùy tiện còn có thể gây chờ nhau mãi: code thứ nhất giữ khóa A chờ B, code thứ hai giữ B chờ A. Sách gọi đó là *deadlock*. Vì vậy phải xem khóa đang giữ trước khi gọi hàm khác, nhất là trước khi ngủ hoặc in. Trace hiện được in sau khi handler trả về; không bọc toàn bộ dispatcher bằng một khóa proc mới. [Sách §6.4, tr.64–65][B64].

### 15.3. In log cũng làm thay đổi thời gian chạy

Kernel `printf` có khóa `pr.lock` để các lần kernel printf thông thường không trộn ký tự của nhau. Nhưng thứ tự các dòng của nhiều process còn phụ thuộc lịch chạy; đường echo console và output user cũng có thể xuất chữ xen vào thời gian quan sát. In nhiều dòng tốn CPU và thời gian UART, nên trace không phải công cụ đo thời gian không gây ảnh hưởng.

Trong [kernel/printf.c](kernel/printf.c), `printf` gọi `consputc`; ở [kernel/console.c](kernel/console.c), nó dùng đường UART kernel. `printf` user ở [user/printf.c](user/printf.c) là code khác, có gọi `write`. Đây là nguồn gốc việc trace không tự tạo syscall write lặp vô hạn. Có thể đọc bổ trợ [sách §5.2, tr.54–55][B52].

<a id="muc-16"></a>

## 16. Kiểm chứng hiểu biết bằng cách chạy và quan sát

### 16.1. Dùng đúng nơi để gõ lệnh

Trên máy chủ, trong thư mục repo:

```sh
make qemu
```

Trong shell xv6 vừa khởi động:

```text
trace 32 grep hello README
trace 2147483647 grep hello README
grep hello README
trace 2 usertests forkforkfork
```

Đã chạy các trường hợp này trước khi viết tài liệu: ba trường hợp đầu đúng loại syscall cần in, trường hợp `forkforkfork` có log từ con và kết thúc `ALL TESTS PASSED` cho lần chạy test được chọn. Đây không phải tuyên bố đã chạy toàn bộ `usertests` hoặc đạt mọi mục của `make grade`. Build bằng `make -j2 fs.img` và kernel qua `make qemu` cũng đã thành công. Thoát QEMU bằng `Ctrl-a`, sau đó `x` khi đã quan sát xong.

### 16.2. Mỗi phép thử chứng minh một yêu cầu khác nhau

| Trường hợp | Chứng minh điều gì? | Tình trạng |
| --- | --- | --- |
| Mask 32 | Chọn read, bỏ qua log syscall khác | Đã chạy. |
| Mask 2147483647 | Bật trace ngay cho chính trace, giữ qua exec, đúng tên và return | Đã chạy. |
| Grep trực tiếp | Cấu hình không lan vào shell/lệnh khác | Đã chạy sau các lệnh trace. |
| Forkforkfork | Con kế thừa, nhiều PID, in được -1 khi fork thất bại | Đã chạy. |
| Mask 0 | Tắt mọi log | Bài luyện thêm; chưa xác nhận trong lần soạn tài liệu này. |
| Mask 2097184 | Chọn kết hợp read và close | Bài luyện thêm. |
| `trace 128 no_such_program` với tên không tồn tại | Exec trả -1 và công cụ báo lỗi | Bài luyện thêm. |
| Con đổi mask, cha không đổi | Bản sao cấu hình độc lập | Có thể kiểm bằng chương trình nhỏ; suy ra từ source, chưa chạy test riêng. |

`grade-lab-syscall` của repo có test trace, nhưng còn có `attack`, câu trả lời và thời gian thuộc bài MIT khác. Khi diễn giải điểm phải xem test nào liên quan PDF; không sửa grader để biến phần chưa làm thành kết quả đạt. [Đề §7, tr.5](Lab0_System_Call.pdf#page=5) vẫn chỉ ghi trace 10 điểm.

### 16.3. Bảng bất biến để review code

“Bất biến” ở đây chỉ có nghĩa là một điều phải luôn đúng ở thời điểm tương ứng:

| Thời điểm | Điều phải đúng | Sai thì hậu quả gì? |
| --- | --- | --- |
| Cấp process xong | Mask có giá trị ban đầu xác định | Process mới có thể trace nhầm. |
| Trước con `RUNNABLE` | Mask con đã được sao chép theo yêu cầu | Con chạy trước khi nhận đúng cấu hình. |
| Trước gọi bảng handler | `num` hợp lệ và handler tồn tại | Đọc ngoài mảng/gọi NULL. |
| Sau handler | `a0` chứa return value | Log hoặc kết quả user sai. |
| Lúc xét mask | Phép dịch nằm trong bề rộng kiểu | Hành vi phép dịch không xác định. |
| Lúc exec | Mảng argv kết thúc bằng NULL và chưa bị tràn | Kernel đọc thiếu/sai đối số hoặc từ chối. |
| Lúc lấy con trỏ user | Dùng helper và xử lý mã lỗi | Lỗi bộ nhớ có thể gây hỏng kernel. |

<a id="muc-17"></a>

## 17. Dùng GDB để thấy điều code đang làm

Phần này là hướng dẫn học bổ trợ từ [MIT Lab, Using gdb][MITGDB], [GDB Guidance][GDB] và source Makefile. Các lệnh dưới là quy trình để nhóm tự chạy; tài liệu không gán một giá trị đo được cho một phiên GDB chưa thực hiện.

### 17.1. Hai cửa sổ có hai nhiệm vụ

Trong cửa sổ thứ nhất, từ gốc repo:

```sh
make CPUS=1 qemu-gdb
```

Chọn một CPU giúp theo dõi dễ hơn. QEMU khởi động ở trạng thái chờ debugger. Xem cổng GDB trong lệnh QEMU được in ra hoặc file `.gdbinit` mà Makefile tạo; không mặc định mọi máy đều dùng cổng 1234.

Ở cửa sổ thứ hai, dùng GDB có hỗ trợ RISC-V, ví dụ nếu máy có `gdb-multiarch`:

```sh
gdb-multiarch -nx kernel/kernel
```

`-nx` bỏ tự nạp file cấu hình; ta sẽ kết nối rõ ràng. Trong GDB:

```text
set architecture riscv:rv64
target remote localhost:PORT
break syscall
continue
```

Thay `PORT` bằng số cổng thực, không gõ nguyên chữ đó. Có thể dùng `riscv64-unknown-elf-gdb` hoặc GDB RISC-V khác phù hợp đã cài. Đây là chương trình hỗ trợ debug trên máy chủ, không phải lệnh gõ vào shell xv6.

### 17.2. Dừng ở syscall để kiểm chứng thay vì học thuộc

| Lệnh/việc làm trong GDB | Quan sát cần hiểu |
| --- | --- |
| `bt` | Chuỗi hàm gọi; trên đường user, `syscall` được gọi từ `usertrap`. |
| `next` tới sau dòng khởi tạo `p` | Tránh đọc biến cục bộ khi nó chưa được gán. |
| `print p->trapframe->a7` | Số hiệu syscall, tra lại `kernel/syscall.h`. |
| `print p->trapframe->a0` | Đối số đầu khi chưa gọi handler; kết quả khi đã chạy qua dòng gán kết quả. |
| `print p->pid`, `print p->name` | Process đang gọi, không phải process mà ta đoán từ terminal. |
| `print p->trace_mask` | Cấu hình đang giữ trong kernel. |
| `print/x $sstatus` | Xem mức quyền trước qua bit SPP; với trap user trước đó, bit đó là 0. |

Lần syscall đầu từ `initcode.S` theo source là `SYS_exec = 7`; `a0` lúc đó là địa chỉ đường dẫn `/init`, không phải mask 32. Đừng dùng ví dụ trace để suy mọi lần vào `syscall` đều có cùng giá trị.

Để quan sát riêng bật trace, tắt breakpoint bắt mọi syscall bằng `disable <số breakpoint>` lấy từ `info breakpoints`, đặt `break sys_trace`, rồi `continue`. Ở cửa sổ QEMU gõ `trace 32 grep hello README`. Trong GDB, dùng `next` để đi qua `argint`, xem biến `mask`; đi qua phép gán rồi dùng `finish` để trở lại dispatcher, xem mask và kết quả. Compiler tối ưu có thể khiến vài biến báo không còn giá trị để hiển thị; khi đó nhìn trapframe và đoạn assembly liên quan.

`next` chạy qua một lời gọi hàm; `step` đi vào hàm; `stepi` đi một lệnh máy; `continue` chạy đến điểm dừng tiếp theo. Tham khảo [Using the GNU Debugger, các slide Stepping/Running/Breakpoints, PDF tr.15–26][GDBSLIDES]. Slide này dùng ví dụ x86 cũ; tên thanh ghi và địa chỉ ví dụ của nó không được dùng thay cho source RISC-V hiện tại.

### 17.3. Đọc lỗi theo giai đoạn

| Biểu hiện | Kiểm tra trước tiên |
| --- | --- |
| Không biết hàm trace khi compile | Prototype trong `user/user.h`. |
| `undefined reference to trace` khi link | Stub được sinh chưa, có `entry("trace")` và `usys.o` chưa. |
| Shell báo không exec được trace | `_trace` đã được build, có trong `UPROGS`, `fs.img` đã cập nhật chưa. |
| Kernel báo unknown sys call | Số hiệu trong `a7`, `SYS_trace`, bảng `syscalls`. |
| Trace in sai syscall | Dùng `&` bit đúng chưa; bảng tên có cùng chỉ số chưa. |
| Chỉ cha in, con không in | Dòng sao chép mask trong `fork`. |
| Lệnh sau bị trace ngoài ý muốn | Mask global dùng chung hoặc slot proc không được khởi tạo. |
| In một số âm rất lớn thành số dương | Cách giải thích signed/unsigned và định dạng printf. |
| Treo khi chờ/khóa | Stack bằng GDB, các khóa đang giữ, trạng thái proc. |

`panic` là kernel phát hiện tình huống không thể tiếp tục theo cách hiện tại. `sepc` cho biết lệnh ở đâu; `scause` cho biết loại lỗi; `stval` thường chứa thông tin liên quan như địa chỉ gây lỗi. Tra `kernel/kernel.asm` hoặc dùng GDB để tìm source, không chép một địa chỉ trong ví dụ MIT rồi giả sử nó vẫn đúng sau build khác. Bài luyện của MIT cố ý đọc địa chỉ 0 trong kernel để quan sát lỗi; với page table kernel hiện tại vùng đó không được ánh xạ. Đây là bài debug minh họa, không phải thay đổi cần giữ trong bài trace.

<a id="muc-18"></a>

## 18. Các kiến thức bổ trợ cần nắm để nối bài này với hệ điều hành

### 18.1. Cấp bộ nhớ và giới hạn tài nguyên

`kalloc()` của kernel cấp một trang 4096 byte, `kfree()` trả trang về danh sách trống. Nó khác `malloc()` user, vốn phục vụ nhu cầu cấp vùng nhớ của chương trình user. `allocproc()` có thể thất bại vì không có slot hoặc không cấp được trang trapframe/page table; `fork()` cũng có thể lỗi khi sao chép bộ nhớ. Không được giải thích mọi `fork -> -1` chỉ bằng một nguyên nhân duy nhất.

Trong [kernel/param.h](kernel/param.h), `NPROC = 64` giới hạn số slot process, `MAXARG = 32` là kích thước các mảng đối số liên quan exec, `NOFILE = 16` là số ô descriptor mỗi process. Các giá trị này là của repo hiện tại. Tham khảo [sách §§3.4–3.5, tr.37–38][B34] và [kernel/kalloc.c](kernel/kalloc.c).

Xv6 ở nhánh lab có những `#ifdef`/`#ifndef LAB_SYSCALL` để phục vụ bài khác, ví dụ một số bước điền dữ liệu vào trang được tắt trong [kernel/kalloc.c](kernel/kalloc.c). Vì vậy phải đọc cấu hình build và các nhánh tiền xử lý trước khi khẳng định một trang mới luôn được khởi tạo theo cùng cách ở mọi bản xv6. Điều này không thay cơ chế lưu mask của trace.

### 18.2. Pipe và descriptor giúp ghép chương trình

Pipe là vùng trung gian để một process ghi và process khác đọc. Nó dùng giao diện `read`/`write` tương tự file nhưng không có nghĩa dữ liệu luôn nằm trên đĩa. Ví dụ shell xử lý `a | b` bằng pipe, fork và sắp lại descriptor để đầu ra của a trở thành đầu vào của b. Trong `fileread()`, loại `FD_PIPE` gọi `piperead()` còn file thường gọi `readi()`.

Khi bật trace cho một shell con, các process mà nó fork có thể cùng phát log theo mask kế thừa. Khi bật trace riêng cho một chương trình ở một phía pipe, phạm vi theo dõi đi theo cây process thực tế chứ không tự bao trùm toàn bộ chuỗi lệnh. Xem [user/sh.c](user/sh.c), nhánh `PIPE`; [kernel/pipe.c](kernel/pipe.c); [sách §1.3, tr.16–17][B13].

### 18.3. File system, cache và ghi nhật ký

Tên file được tìm qua thư mục tới inode; inode cho biết dữ liệu nằm ở các block nào. Buffer cache giữ block đang dùng trong RAM để giảm thao tác đĩa. Với thao tác sửa file, phần ghi nhật ký của xv6 giúp phục hồi một nhóm cập nhật khi hệ thống dừng giữa chừng. Nó là nhiệm vụ của `kernel/log.c`, không phải log trace đang in ra console.

Trong bài này, chỉ cần đi tới các tầng đọc để hiểu kết quả `grep`; nhưng phải phân biệt **trace log** (dòng chẩn đoán) với **filesystem log** (cơ chế bảo toàn cập nhật đĩa). Xem [sách §§8.1–8.5, tr.85–90][B8], [kernel/fs.c](kernel/fs.c), [kernel/bio.c](kernel/bio.c), [kernel/log.c](kernel/log.c).

### 18.4. Bài tập cuối Chương 2 và sysinfo liên hệ gì?

[Sách §2.9, tr.30][B29] nêu bài thêm syscall trả lượng bộ nhớ còn trống. Liên hệ với trace: vẫn cần số hiệu, stub, handler và dispatcher; phần xử lý bên trong thay bằng thu thập dữ liệu bộ nhớ. Trang MIT có bài `sysinfo` mở rộng với bộ nhớ trống và số process đang dùng. Đó là ví dụ dùng con trỏ kết quả và `copyout`, tương tự luồng `fstat` đã phân tích.

Muốn tính bộ nhớ trống theo cách đơn giản của xv6 phải đi qua danh sách trang trống trong `kalloc.c` dưới khóa thích hợp; muốn đếm process phải xác định `state != UNUSED` và đọc trạng thái theo quy tắc khóa. Thu hai con số ở hai thời điểm không tự tạo một ảnh chụp tuyệt đối đồng thời của hệ thống. Đây là bài học về dữ liệu có thể đổi trong lúc quan sát, không phải phần được chấm trong PDF Lab 0.

### 18.5. Những phân biệt cần giữ rõ khi trình bày

| Dễ nhầm | Phân biệt đúng |
| --- | --- |
| Program và process | File chương trình khác một lần chạy có PID và trạng thái. |
| Function call và syscall | Gọi hàm C thông thường không nhất thiết đổi quyền; stub syscall có `ecall`. |
| Trap và lỗi | Trap có thể là yêu cầu hợp lệ hoặc ngắt thiết bị. |
| User page table và quyền user | Trang có trong bảng vẫn có thể thiếu quyền `PTE_U`. |
| Trở về dispatcher và trở về caller user cũ | Exec thành công có việc thứ nhất, không có việc thứ hai. |
| Mask và số hiệu | Mask chọn nhiều bit; số hiệu chọn một handler. |
| Đối số và return value trong a0 | Phụ thuộc thời điểm đang quan sát. |
| Syscall có log và syscall được phép chạy | Bit tắt chỉ tắt log, không cấm syscall. |
| Trạng thái riêng và vùng lưu global | Global `proc[]` chứa nhiều trường riêng; một mask global chung mới gây lan cấu hình. |
| Tắt ngắt và khóa mọi CPU | Tắt ngắt hiện tại không ngăn CPU khác sửa dữ liệu chung. |
| Hết file và lỗi đọc | Thường 0 cho EOF với yêu cầu đọc dương; -1 báo lỗi. |
| Build thành công và đáp ứng yêu cầu | Cần cả kiểm thử hành vi lẫn giải thích source. |

<a id="muc-19"></a>

## 19. Dùng tài liệu này cho nhóm ba người và cho bản nộp

### 19.1. Mỗi người học sâu một đoạn rồi dạy lại

| Người | Đọc sâu tài liệu này | Mở source khi dạy lại | Sản phẩm học tập |
| --- | --- | --- | --- |
| 1 | Mục 2–6, 10, 12.2, 12.5–12.6, 13 | `proc.h`, `proc.c`, `exec.c`, `trace.c`, `grep.c`, `Makefile` | Vẽ cây shell → trace → grep và trạng thái mask trước/sau fork/exec. |
| 2 | Mục 7–8, 11, 12.1, 12.4, 14 | `usys.pl`, `syscall.h`, `syscall.c`, `trampoline.S`, `trap.c` | Kể đường a0/a7 đi vào rồi giá trị trả về đi ra. |
| 3 | Mục 9, 12.3, 15–18 | `sysproc.c`, helper trong `syscall.c`, `sysfile.c`, `file.c`, `vm.c` | Vẽ chiều copyin/copyout và giải thích mỗi ca thử chứng minh điều gì. |

Cả nhóm đọc mục 1 và 20 trước, cùng làm một lần diễn giải mục 14, rồi đổi vai. Chỉ học phần mình phân công sẽ chưa đủ cho phỏng vấn cá nhân ở [đề §3, tr.1](Lab0_System_Call.pdf#page=1).

### 19.2. Bài tập giấy có lời giải để tự kiểm tra

**Bài A.** P đang mask 0, gọi `trace(32)`, rồi fork Q; Q gọi `trace(128)`; P gọi read, Q gọi read rồi exec. Dòng nào có thể được trace?

**Lời giải:** P read được in; Q read không in; Q exec được in. Lời gọi trace(32) không tự in vì bit 22 tắt; trace(128) cũng không tự in. Ngay sau fork Q đã có mask 32, nhưng nó thay bằng 128. Nếu exec Q thất bại, log là -1; nếu thành công, kết quả là argc trong xv6. Thứ tự dòng giữa P/Q không suy ra chỉ từ đề bài vì scheduler có thể chạy xen kẽ.

**Bài B.** Với `read(fd, buf, 10)`, trước syscall `a0` là gì, sau syscall `a0` là gì? Kernel có thể dùng `a0` sau handler để in đối số fd không?

**Lời giải:** Trước handler, `a0` đã lưu là fd; `a1` là địa chỉ buf, `a2` là 10. Sau handler, `a0` thành số byte đọc hoặc mã lỗi. Nếu muốn log cả đối số phải lưu chúng trước khi ghi đè hoặc trước khi handler có thể thay trapframe; code trace hiện không thu thập đối số.

**Bài C.** Một con trỏ user trỏ gần cuối trang hợp lệ, nhưng dữ liệu cần chép vượt sang trang chưa ánh xạ. `argaddr()` có phát hiện hết lỗi đó không?

**Lời giải:** Không; nó chỉ lấy địa chỉ. Hàm chép phải kiểm từng trang và trả lỗi nếu phần tiếp theo không hợp lệ. Đây là lý do xác thực mỗi địa chỉ đầu chưa đủ để tin cả vùng nhớ.

**Bài D.** Xóa mask trong `freeproc()` nhưng không khởi tạo trong `allocproc()`: có chứng minh được mọi đường cấp proc đều đúng không?

**Lời giải:** Phải xét cả lần đầu lúc boot, đường cấp lỗi, đường thu hồi và các nơi khác có thể tạo process. Bản hiện tại đặt ở allocproc để điểm tạo luôn có giá trị xác định và xóa thêm khi thu hồi. Không nên trả lời bằng cảm giác “bộ nhớ chắc đã bằng 0”.

### 19.3. Báo cáo ngắn nộp môn khác với tài liệu học chi tiết

[Đề §2, tr.1](Lab0_System_Call.pdf#page=1) yêu cầu báo cáo ngắn, trình bày hiểu biết và khó khăn, không đưa toàn bộ source vào báo cáo. Tệp này phục vụ học và vấn đáp; từ nó nhóm có thể rút ra báo cáo với các ý: yêu cầu trace, thiết kế mask theo process, đường gọi/return, các tệp sửa và bằng chứng test.

Bộ nộp cần tên theo mã số sinh viên tăng dần, báo cáo PDF, patch và source đã `make clean`, nộp Moodle. Source hiện có các chỉnh sửa môi trường từ trước ở `.idea`/`.gitignore`; phải rà đúng phạm vi đồ án khi tạo patch. `git diff` thông thường không chứa file mới chưa được Git theo dõi; khi đưa các tài liệu mới vào bản nộp, kiểm tra chúng có thực sự nằm trong gói. Đề cảnh báo nghiêm về bài giống nhau và chấm dựa trên hiểu biết từng người; cần tự diễn giải và chỉ ra phần đóng góp thật của mỗi thành viên.

<a id="muc-20"></a>

## 20. Chỉ mục nguồn và checklist hoàn tất việc học

### 20.1. Đọc tới đâu để chứng minh từng kết luận?

| Kết luận cần bảo vệ | Chứng cứ source chính | Phần sách/đề liên quan |
| --- | --- | --- |
| User cần cửa vào kernel được kiểm soát | `usys.pl`, `trampoline.S`, `trap.c` | Sách §2.2, tr.22–23; §§4.1–4.3, tr.44–47. |
| Mask là trạng thái mỗi process | `struct proc`, `sys_trace`, `fork` | Đề tr.4–5; sách §2.5, tr.26–27. |
| Số hiệu được mang bằng a7 | Stub và `syscall()` | Sách §4.3, tr.47. |
| Đối số nguyên từ a0 đã lưu | `argraw`, `argint`, `sys_trace` | Sách §4.4, tr.47–48. |
| Con trỏ cần chép qua page table | `sys_fstat`, `filestat`, `sys_exec`, `vm.c` | Đề §5, tr.3; sách §4.4, tr.47–48. |
| Exec giữ PID/mask nhưng thay ảnh | `kernel/exec.c` | Sách §1.1, tr.10–12; §3.8, tr.40–41. |
| Cha/con fork nhận giá trị khác nhau | `fork`, `forkret`, `allocproc` | Sách §1.1 và phần process/scheduling. |
| Số byte read không cần giống mẫu | `grep`, `fileread`, `readi`, README | Đề tr.4; sách §1.2, tr.13–15. |
| Không có log exit bình thường | `sys_exit`, `exit`, đoạn in trong dispatcher | Phân tích source và sách §7.8, tr.79–81. |
| Mask 32 không phải số hiệu 32 | `SYS_read = 5`, phép dịch bit | Đề tr.4. |

Từng thành viên có thể tự đánh dấu sau khi **giải thích được và mở đúng source**, không chỉ sau khi đọc lướt:

- [ ] Mô tả sự khác nhau giữa máy chủ, QEMU và xv6.
- [ ] Phân biệt program/process, PID/fd/số hiệu syscall/mask.
- [ ] Đọc được con trỏ, `->`, mảng con trỏ hàm và phép toán bit.
- [ ] Vẽ được đường vào/ra kernel và giá trị a0/a7 theo thời điểm.
- [ ] Giải thích được vai trò trapframe, trampoline và page table.
- [ ] Đi qua đủ `sys_fstat`, `filestat`, `sys_exec`, các hàm copy như đề chỉ định.
- [ ] Giải thích được mask ở allocproc, fork, exec và freeproc.
- [ ] Tự dự đoán log của mask một bit, nhiều bit và mask 0.
- [ ] Giải thích được exec → 3, open → 3, read → 0, thiếu exit và thiếu fork → 0 của con.
- [ ] Nêu được giới hạn CLI/mask hiện tại và phân biệt điều đã test với điều suy ra từ source.
- [ ] Mỗi người trình bày được cả đường đi hoàn chỉnh dù chỉ phụ trách nghiên cứu sâu một đoạn.

### 20.2. Nguồn và cách ghi công

Nguồn sách: **Russ Cox, Frans Kaashoek, Robert Morris — Massachusetts Institute of Technology**, *xv6: a simple, Unix-like teaching operating system*, 31/08/2024. [Bản PDF rev4][BOOK], [source sách và giấy phép MIT][BOOKLICENSE]. Source code trong repo cũng có [LICENSE](LICENSE). Các mô hình, bảng tính cho README và giải thích gắn với trace trong tài liệu này được xây dựng dựa trên source đã đối chiếu, không phải ảnh chụp nguyên bản các hình trong sách.

Các tài liệu web sử dụng: [MIT Lab system calls 2023][MIT], mục *System call tracing* và *Using gdb*; [Lab guidance][GUIDE], mục *Debugging tips*; [GDB Guidance][GDB]; [Using the GNU Debugger][GDBSLIDES], các slide về lệnh điều khiển. Tài liệu của môn học là [Lab0_System_Call.pdf](Lab0_System_Call.pdf), dùng làm chuẩn xác định bài cần nộp.

[BOOK]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf
[BOOKLICENSE]: https://raw.githubusercontent.com/mit-pdos/xv6-riscv-book/xv6-riscv/LICENSE
[MIT]: https://pdos.csail.mit.edu/6.1810/2023/labs/syscall.html
[MITTRACE]: https://pdos.csail.mit.edu/6.1810/2023/labs/syscall.html#system-call-tracing
[MITGDB]: https://pdos.csail.mit.edu/6.1810/2023/labs/syscall.html#using-gdb
[GUIDE]: https://pdos.csail.mit.edu/6.1810/2023/labs/guidance.html
[GDB]: https://pdos.csail.mit.edu/6.1810/2023/labs/gdb.html
[GDBSLIDES]: https://pdos.csail.mit.edu/6.828/2019/lec/gdb_slides.pdf
[B11]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=10
[B12]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=13
[B13]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=16
[B2]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=21
[B21]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=22
[B22]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=22
[B23]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=23
[B24]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=25
[B25]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=26
[B26]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=28
[B27]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=29
[B28]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=29
[B29]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=30
[B31]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=31
[B34]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=37
[B36]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=38
[B38]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=40
[B4]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=43
[B41]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=44
[B42]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=45
[B43]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=47
[B44]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=47
[B52]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=54
[B6]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=59
[B64]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=64
[B7]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=71
[B72]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=72
[B74]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=74
[B78]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=79
[B8]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=85
[B813]: https://pdos.csail.mit.edu/6.1810/2024/xv6/book-riscv-rev4.pdf#page=97
