"""Run Lab 2 and regression checks on disposable QEMU disk snapshots."""

import hashlib
import os
from pathlib import Path
import re
import selectors
import shutil
import struct
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "docs" / "lab2-results"


def read_prompt(emulator, log, timeout=300):
    output = bytearray()
    deadline = time.monotonic() + timeout
    with selectors.DefaultSelector() as selector:
        selector.register(emulator.stdout, selectors.EVENT_READ)
        while time.monotonic() < deadline:
            if not selector.select(timeout=1):
                continue
            block = os.read(emulator.stdout.fileno(), 65536)
            if not block:
                raise RuntimeError("QEMU stopped before the shell prompt")
            log.write(block)
            log.flush()
            output.extend(block)
            if output.endswith(b"$ "):
                text = output.decode(errors="replace").replace("\r", "")
                assert not re.search(r"panic:|(?:memorytest|sysinfotest) FAIL|FAILED", text), text
                return text
    raise TimeoutError(output.decode(errors="replace"))


def check_vmprint(output):
    """Compare every printed leaf with echo's ELF segments and process layout."""
    assert len(re.findall(r"^page table 0x[0-9a-f]{16}$", output, re.M)) == 1
    data = (ROOT / "user/_echo").read_bytes()
    header = struct.unpack_from("<16sHHIQQQIHHHHHH", data)
    expected = {}
    end = 0
    for index in range(header[10]):
        segment = struct.unpack_from("<IIQQQQQQ", data, header[5] + index * header[9])
        kind, flags, _, va, _, _, size, _ = segment
        if kind != 1:
            continue
        permission = 0x13 | (0x8 if flags & 1 else 0) | (0x4 if flags & 2 else 0)
        for page in range(va, (va + size + 4095) & ~4095, 4096):
            expected[page] = permission
        end = max(end, va + size)
    guard = (end + 4095) & ~4095
    expected[guard] = 0x7
    expected[guard + 4096] = 0x17
    expected[(1 << 38) - 8192] = 0x7
    expected[(1 << 38) - 4096] = 0xB

    indices = []
    leaves = {}
    previous = {}
    entries = 0
    for line in output.splitlines():
        if not line.startswith(" .."):
            continue
        match = re.fullmatch(r"((?: \.\.){1,3})(\d+): pte (0x[0-9a-f]{16}) pa (0x[0-9a-f]{16})", line)
        assert match, line
        depth = len(match[1]) // 3
        index, pte, pa = int(match[2]), int(match[3], 16), int(match[4], 16)
        assert 0 <= index < 512 and pte & 1 and pa % 4096 == 0, line
        assert pa == (pte >> 10) << 12, line
        assert depth <= len(indices) + 1, line
        indices = indices[:depth - 1] + [index]
        parent = tuple(indices[:-1])
        assert index > previous.get(parent, -1), line
        previous[parent] = index
        entries += 1
        if pte & 0xE:
            assert depth == 3, "Unexpected superpage"
            va = sum(value << (12 + 9 * (2 - level)) for level, value in enumerate(indices))
            leaves[va] = pte & 0x1F
        else:
            assert depth < 3, "Non-leaf at the last level"
    assert leaves == expected, (leaves, expected)
    assert entries > len(leaves)
    return leaves


def main():
    LOGS.mkdir(parents=True, exist_ok=True)
    with (LOGS / "build.txt").open("w") as log:
        paths = [ROOT / "Makefile", ROOT / "conf/lab.mk", Path(__file__)]
        for folder in ("kernel", "user"):
            paths.extend(path for path in (ROOT / folder).iterdir()
                         if path.suffix in (".c", ".h", ".S", ".pl", ".ld")
                         and path.name != "usys.S")
        for path in sorted(paths):
            log.write(f"SHA256 {path.relative_to(ROOT)} {hashlib.sha256(path.read_bytes()).hexdigest()}\n")
        log.flush()
        subprocess.run(["make", "clean"], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        subprocess.run(["make", "-j4", "kernel/kernel", "fs.img"], cwd=ROOT,
                       stdout=log, stderr=subprocess.STDOUT, check=True)
    print("Clean build PASS", flush=True)

    for cpus in (1, 3):
        command = [
            "qemu-system-riscv64", "-machine", "virt", "-bios", "none",
            "-kernel", str(ROOT / "kernel/kernel"), "-m", "128M", "-smp", str(cpus),
            "-nographic", "-global", "virtio-mmio.force-legacy=false",
            "-drive", "file=fs.img,if=none,format=raw,id=x0",
            "-device", "virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0",
        ]
        with tempfile.TemporaryDirectory(prefix="xv6-lab2-") as scratch, \
                (LOGS / f"cpu{cpus}.txt").open("wb") as log:
            shutil.copyfile(ROOT / "fs.img", Path(scratch) / "fs.img")
            log.write(f"CPUS={cpus}\n".encode())
            with subprocess.Popen(command, cwd=scratch, stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as emulator:
                try:
                    boot = read_prompt(emulator, log)
                    assert "page table " not in boot
                    for shell_command, expected in (
                        ("pgtbltest", "pgtbltest: all tests succeeded"),
                        ("memorytest", "LAB2 MEMORY PASS"),
                        ("sysinfotest", "LAB1 SYSINFO PASS"),
                        ("echo ordinary-exec", "\nordinary-exec\n"),
                        ("vmprint echo lab2-demo", "\nlab2-demo\n"),
                        ("echo after-vmprint", "\nafter-vmprint\n"),
                        ("vmprint", "Usage: vmprint command [args...]"),
                        ("vmprint missing-lab2", "vmprint: exec missing-lab2 failed"),
                        ("vmprint vmprint echo nested", "\nnested\n"),
                        ("trace 16777216 pgtbltest", "syscall pgaccess -> 0"),
                        ("trace 33554432 vmprint echo traced", "syscall execprint ->"),
                        ("trace 32 grep hello README", "syscall read -> 0"),
                        ("trace 128 echo trace-regression", "syscall exec -> 2"),
                        ("usertests -q", "ALL TESTS PASSED"),
                        ("usertests execout", "ALL TESTS PASSED"),
                    ):
                        emulator.stdin.write((shell_command + "\n").encode())
                        emulator.stdin.flush()
                        output = read_prompt(emulator, log)
                        assert expected in output, output
                        if shell_command == "vmprint echo lab2-demo":
                            leaves = check_vmprint(output)
                            (LOGS / f"leaves-cpu{cpus}.txt").write_text(
                                "echo leaf VA -> flags (V/R/W/X/U low five bits)\n" +
                                "".join(f"0x{va:016x} -> 0x{flags:02x}\n"
                                        for va, flags in sorted(leaves.items())))
                        elif shell_command == "vmprint vmprint echo nested":
                            assert len(re.findall(r"^page table ", output, re.M)) == 2, output
                        elif shell_command == "trace 33554432 vmprint echo traced":
                            assert len(re.findall(r"^page table ", output, re.M)) == 1, output
                        else:
                            assert not re.search(r"^page table ", output, re.M), output
                        if shell_command.startswith("trace 16777216"):
                            assert "pgtbltest: all tests succeeded" in output
                        print(f"CPUS={cpus} PASS {shell_command}", flush=True)
                    log.write(b"RESULT: PASS\n")
                finally:
                    emulator.terminate()
                    try:
                        emulator.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        emulator.kill()
                        emulator.wait()
    print("LAB2 INTEGRATION PASS", flush=True)


if __name__ == "__main__":
    main()
