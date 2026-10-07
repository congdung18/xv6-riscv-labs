#!/usr/bin/env python3
"""Kiểm thử phần việc Người 3 (Lab 0 trace) bằng cách chạy xv6 thật trong QEMU.

Cách dùng (trong thư mục gốc repo xv6 đã `make fs.img` có user/_p3test):
    python3 run_p3_tests.py [--cpus 3] [--log-dir p3-logs]

Script gõ lệnh vào shell xv6, thu output, rồi kiểm bằng regex.
Dòng kernel in: "PID: syscall TÊN -> GIÁ_TRỊ".
"""
import re, sys, os, argparse
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from xv6run import run

NAMES = {1:"fork",2:"exit",3:"wait",4:"pipe",5:"read",6:"kill",7:"exec",8:"fstat",
         9:"chdir",10:"dup",11:"getpid",12:"sbrk",13:"sleep",14:"uptime",15:"open",
         16:"write",17:"mknod",18:"unlink",19:"link",20:"mkdir",21:"close",22:"trace"}
LOG = re.compile(r"(\d+): syscall (\w+) -> (-?\d+)")

ap = argparse.ArgumentParser()
ap.add_argument("--cpus", type=int, default=1)
ap.add_argument("--log-dir", default="p3-logs")
ap.add_argument("--cwd", default=".")
a = ap.parse_args()
os.makedirs(a.log_dir, exist_ok=True)

results = []   # (tên, đạt?, ghi chú)
def expect(name, ok, note=""):
    results.append((name, bool(ok), note))
    print(("PASS " if ok else "FAIL ") + name + (("  -- " + note) if note else ""))

def logs(out):
    return [(int(p), n, int(v)) for p, n, v in LOG.findall(out)]

def save(name, text):
    with open(os.path.join(a.log_dir, name), "w") as f:
        f.write(text + "\n")

# ------------------------------------------------------------------ 1. §6
cmds = ["trace 32 grep hello README",
        "trace 2147483647 grep hello README",
        "grep hello README",
        "trace 2097184 grep hello README",
        "trace 0 grep hello README",
        "trace 128 no_such_program"]
res = dict(run(cmds, a.cwd, cpus=a.cpus))
save("01_lenh_muc6.txt", "\n".join("$ %s\n%s" % (c, res[c]) for c in cmds))
l = logs(res[cmds[0]])
expect("§6 mask 32: chỉ có read, kết thúc read -> 0",
       l and all(n == "read" for _, n, _ in l) and l[-1][2] == 0 and len({p for p,_,_ in l}) == 1)
expect("§6 mask 32: tổng byte read = 2292 (README)", sum(v for _, _, v in l) == 2292,
       "+".join(str(v) for _, _, v in l))
l = logs(res[cmds[1]])
expect("§6 mask 2147483647: trace,exec,open,read…,close theo đúng thứ tự",
       [n for _, n, _ in l][:3] == ["trace", "exec", "open"] and l[-1][1] == "close"
       and not any(n == "exit" for _, n, _ in l))
expect("§6 mask 2147483647: exec -> 3, open -> 3, close -> 0",
       [(n, v) for _, n, v in l if n in ("exec","open","close")] == [("exec",3),("open",3),("close",0)])
expect("§6 grep không trace: không có dòng syscall", not LOG.search(res[cmds[2]]))
l = logs(res[cmds[3]])
expect("§6 mask 2097184 = read|close: chỉ read và close",
       l and {n for _, n, _ in l} == {"read", "close"})
expect("§6 mask 0: không có dòng syscall", not LOG.search(res[cmds[4]]))
expect("§6 exec lỗi: trace in thông báo thất bại", "trace: exec failed" in res[cmds[5]])

# ------------------------------------------------------------------ 2. Mask -> syscall
cmds = ["trace %d p3test seq" % (1 << n) for n in range(1, 23)]
cmds += ["trace 0 p3test seq", "trace 1 p3test seq", "trace 8388608 p3test seq",
         "trace 1073741824 p3test seq", "trace 2147483647 p3test seq"]
out = run(cmds, a.cwd, cpus=a.cpus, timeout=180)
save("02_mask_to_syscall.txt", "\n".join("$ %s\n%s" % (c, o) for c, o in out))
table = []
for (c, o), n in zip(out[:22], range(1, 23)):
    l = logs(o)
    names = sorted({x for _, x, _ in l})
    if n == 2:
        ok = (l == [])
    else:
        ok = bool(l) and names == [NAMES[n]]
    table.append((n, 1 << n, NAMES[n], len(l), names))
    expect("mask 1<<%d = %d chỉ kích hoạt '%s'" % (n, 1 << n, NAMES[n]), ok,
           "%d dòng log" % len(l) if n != 2 else "exit không quay về dispatcher -> 0 dòng")
for (c, o) in out[22:26]:
    expect("'%s' -> không có log" % c, not LOG.search(o))
allnames = {x for _, x, _ in logs(out[26][1])}
expect("mask 2147483647 + seq: đủ 21 tên (mọi syscall trừ exit; trace do công cụ trace gọi)",
       allnames == set(NAMES.values()) - {"exit"}, ",".join(sorted(allnames)))
with open(os.path.join(a.log_dir, "02_bang_mask.md"), "w") as f:
    f.write("| bit n | mask = 1<<n | syscall | số dòng log | tên thấy trong log |\n|---|---|---|---|---|\n")
    for n, m, nm, cnt, names in table:
        f.write("| %d | %d | %s | %d | %s |\n" % (n, m, nm, cnt, ", ".join(names) or "(không có)"))

# ------------------------------------------------------------------ 3. -1 và 0
m = 0
for n in (15, 5, 21, 6, 9, 10, 18, 11, 13):
    m |= 1 << n
(c, o), = run(["trace %d p3test ret" % m], a.cwd, cpus=a.cpus)
save("03_gia_tri_tra_ve.txt", "$ trace %d p3test ret\n%s" % (m, o))
l = [(n, v) for _, n, v in logs(o)]
want = [("open",-1),("open",3),("read",0),("close",-1),("close",0),("kill",-1),("chdir",-1),
        ("dup",-1),("unlink",-1),("read",-1),("open",3),("read",0),("close",0),("unlink",0)]
expect("giá trị trả về đúng thứ tự (-1 lỗi / 0 thành công-EOF / 3 là fd)", l[:-2] == want, str(l[:-2]))
expect("getpid > 0, sleep(0) -> 0", l[-2][0] == "getpid" and l[-2][1] > 0 and l[-1] == ("sleep", 0))
expect("-1 được in có dấu ('-1', không phải 18446744073709551615)", "18446744073709551615" not in o and "-> -1" in o)

# ------------------------------------------------------------------ 4. argint
(c, o), = run(["p3test args"], a.cwd, cpus=a.cpus)
save("04_argint.txt", "$ p3test args\n" + o)
def between(text, start, end):
    i = text.index(start); j = text.index(end, i)
    return text[i:j]
seg = between(o, "A1: raw", "A1: done")
expect("argint cắt 32 bit thấp: a0=0xFFFFFFFF00000800 -> getpid có log, uptime không",
       "syscall getpid" in seg and "syscall uptime" not in seg and "PASS rawsys" in seg)
seg = between(o, "A2: mask=getpid", "A2: mask=uptime")
expect("trace(getpid): có getpid, không uptime", "syscall getpid" in seg and "syscall uptime" not in seg)
seg = between(o, "A2: mask=uptime", "A2: mask=0")
expect("trace(uptime) THAY mask cũ (không cộng dồn)", "syscall uptime" in seg and "syscall getpid" not in seg)
seg = between(o, "A2: mask=0", "A3: mask=trace")
expect("trace(0) tắt: lời gọi tắt không tự in; sau đó không log nào",
       seg.count("syscall") == 1 and "syscall trace" in seg)   # đúng 1 dòng: trace(1<<22) trước đó
seg = between(o, "A3: mask=trace", "A3: done")
expect("trace(1<<22) tự in chính nó; trace(0) không in", seg.count("syscall trace -> 0") == 1)
seg = between(o, "A4: trace(-1)", "A4: done")
expect("trace(-1): mọi bit bật (trace và getpid đều in)",
       "syscall trace -> 0" in seg and "syscall getpid" in seg)

# ------------------------------------------------------------------ 5. con trỏ xấu
(c, o), = run(["p3test ptr"], a.cwd, cpus=a.cpus, timeout=180)
save("05_con_tro_xau.txt", "$ p3test ptr\n" + o)
npass = len(re.findall(r"^PASS ", o, re.M)); nfail = len(re.findall(r"^FAIL ", o, re.M))
expect("p3test ptr: %d PASS, %d FAIL" % (npass, nfail), nfail == 0 and npass >= 25)
expect("copyout không nguyên tử (ghi trước rồi mới lỗi)", "8/8 byte dau da bi ghi" in o)

(c, o), = run(["p3test sys99"], a.cwd, cpus=a.cpus)
save("06_syscall_khong_hop_le.txt", "$ p3test sys99\n" + o)
expect("số hiệu 0, 23, 99: in 'unknown sys call' và trả -1",
       o.count("unknown sys call") == 3 and o.count("PASS") == 3 and "FAIL" not in o)

# ------------------------------------------------------------------ 6. cách ly + kế thừa
(c, o), = run(["p3test inh"], a.cwd, cpus=a.cpus, timeout=180)
save("07_cach_ly_ke_thua.txt", "$ p3test inh\n" + o)
def pid_of(label, text):
    return int(re.search(label + r"\s*pid=(\d+)", text).group(1))
def sect(ch):
    return between(o + "\n@@", ch + ": begin", ch + ": end" if (ch + ": end") in o else "@@")
parent = int(re.search(r"INFO shell->p3test pid=(\d+)", o).group(1))
A = sect("A"); child = pid_of(r"A: con", A); 
expect("A cách ly: con (pid %d) có log, cha (pid %d) không" % (child, parent),
       (child, "getpid", child) in logs(A) and not any(p == parent for p, _, _ in logs(A)))
B = sect("B"); cb = pid_of(r"B: con", B)
lb = logs(B)
expect("B kế thừa: con có log; con trace(0) xong không log; cha vẫn log",
       [(p, n) for p, n, _ in lb] == [(cb, "getpid"), (parent, "getpid")])
C = sect("C"); cc = pid_of(r"C: con", C)
lc = [(p, n) for p, n, _ in logs(C)]
expect("C sao chép giá trị: con giữ mask cũ (getpid) dù cha đổi sang uptime; cha chỉ log uptime",
       lc == [(cc, "getpid"), (parent, "uptime")])
D = sect("D"); cd = pid_of(r"D: chau", D)
expect("D cháu kế thừa qua 2 lần fork", logs(D) == [(cd, "getpid", cd)] and cd not in (parent,))
E = sect("E"); le = logs(E)
expect("E exec giữ PID và mask: 2 dòng getpid cùng PID trước/sau exec",
       len(le) == 2 and le[0][0] == le[1][0] and "sau exec, pid=%d" % le[0][0] in E)
F = sect("F"); lf = logs(F)
cf = pid_of(r"F: con moi", F)
expect("F con mới sau khi con đã trace thoát không bị trace",
       all(p != cf for p, _, _ in lf) and len(lf) == 1 and lf[0][1] == "trace")
G = sect("G"); c2 = pid_of(r"G: con2", G); c1 = pid_of(r"G: con1", G)
expect("G hai tiến trình độc lập: anh em con2 (pid %d) không log, con1 (pid %d) có" % (c2, c1),
       [(p, n) for p, n, _ in logs(G)] == [(c1, "getpid")])

# ------------------------------------------------------------------ tổng kết
nok = sum(1 for _, k, _ in results if k)
summary = "TONG KET: %d/%d dat (cpus=%d)" % (nok, len(results), a.cpus)
print(summary)
with open(os.path.join(a.log_dir, "00_tong_ket.txt"), "w") as f:
    for n, k, note in results:
        f.write(("PASS " if k else "FAIL ") + n + (("  -- " + note) if note else "") + "\n")
    f.write(summary + "\n")
sys.exit(0 if nok == len(results) else 1)
