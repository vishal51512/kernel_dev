"""Boot the actual raw image and drive the PS/2 keyboard via QEMU's monitor."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

image = Path("os.bin").read_bytes()
assert image[510:512] == b"\x55\xaa" and len(image) % 512 == 0

with tempfile.TemporaryDirectory() as temp:
    log = Path(temp, "serial")
    screen = Path(temp, "screen.ppm")
    vm = subprocess.Popen([
        *sys.argv[1:], "-display", "none", "-nic", "none", "-no-reboot",
        "-drive", "format=raw,file=os.bin", "-monitor", "stdio",
        "-serial", f"file:{log}",
    ], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True)

    def monitor(command):
        print(command, file=vm.stdin, flush=True)

    def wait_for(predicate):
        deadline = time.monotonic() + 8
        while True:
            output = log.read_text() if log.exists() else ""
            if vm.poll() is not None or "PANIC" in output or time.monotonic() > deadline:
                raise RuntimeError(f"Boot test failed. Serial log follows\n{output}")
            if predicate(output):
                return output
            time.sleep(0.04)

    def enter(keys):
        before = log.read_text().count("nova> ")
        for key in [*keys, "ret"]:
            monitor(f"sendkey {key} 20")
            time.sleep(0.06)
        return wait_for(lambda out: out.count("nova> ") > before)

    try:
        boot = wait_for(lambda out: "nova> " in out)
        assert "heap checks passed" in boot and sorted(re.search(r"Starting tasks: ([ABU]+)",boot)[1]) == list("ABU"), boot
        assert "help   tasks" in enter(["h", "e", "x", "backspace", "l", "p"])
        assert "Free heap bytes: 1048568" in enter("mem")
        enter("tasks")
        output = enter("tasks")
        counts = re.findall(r"A=(\d+) B=(\d+) U=(\d+)\nWorker steps=(\d+) User waits=(\d+)", output)
        assert len(counts) == 2 and all(int(a) < int(b) for a, b in zip(*counts)), output
        assert "Ring 3 demo" in enter("about")
        monitor(f"screendump {screen}")
        wait_for(lambda _: screen.exists() and screen.stat().st_size >= 720 * 400 * 3)
        assert len(set(screen.read_bytes().split(b"\n", 3)[3])) > 1
        enter("clear")
        assert "Unknown command" in enter("xyz")
        print(output.strip())
        print("PASS: boot, heap, keyboard, VGA, scheduling and user syscalls")
    finally:
        if vm.poll() is None:
            monitor("quit")
            try:
                vm.wait(timeout=3)
            except subprocess.TimeoutExpired:
                vm.kill()
                vm.wait()
