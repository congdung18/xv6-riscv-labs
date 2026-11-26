# Lab 2 — hướng dẫn review cho nhóm

## Phạm vi và hai nhánh

Nền tảng là xv6-labs-2024, commit Lab 1 `db49314` trên `feat/lab1/source-only`.

| Nhánh | Nội dung |
|---|---|
| `feat/lab2/source-only` | Kernel, giao diện user, lệnh `vmprint`, `pgtbltest` cơ bản và cập nhật `sysinfotest`. Dùng để xuất source và patch nộp bài. |
| `feat/lab2/test-review` | Kế thừa toàn bộ source, thêm `memorytest`, trình chạy QEMU, tài liệu review và log kiểm thử. |

Cấu hình `conf/lab.mk` dùng `LAB=memory` để build bài theo PDF. Các nhánh MIT `pgtbl` năm 2023 và 2024 có bộ bài tập khác nhau. Khi đổi nhánh hoặc đổi `LAB`, chạy `make clean` trước khi build.

```sh
git switch feat/lab2/test-review
python3 tests/run_lab2.py
```

Trình chạy tự build sạch, dùng một bản sao disk image trong thư mục tạm cho từng cấu hình 1/3 CPU, lưu log vào `docs/lab2-results/` và trả mã lỗi khác 0 nếu kiểm tra thất bại. Có thể chạy lại sau mỗi lần sửa mã. QEMU và bộ công cụ `riscv64-linux-gnu-` hoặc `riscv64-unknown-elf-` phải có trong PATH.

Báo cáo có bản HTML chỉnh sửa được tại `docs/lab2-report.html`. Môi trường hiện tại dùng PySide6 và font Noto Sans để xuất PDF bằng `python3 tests/build_lab2_report.py`. Công cụ này kiểm tra bố cục có đúng bốn trang. Chạy test xv6 không cần PySide6.

Để demo thủ công trên cả hai nhánh, chạy `make qemu`, sau đó dùng các lệnh trong shell xv6.

```text
pgtbltest
sysinfotest
vmprint echo lab2-demo
echo ordinary-exec
```

## Đối chiếu từng yêu cầu của đề

| Yêu cầu trong Lab2_Memory.pdf | Vị trí triển khai | Bằng chứng kiểm tra |
|---|---|---|
| Sysinfo trả số byte RAM trống, 2 điểm | `kernel/kalloc.c`, `kernel/sysinfo.h`, `kernel/sysinfo.c` | `freemem_test`, M5, `sysinfotest` |
| `vmprint(pagetable_t)` trong kernel, 4 điểm | `kernel/vm.c`, prototype trong `kernel/defs.h` | Parser kiểm tra đầy đủ từng dòng và từng trang lá của `vmprint echo lab2-demo` |
| Chỉ in khi người dùng yêu cầu lúc thực thi | `execprint` → `exec_args(1)` → `exec(..., 1)` → `vmprint`, lệnh `user/vmprint.c` | Boot và exec thường yên lặng, lỗi exec yên lặng, nested execprint, trace |
| In PTE hợp lệ, chỉ số, PTE, PA và độ sâu | `vmprint_walk`, `PTE2PA`, `%p` | Kiểm tra format 64 bit, PTE_V, thứ tự chỉ số, PA, cấu trúc 3 tầng |
| Giải thích mọi trang lá và quyền | Bảng bên dưới, dựa trên ELF của `echo` và log thật | `leaves-cpu1.txt`, `leaves-cpu3.txt` |
| Syscall `pgaccess(base, count, mask)`, 4 điểm | `kernel/sysproc.c`, syscall 24, stub/prototype/dispatch | `pgaccess_test` theo mẫu 2023, M1–M4 |
| Điều khiển cờ PTE_A | Bit 6 trong `kernel/riscv.h`, xóa sau thành công, `sfence_vma()` | Kiểm tra đọc, ghi, reset và cha/con trên 1/3 CPU |
| Test nhiều tình huống và demo hiểu mã | `user/memorytest.c`, `tests/run_lab2.py` | Log đầy đủ và ma trận kiểm thử bên dưới |

## Hợp đồng giao diện và các lựa chọn thiết kế

### Bộ nhớ trống trong sysinfo

`uint64 freemem` chứa tổng số byte của các trang trong `kmem.freelist`. `kfreemem()` duyệt danh sách dưới `kmem.lock`, cộng `PGSIZE` cho mỗi phần tử. Hàm không cấp phát bộ nhớ và nhả spinlock trước khi trả về.

`SYSINFO_VERSION` tăng từ 1 lên 2 vì cấu trúc kết quả tăng 8 byte. Mọi chương trình user phải được build lại cùng header mới. `size` và `version` được kiểm tra trong test. Giao diện trả về 0/-1 của syscall được giữ nguyên.

Thông tin RAM được lấy sau khi nhả metadata lock của Lab 1. Từng số liệu được đọc dưới khóa phù hợp, nhưng RAM, trạng thái tiến trình và thông tin FD không được cam kết cùng một thời điểm tuyệt đối. Cấp bộ nhớ có thể cần thêm trang chứa bảng trang. Khi giảm heap, xv6 có thể giữ các bảng trang trung gian đến khi tiến trình được thu hồi. Vì vậy test kiểm tra đúng số trang vật lý vừa giải phóng và kiểm tra phục hồi toàn bộ sau `wait()`.

### In bảng trang khi exec

Giao diện user `exec(path, argv)` vẫn có hai tham số. Syscall mới `execprint(path, argv)` dùng số 25 và tái sử dụng toàn bộ kiểm tra đường dẫn, argv, cấp phát, xử lý lỗi của `exec_args`.

Hàm kernel `exec` nhận thêm cờ `print_pagetable`. Cờ được truyền trực tiếp cho lần thực thi đó, không lưu trong `struct proc`, nên không tạo trạng thái tồn dư qua `fork`, lỗi exec hoặc exec tiếp theo. Sau khi commit ảnh mới và giải phóng ảnh cũ, hàm gọi `vmprint` nếu có yêu cầu, ngay trước `return argc`.

`vmprint_walk` duyệt 512 phần tử mỗi bảng. Chỉ PTE có V được in. PTE hợp lệ với R/W/X đều 0 được duyệt tiếp tối đa 3 tầng. Địa chỉ vật lý và giá trị PTE dùng `%p`, đủ 16 chữ số hex. Các địa chỉ vật lý cụ thể thay đổi theo thứ tự cấp phát.

### pgaccess

```c
int pgaccess(void *base, int count, void *mask);
```

- Quét bảng trang của tiến trình gọi, từ `PGROUNDDOWN(base)`.
- Hỗ trợ 1–32 trang, kết quả có đúng 4 byte kiểu `uint`. Bit i ứng với trang i. Trang đầu tiên ứng với bit thấp nhất, kể cả khi base lệch trang.
- Chấp nhận trang user hợp lệ, có ít nhất một quyền R/W/X. Text chỉ đọc vẫn được quét.
- Trả -1 với count ngoài giới hạn, khoảng địa chỉ vượt MAXVA, trang chưa ánh xạ, guard page, trampoline, trapframe hoặc buffer không ghi được.
- Kiểm tra toàn bộ nguồn và tính mask trước khi thay đổi PTE. Sau `copyout` thành công mới xóa A của toàn bộ trang được quét, rồi làm mới TLB bằng `sfence_vma()`.
- Khi lỗi kiểm tra nguồn hoặc lỗi `copyout`, cờ A được giữ nguyên để caller thử lại. `copyout` lỗi xuyên trang có thể đã ghi một phần buffer, caller phải bỏ kết quả đó.
- Kết quả phản ánh cờ A do phần cứng ghi. Truy cập lệnh cũng có thể đặt A. Khi user đọc/ghi buffer kết quả nằm trong vùng được quét, chính thao tác đó có thể đặt A lại sau syscall.

Mỗi tiến trình xv6 có một luồng và bảng trang riêng. Tiến trình khác không sửa cùng PTE. Timer có thể chuyển CPU, nhưng tiến trình được tiếp tục thực hiện tuần tự. Đường trở về user của xv6 cũng thực hiện `sfence.vma` khi đổi `satp`.

## Giải thích mọi trang lá của lần chạy demo

Chương trình demo là `echo`, được in ngay sau exec và trước khi chạy lệnh user đầu tiên. Bảng dưới liệt kê toàn bộ trang lá trong log. Cờ V/R/W/X/U được giải mã từ 5 bit thấp. A/D được theo dõi riêng và không thay đổi quyền truy cập.

| Đường chỉ số L2/L1/L0 | Địa chỉ ảo | Cờ quyền | Nội dung logic |
|---|---|---|---|
| 0/0/0 | `0x0000000000000000` | `0x1b`, V R X U | ELF text và dữ liệu chỉ đọc đi cùng segment mã của echo |
| 0/0/1 | `0x0000000000001000` | `0x17`, V R W U | ELF data/BSS của echo và các hàm thư viện được liên kết |
| 0/0/2 | `0x0000000000002000` | `0x07`, V R W | Guard page dưới stack, U được xóa |
| 0/0/3 | `0x0000000000003000` | `0x17`, V R W U | Stack user, chứa argv và chuỗi tham số ban đầu |
| 255/511/510 | `0x0000003fffffe000` | `0x07`, V R W | Trapframe riêng của tiến trình, dành cho mã chuyển ngữ cảnh đặc quyền |
| 255/511/511 | `0x0000003ffffff000` | `0x0b`, V R X | Trampoline dùng khi vào/ra kernel, cùng trang vật lý được ánh xạ trong kernel |

Heap sẽ được bổ sung khi chương trình gọi `sbrk` hoặc `malloc`. Tại thời điểm demo echo vừa exec, toàn bộ trang lá là 6 dòng ở trên. Entry 509 trong ví dụ PDF gắn với bố trí của một phiên bản khác. Bản triển khai này lấy bố trí thực tế từ mã xv6 2024 và ELF, không thêm ánh xạ để bắt chước ví dụ.

## Ma trận kiểm thử

| Nhóm | Trường hợp |
|---|---|
| `pgtbltest` | Thống kê RAM theo sbrk, mẫu truy cập 32 trang ở trang 1/2/30 của MIT 2023, reset A |
| M1 | Đọc, ghi, bit 0/31, không có truy cập mới, base lệch trang, output lệch byte, canary 2 đầu buffer |
| M2 | Count 0/âm/33/INT_MAX, địa chỉ tràn/MAXVA, khoảng vượt MAXVA, nguồn/destination guard và supervisor, output null/sai |
| M3 | Nguồn có trang sau chưa ánh xạ, giữ A khi lỗi, output lỗi một phần, output qua 2 trang, trang vừa giải phóng, text chỉ đọc |
| M4 | Cha và con có A độc lập sau fork, dùng pipe đồng bộ |
| M5 | Free memory giảm khi fork/cấp heap, phục hồi sau wait, 3 tiến trình cấp/giải phóng/quét RAM đồng thời |
| M6 | Execprint lỗi do đường dẫn, ELF, argv và chuỗi tham số sai, ảnh cũ tiếp tục chạy |
| M7 | Execprint hết RAM với 0/1/2 trang còn lại, caller tiếp tục chạy và toàn bộ RAM được thu hồi sau wait |
| Parser vmprint | Format, độ sâu, chỉ số tăng dần, PTE_V, PA, từng trang lá và quyền đối chiếu ELF |
| Thực thi | Exec thường trước/sau demo, lệnh vmprint thiếu tham số, exec thất bại, in lồng nhau |
| Hồi quy | Bộ sysinfotest Lab 1, trace read/exec và 2 syscall mới, toàn bộ `usertests -q`, `usertests execout` khi cạn RAM |

## Gợi ý review theo phần cho ba thành viên

Đây là phân công review đề xuất để cả nhóm kiểm chứng, không phải xác nhận ai đã viết phần mã nào.

- Phạm Võ Đức kiểm tra vòng đời tiến trình, thời điểm in sau exec và ảnh hưởng tới syscall/trace/fork.
- Nguyễn Công Dũng kiểm tra cách đếm freelist, khóa, thu hồi bộ nhớ và hồi quy file/FD của Lab 1.
- Phan Thế Minh Trí kiểm tra ABI sysinfo v2, pgaccess, kiểm tra địa chỉ, copyout, bitmask và TLB.
- Cả nhóm chạy lại test, đọc từng trang lá trong log và đối chiếu ma trận yêu cầu trước khi nộp.

## Tài liệu đã đối chiếu

- Đề gốc `Lab2_Memory.pdf`, trang 2–4. Các liên kết ẩn được liệt kê bằng `pdfinfo -url`.
- Sách local `book-xv6-riscv-rev4.pdf`, chương 3, đặc biệt hình 3.2 và mục 3.3–3.8.
- [Sách rev3 được liên kết trong đề](https://pdos.csail.mit.edu/6.1810/2023/xv6/book-riscv-rev3.pdf), chương 3.
- [Trang sách được liên kết trong đề](https://mit-pdos.github.io/xv6-riscv-book/) và [chương Page tables](https://mit-pdos.github.io/xv6-riscv-book/mem.html). Bản online đã thay đổi một số tên hàm so với mã 2024.
- [Trang tài liệu tham khảo 2026 được gắn trong PDF](https://pdos.csail.mit.edu/6.1810/2026/reference.html).
- [Bài page tables MIT 2023](https://pdos.csail.mit.edu/6.1810/2023/labs/pgtbl.html) và [test của repo eecsmap, nhánh pgtbl](https://github.com/eecsmap/xv6-labs-2023/blob/pgtbl/user/pgtbltest.c). Mẫu 1/2/30 được chuyển sang bản 2024.
- [Manual privileged ISA v1.11 được PDF dẫn](https://github.com/riscv/riscv-isa-manual/releases/download/Ratified-IMFDQC-and-Priv-v1.11/riscv-privileged-20190608.pdf). Công cụ đọc web không tải được URL release này. Quy tắc A/D và SFENCE.VMA được đối chiếu với [manual chính thức của RISC-V](https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html), mục Sv32/Sv39.

## Xuất patch và source

Patch bổ sung Lab 2 được lấy so với đúng commit Lab 1. Patch đầy đủ được lấy so với nhánh syscall gốc đã có trong repo.

```sh
git diff --binary feat/lab1/source-only..feat/lab2/source-only > lab2-from-lab1.patch
git diff --binary main/syscall..feat/lab2/source-only > 24120041_24120043_24120506.patch
git archive --format=zip --prefix=xv6-labs-2024/ feat/lab2/source-only > 24120041_24120043_24120506_Source.zip
```

`git diff` không có mốc khi working tree sạch sẽ tạo file rỗng, nên phải dùng các mốc như trên. Source xuất bằng `git archive` chỉ chứa các file đã commit, không chứa `.git`, binary, disk image hoặc log của nhánh review.

Báo cáo, patch đầy đủ và source zip được đặt trong gói release riêng ngoài repo. Nhóm đối chiếu tên/MSSV, kết quả demo và quy định nộp Moodle trước khi nộp chính thức.
