import hashlib
import os
from pathlib import Path
import select
import shutil
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]


def read_until(emulator, expected, log, timeout=60):
    output = b""
    deadline = time.monotonic() + timeout
    while expected not in output:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise RuntimeError(f"Timed out waiting for {expected!r}")
        readable, _, _ = select.select([emulator.stdout], [], [], remaining)
        if not readable:
            raise RuntimeError(f"Timed out waiting for {expected!r}")
        chunk = os.read(emulator.stdout.fileno(), 4096)
        if not chunk:
            raise RuntimeError("QEMU exited before test completion")
        log.write(chunk)
        log.flush()
        output += chunk
        if b"FAIL" in output or b"panic:" in output:
            raise RuntimeError(output.decode(errors="replace"))
    return output


def main():
    logs = ROOT / "docs" / "lab1-process-tests"
    logs.mkdir(parents=True, exist_ok=True)
    baseline = subprocess.check_output(
        ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True
    ).strip()
    fingerprints = "\n".join(
        f"{path}: {hashlib.sha256((ROOT / path).read_bytes()).hexdigest()}"
        for path in ("kernel/proc.c", "kernel/proc.h", "kernel/procinfo.h", "kernel/defs.h")
    )
    with tempfile.TemporaryDirectory(prefix="xv6-lab1-process-") as temporary:
        build = Path(temporary)
        for directory in ("kernel", "user", "mkfs", "conf", "tests"):
            shutil.copytree(
                ROOT / directory, build / directory,
                ignore=shutil.ignore_patterns("*.o", "*.d", "*.asm", "*.sym", "_*", "__pycache__"),
            )
        for name in ("Makefile", "README"):
            shutil.copyfile(ROOT / name, build / name)
        shutil.copyfile(ROOT / "tests/process_user.c", build / "user/proctest.c")
        replacements = {
            "kernel/syscall.h": ("#define SYS_trace  22", "#define SYS_trace  22\n#define SYS_procprobe 23"),
            "kernel/syscall.c": (
                "[SYS_trace]   sys_trace,",
                "[SYS_trace]   sys_trace,\n[SYS_procprobe] sys_procprobe,",
            ),
            "kernel/main.c": ("    userinit();", "    extern void process_probe_init(void);\n    process_probe_init();\n    userinit();"),
            "Makefile": ("UPROGS=\\\n", "UPROGS=\\\n\t$U/_proctest\\\n"),
        }
        for name, (old, new) in replacements.items():
            path = build / name
            source = path.read_text()
            assert source.count(old) == 1, f"Fixture anchor changed: {name}"
            path.write_text(source.replace(old, new))
        path = build / "kernel/syscall.c"
        path.write_text(path.read_text().replace(
            "extern uint64 sys_trace(void);",
            'extern uint64 sys_trace(void);\nextern uint64 sys_procprobe(void);',
        ).replace('[SYS_trace] "trace",', '[SYS_trace] "trace",\n[SYS_procprobe] "procprobe",'))
        for name, addition in {
            "kernel/sysproc.c": (ROOT / "tests/process_bridge.c").read_text(),
            "user/usys.pl": 'entry("procprobe");\n',
        }.items():
            path = build / name
            path.write_text(path.read_text() + "\n" + addition)
        with (logs / "build.txt").open("w") as log:
            log.write(f"Baseline HEAD: {baseline}\nUncommitted source SHA256:\n{fingerprints}\n")
            log.flush()
            subprocess.run(
                ["make", "-j2", "kernel/kernel", "fs.img"], cwd=build,
                stdout=log, stderr=subprocess.STDOUT, check=True,
            )
        for cpus in (1, 3):
            command = [
                "qemu-system-riscv64", "-machine", "virt", "-bios", "none",
                "-kernel", "kernel/kernel", "-m", "128M", "-smp", str(cpus),
                "-nographic", "-snapshot", "-global", "virtio-mmio.force-legacy=false",
                "-drive", "file=fs.img,if=none,format=raw,id=x0",
                "-device", "virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0",
            ]
            with (logs / f"cpu{cpus}.txt").open("wb") as log:
                log.write(f"CPUS={cpus}\nBaseline HEAD: {baseline}\n{' '.join(command)}\n".encode())
                with subprocess.Popen(
                    command, cwd=build, stdin=subprocess.PIPE,
                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                ) as emulator:
                    try:
                        read_until(emulator, b"$ ", log)
                        for shell_command, expected in (
                            ("proctest", b"LAB1 PROCESS PASS"),
                            ("trace 128 echo trace-regression", b"\ntrace-regression\n"),
                            ("usertests forkfork", b"ALL TESTS PASSED"),
                            ("usertests forktest", b"ALL TESTS PASSED"),
                            ("usertests reparent", b"ALL TESTS PASSED"),
                            ("usertests exitwait", b"ALL TESTS PASSED"),
                        ):
                            emulator.stdin.write((shell_command + "\n").encode())
                            emulator.stdin.flush()
                            output = read_until(emulator, b"$ ", log)
                            assert expected in output, output.decode(errors="replace")
                            if shell_command.startswith("trace"):
                                assert b"syscall exec ->" in output, "trace regression"
                            log.write(f"EXPECTED: {expected!r}; ACTUAL: found; shell returned\n".encode())
                        log.write(b"RESULT: PASS; runner exit status: 0\n")
                    finally:
                        emulator.terminate()
                        emulator.wait(timeout=5)
            print(f"CPUS={cpus}: P1-P9 and process/trace regressions PASS", flush=True)


if __name__ == "__main__":
    main()
