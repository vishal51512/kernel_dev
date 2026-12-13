"""Integration boot with isolated storage and local UDP and HTTP fixtures."""
import os
import select
import socket
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path


class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.end_headers()
        self.wfile.write(b"Nova HTTP fixture")


def reply(sock):
    data, sender = sock.recvfrom(512)
    assert data[12:] == b"\x04nova\x04test\0\0\1\0\1"
    response = data[:2] + bytes.fromhex("8180 0001 0001 0000 0000") + data[12:]
    response += bytes.fromhex("c00c 0001 0001 00000001 0004 0a000202")
    sock.sendto(response, sender)


def until(marker=b"nova> "):
    deadline = time.monotonic() + 8
    data = b""
    while not data.endswith(marker):
        if time.monotonic() >= deadline or vm.poll() is not None:
            raise RuntimeError(data)
        if select.select([vm.stdout], [], [], 0.1)[0]:
            data += os.read(vm.stdout.fileno(), 4096)
    assert b"PANIC" not in data, data
    return data.decode().replace("\r", "")


def send(line, expected="", marker=b"nova> "):
    vm.stdin.write(line.encode() + b"\n")
    vm.stdin.flush()
    result = until(marker)
    assert expected in result and ("Operation failed" not in result or expected == "Operation failed"), result
    return result


def monitor(command):
    control.sendall((command + "\n").encode())
    time.sleep(0.2)


with tempfile.TemporaryDirectory() as temp, socket.socket(socket.AF_UNIX) as control:
    disk = Path(temp, "scratch.img")
    subprocess.run([sys.executable, "tools/volume.py", disk, "build/hello.elf"], check=True)
    path = f"{temp}/monitor"
    vm = subprocess.Popen([
        *sys.argv[1:], "-display", "none", "-vga", "std", "-smp", "2",
        "-nic", "user,model=rtl8139", "-serial", "stdio", "-monitor", f"unix:{path},server=on,wait=off",
        "-drive", "format=raw,file=os.bin,index=0", "-drive", f"format=raw,file={disk},index=1",
    ], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    try:
        boot = until()
        assert "CPU 1 online" in boot and "FAT16 mounted" in boot, boot
        control.connect(path)
        send("cat /proc/tasks", "\n3\n")
        send("write /proc/mem 0", "Operation failed")
        send("mkdir projects")
        send("cd projects")
        send("touch hello.txt")
        send('write hello.txt "Hello World"')
        # Cross two cluster boundaries using the actual shell and ATA driver.
        chunks = [str(i).zfill(2) + "abcdefgh" * 6 for i in range(21)]
        send("write long.txt " + chunks[0])
        for chunk in chunks[1:]:
            send("append long.txt " + chunk)
        send("reboot", "FAT16 mounted")
        send("cd projects")
        send("cat long.txt", "".join(chunks))
        send("checksum long.txt", "CPU 1 FNV")
        send("write long.txt short")
        send("cat long.txt", "\nshort\n")
        send("rm long.txt")
        send("cd /")
        send("cd projects")
        send("cat hello.txt", "Hello World")
        send("edit hello.txt", "Hello World", b"Hello World")
        send("!", "Saved")
        send("cat hello.txt", "Hello World!")
        send("cd ..")
        send("rm projects", "Operation failed")
        send("cd projects")
        send("rm hello.txt")
        send("cd /")
        send("rm projects")
        send("checksum hello.elf", "CPU 1 FNV")
        send("run hello.elf", "Started PID 3")
        send("run hello.elf", "Started PID 4")
        send("nice 3 4")
        send("ps", "3    4")
        send("send 4 z")
        time.sleep(0.3)
        status = send("ps")
        assert "4    1" not in status and "3    4" in status, status
        send("kill 3")
        send("monitor", "Live tasks: 3")
        send("ask how much memory is free", "Free heap bytes")
        send("ask network failure", "Run net")
        send("taskz", "Did you mean tasks?")
        send("calc 13*3", "39")
        print("PASS: persistence, editor, SMP, ELF, IPC, scheduling and assistant")
        send("net", "IPv4 10.0.2.15")
        send("ping", "Echo reply")
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as dns:
            dns.bind(("127.0.0.1", 0))
            threading.Thread(target=reply, args=(dns,), daemon=True).start()
            send(f"dns nova.test 10.0.2.2 {dns.getsockname()[1]}", "\n10.0.2.2\n")
        with HTTPServer(("127.0.0.1", 0), Page) as http:
            threading.Thread(target=http.handle_request, daemon=True).start()
            send(f"http 10.0.2.2 {http.server_port}", "Nova HTTP fixture")
        print("PASS: DHCP, ARP, ICMP, DNS and HTTP")
        send("desktop", "Desktop ready")
        monitor("sendkey f3")
        monitor("sendkey x")
        monitor("sendkey ret")
        assert "Saved" in until()
        send("cat notes.txt", "\nx\n")
        screen = Path(temp, "desktop.ppm")
        time.sleep(.6)
        monitor(f"screendump {screen}")
        pixels = screen.read_bytes().split(b"\n", 3)[3]
        assert pixels[:3] == bytes.fromhex("103348")
        assert len(pixels) == 800 * 600 * 3 and bytes.fromhex("56e2c0") in pixels
        monitor("mouse_move 30 10")
        time.sleep(.4)
        monitor(f"screendump {screen}")
        assert pixels != screen.read_bytes().split(b"\n", 3)[3]
        vm.stdin.write(b"shutdown\n")
        vm.stdin.flush()
        assert vm.wait(timeout=5) == 0
        print("PASS: graphical terminal, Notepad, mouse and shutdown")
    finally:
        if vm.poll() is None:
            vm.terminate()
            vm.wait(timeout=5)
    contents = disk.read_bytes()
    assert contents[512:33*512] == contents[33*512:65*512]
