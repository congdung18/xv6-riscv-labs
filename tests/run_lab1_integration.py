import hashlib
from pathlib import Path
import subprocess

from run_lab1_process import read_until


ROOT = Path(__file__).resolve().parents[1]


def main():
    logs = ROOT / "docs" / "lab1-integration-tests"
    logs.mkdir(parents=True, exist_ok=True)
    with (logs / "build.txt").open("w") as log:
        for path in sorted((*ROOT.glob("kernel/*.[ch]"), ROOT / "Makefile",
                            ROOT / "user/sysinfotest.c", ROOT / "user/user.h",
                            ROOT / "user/usys.pl")):
            log.write(f"{path.relative_to(ROOT)} SHA256 {hashlib.sha256(path.read_bytes()).hexdigest()}\n")
        log.flush()
        subprocess.run(["make", "-j2", "kernel/kernel", "fs.img"], cwd=ROOT,
                       stdout=log, stderr=subprocess.STDOUT, check=True)
    for cpus in (1, 3):
        command = [
            "qemu-system-riscv64", "-machine", "virt", "-bios", "none",
            "-kernel", "kernel/kernel", "-m", "128M", "-smp", str(cpus),
            "-nographic", "-snapshot", "-global", "virtio-mmio.force-legacy=false",
            "-drive", "file=fs.img,if=none,format=raw,id=x0",
            "-device", "virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0",
        ]
        with (logs / f"cpu{cpus}.txt").open("wb") as log:
            log.write(f"CPUS={cpus}\n".encode())
            with subprocess.Popen(command, cwd=ROOT, stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as emulator:
                try:
                    read_until(emulator, b"$ ", log)
                    for shell_command, expected in (
                        ("sysinfotest", b"LAB1 SYSINFO PASS"),
                        ("filetest", b"All Person B File Tests PASSED"),
                        ("trace 8388608 sysinfotest", b"syscall sysinfo ->"),
                        ("trace 128 echo trace-regression", b"syscall exec ->"),
                        ("usertests forkfork", b"ALL TESTS PASSED"),
                        ("usertests reparent", b"ALL TESTS PASSED"),
                        ("usertests exitwait", b"ALL TESTS PASSED"),
                    ):
                        emulator.stdin.write((shell_command + "\n").encode())
                        emulator.stdin.flush()
                        output = read_until(emulator, b"$ ", log, timeout=180)
                        assert expected in output, output.decode(errors="replace")
                        if shell_command.startswith("trace 8388608"):
                            assert b"LAB1 SYSINFO PASS" in output
                    log.write(b"RESULT: PASS\n")
                finally:
                    emulator.terminate()
                    emulator.wait(timeout=5)
        print(f"CPUS={cpus}: integration PASS", flush=True)


if __name__ == "__main__":
    main()
