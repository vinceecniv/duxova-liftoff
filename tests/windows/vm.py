#!/usr/bin/python3
"""Drive the VM with Windows. Runs in a container with QEMU; tests/windows/vm.sh calls it.

vm.py start [--cd F]... [--boot-stick] [--second] [--size 1920x1080] [--mem MB]
vm.py shot FILE.png | key KEY... | type TEXT | click X Y | double X Y | move X Y | wheel X Y STEPS | plug FILE | unplug | reset | quit
X and Y are pixels of a screen of 1920x1080.
"""
import argparse, json, os, shutil, socket, subprocess, sys, time
from pathlib import Path

RUN = Path("/vm")
KEYS = {" ": "spc", "\n": "ret", "-": "minus", "=": "equal", "/": "slash", ".": "dot", ",": "comma", ";": "semicolon", "'": "apostrophe", "\\": "backslash"}
SHIFT = {"_": "minus", "+": "equal", "?": "slash", ">": "dot", "<": "comma", ":": "semicolon", '"': "apostrophe", "|": "backslash", **{c: str((i + 1) % 10) for i, c in enumerate("!@#$%^&*()")}}


def qmp(*commands):
    s = socket.socket(socket.AF_UNIX); s.settimeout(20); s.connect(str(RUN / "windows.qmp")); f = s.makefile("rw"); f.readline()
    for name, arguments in (("qmp_capabilities", {}), *commands):
        f.write(json.dumps({"execute": name, "arguments": arguments}) + "\n"); f.flush()
        while "return" not in (reply := json.loads(f.readline())):
            if "error" in reply: sys.exit(str(reply["error"]))


def press(combo):
    qmp(("send-key", {"keys": [{"type": "qcode", "data": k} for k in combo.split("+")], "hold-time": 40})); time.sleep(0.06)


def send(*events): qmp(("input-send-event", {"events": list(events)}))
def move(x, y): send(*({"type": "abs", "data": {"axis": a, "value": round(int(v) * 32767 / size)}} for a, v, size in (("x", x, 1920), ("y", y, 1080)))); time.sleep(0.15)
def button(name):
    for down in (True, False): send({"type": "btn", "data": {"button": name, "down": down}}); time.sleep(0.05)


p = argparse.ArgumentParser(); p.add_argument("action"); p.add_argument("args", nargs="*"); p.add_argument("--cd", action="append", default=[]); p.add_argument("--mem", default="5120")
p.add_argument("--boot-stick"); p.add_argument("--second", action="store_true"); p.add_argument("--size", default="1920x1080"); a = p.parse_args()
if a.action == "start":
    w, h = a.size.split("x"); vars_, tpm = RUN / "windows.vars", RUN / "tpm"; tpm.mkdir(exist_ok=True); ovmf = "/usr/share/edk2/ovmf/OVMF_{}_4M.secboot.qcow2"
    if not vars_.exists(): shutil.copy(ovmf.format("VARS"), vars_)
    subprocess.run(["swtpm", "socket", "--tpm2", "--tpmstate", f"dir={tpm}", "--ctrl", f"type=unixio,path={tpm}/sock", "--daemon", "--terminate"], check=True)
    cmd = ["qemu-system-x86_64", "-enable-kvm", "-machine", "q35,smm=on", "-cpu", "host,hv_relaxed,hv_spinlocks=0x1fff,hv_vapic,hv_time", "-smp", "6", "-m", a.mem, "-global", "driver=cfi.pflash01,property=secure,value=on",
           "-drive", f"if=pflash,format=qcow2,readonly=on,file={ovmf.format('CODE')}", "-drive", f"if=pflash,format=qcow2,file={vars_}",
           "-chardev", f"socket,id=tpm,path={tpm}/sock", "-tpmdev", "emulator,id=tpm0,chardev=tpm", "-device", "tpm-crb,tpmdev=tpm0", "-rtc", "base=localtime",
           "-smbios", "type=1,manufacturer=LENOVO,product=21CBCTO1WW,version=ThinkPad X1 Carbon",  # a make of which the boot key is known
           "-device", f"virtio-vga,xres={w},yres={h}", "-display", "none", "-device", "qemu-xhci,id=usb", "-device", "usb-tablet,bus=usb.0", "-device", "usb-kbd,bus=usb.0",
           "-netdev", "user,id=n,hostfwd=tcp:0.0.0.0:2222-:22", "-device", "e1000e,netdev=n", "-qmp", f"unix:{RUN}/windows.qmp,server,nowait",
           "-drive", f"file={RUN}/windows.qcow2,if=none,id=disk,format=qcow2,discard=unmap,cache=unsafe", "-device", "nvme,drive=disk,serial=DUXOVA1,bootindex=2"]
    if a.second: cmd += ["-device", f"virtio-gpu-pci,xres=1280,yres=1024"]
    for i, cd in enumerate(a.cd): cmd += ["-drive", f"file={cd},if=none,id=cd{i},media=cdrom,readonly=on,format=raw", "-device", f"ide-cd,bus=ide.{i},drive=cd{i}" + (",bootindex=1" if i == 0 else "")]
    if a.boot_stick: cmd += ["-drive", f"file={a.boot_stick},if=none,id=stick,format=raw", "-device", "usb-bot,id=bot,bus=usb.0", "-device", "scsi-hd,bus=bot.0,drive=stick,vendor=SanDisk,product=Ultra Fit,removable=on"]
    subprocess.Popen(cmd, stdout=open(RUN / "windows.log", "w"), stderr=subprocess.STDOUT, start_new_session=True)
elif a.action == "plug":  # by its own name: the engine knows that of QEMU as a virtual disk, and refuses those
    qmp(("blockdev-add", {"driver": "raw", "node-name": "stick", "file": {"driver": "file", "filename": a.args[0], "cache": {"direct": False}}}), ("device_add", {"driver": "usb-bot", "id": "bot", "bus": "usb.0"}),
        ("device_add", {"driver": "scsi-hd", "id": "stickdisk", "bus": "bot.0", "drive": "stick", "vendor": "SanDisk", "product": "Ultra Fit", "removable": True}), ("qom-set", {"path": "/machine/peripheral/bot", "property": "attached", "value": True}))
elif a.action == "unplug": qmp(("device_del", {"id": "bot"})); time.sleep(2); qmp(("blockdev-del", {"node-name": "stick"}))
elif a.action == "shot": qmp(("screendump", {"filename": a.args[0], "format": "png"}))
elif a.action == "key":
    for k in a.args: press(k)
elif a.action == "type":
    for c in " ".join(a.args): press(KEYS.get(c) or (f"shift+{SHIFT[c]}" if c in SHIFT else f"shift+{c.lower()}" if c.isupper() else c))
elif a.action == "move": move(*a.args)
elif a.action == "click": move(*a.args); button("left")
elif a.action == "double": move(*a.args); button("left"); button("left")
elif a.action == "wheel":
    move(*a.args[:2])
    for _ in range(abs(int(a.args[2]))): button("wheel-down" if int(a.args[2]) > 0 else "wheel-up")
elif a.action == "reset": qmp(("system_reset", {}))
elif a.action == "quit": qmp(("quit", {}))
