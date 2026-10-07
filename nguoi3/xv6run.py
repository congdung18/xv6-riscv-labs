#!/usr/bin/env python3
"""Chạy xv6 trong QEMU, gõ lần lượt các lệnh vào shell, thu output của từng lệnh."""
import subprocess, sys, os, time, select, re

def run(cmds, cwd, timeout=120, cpus=1):
    qemu = ["qemu-system-riscv64","-machine","virt","-bios","none","-kernel","kernel/kernel",
            "-m","128M","-smp",str(cpus),"-nographic",
            "-global","virtio-mmio.force-legacy=false",
            "-drive","file=fs.img,if=none,format=raw,id=x0",
            "-device","virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0"]
    p = subprocess.Popen(qemu, cwd=cwd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, bufsize=0)
    buf = b""
    def read_until(marker, t):
        nonlocal buf
        end = time.time()+t
        while time.time() < end:
            i = buf.find(marker)
            if i >= 0:
                out, buf = buf[:i], buf[i+len(marker):]
                return out.decode(errors="replace")
            r,_,_ = select.select([p.stdout],[],[],0.5)
            if r:
                d = os.read(p.stdout.fileno(), 65536)
                if not d: break
                buf += d
        raise TimeoutError("timeout waiting for %r; got %r" % (marker, buf[-300:]))
    results = []
    try:
        read_until(b"\n$ ", 60)
        for c in cmds:
            p.stdin.write((c+"\n").encode()); p.stdin.flush()
            out = read_until(b"\n$ ", timeout)
            out = out.replace("\r","")
            # bỏ dòng echo lệnh
            lines = out.split("\n")
            if lines and lines[0].strip()==c.strip(): lines = lines[1:]
            results.append((c, "\n".join(lines).rstrip("\n")))
    finally:
        p.kill(); p.wait()
    return results

if __name__=="__main__":
    cwd = sys.argv[1]; cmds = sys.argv[2:]
    for c,o in run(cmds, cwd):
        print("$ "+c); print(o)
