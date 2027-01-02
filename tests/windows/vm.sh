#!/usr/bin/env bash
# Windows 11 in a VM, with a TPM, Secure Boot and a USB stick. Everything is in out/windows.
# Usage: tests/windows/vm.sh fetch      the evaluation of Microsoft (90 days), the drivers and OpenSSH
#                            install    about 15 minutes, nobody has to do anything; replaces the VM
#                            start [--second] | save | restore | down
#                            run COMMAND...    in PowerShell, as administrator and without a desktop
#                            open COMMAND...   on the desktop of the user, as if somebody started it
#                            put FILE... | get FILE    to and from C:\test
#                            shot NAME | key ... | type ... | click X Y | plug FILE | unplug | reset
set -euo pipefail
cd "$(dirname "$0")/../.."; here=$PWD/out/windows; mkdir -p "$here/shots"; box=liftoff-windows-vm
vm() { podman exec "$box" python3 /tests/windows/vm.py "$@"; }
ssh_=(-i "$here/key" -p 2222 -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=4)
run() { ssh "${ssh_[@]}" jane@127.0.0.1 "powershell -NoProfile -EncodedCommand $(printf '$ProgressPreference="SilentlyContinue"; %s' "$*" | iconv -t UTF-16LE | base64 -w0)"; }
up() { podman container exists $box || podman run -d --name $box --device /dev/kvm --security-opt label=disable -p 127.0.0.1:2222:2222 -v "$here:/vm" -v "$PWD/tests:/tests:ro" -v "${STICKS:-$here}:/sticks" duxova-builder sleep infinity > /dev/null; podman start $box > /dev/null; }
wait_() { for _ in $(seq "${1:-60}"); do run exit 2> /dev/null && return; sleep 2; done; echo "Windows does not answer" >&2; return 1; }
get() { [ -f "$here/$1" ] || { curl -fL --retry 5 -C - -o "$here/$1.part" "$2" && mv "$here/$1.part" "$here/$1"; }; }
action=${1:-}; shift || :
case $action in
  fetch)
    get windows11-eval.iso 'https://go.microsoft.com/fwlink/?linkid=2334167&clcid=0x409&culture=en-us&country=us' & get virtio-win.iso https://fedorapeople.org/groups/virt/virtio-win/direct-downloads/stable-virtio/virtio-win.iso & 
    get openssh.msi https://github.com/PowerShell/Win32-OpenSSH/releases/download/10.4.0.0p1-Preview/OpenSSH-Win64-v10.4.0.0.msi; wait
    echo "788d8643464a01eb63640a2fd746f9ed23d106b5a901a35f88dc8cd40e446ac9  $here/openssh.msi" | sha256sum -c ;;
  install)
    up; vm quit 2> /dev/null || :; sleep 1; [ -f "$here/key" ] || ssh-keygen -q -t ed25519 -N "" -C liftoff-test -f "$here/key"
    rm -rf "$here/answers"; mkdir "$here/answers"; cp tests/windows/autounattend.xml tests/windows/setup.ps1 "$here/key.pub" "$here/openssh.msi" "$here/answers/"
    podman exec $box sh -c 'cd /vm && xorriso -as mkisofs -quiet -J -r -V ANSWERS -o answers.iso answers && rm -rf windows.vars tpm windows.qcow2 && qemu-img create -q -f qcow2 windows.qcow2 80G'
    vm start --cd /vm/windows11-eval.iso --cd /vm/answers.iso --cd /vm/virtio-win.iso "$@"; for _ in $(seq 12); do sleep 1; vm key ret 2> /dev/null || :; done ;;  # "Press any key to boot from CD"
  start) up; vm start "$@" ;;
  wait) wait_ "$@" ;;
  save) cd "$here"; cp --reflink=auto windows.qcow2 saved.qcow2; cp windows.vars saved.vars; rm -rf saved.tpm; cp -r tpm saved.tpm ;;
  restore) cd "$here"; cp --reflink=auto saved.qcow2 windows.qcow2; cp saved.vars windows.vars; rm -rf tpm; cp -r saved.tpm tpm ;;
  run) run "$@" ;;
  open) run "Unregister-ScheduledTask -TaskName liftoff -Confirm:\$false -ErrorAction SilentlyContinue; \$a = New-ScheduledTaskAction -Execute cmd.exe -Argument '/c start \"\" /b $*'; Register-ScheduledTask -TaskName liftoff -Action \$a -Principal (New-ScheduledTaskPrincipal -UserId jane -LogonType Interactive -RunLevel Limited) | Out-Null; Start-ScheduledTask liftoff" ;;
  put) for file in "$@"; do tar -C "$(dirname "$file")" -cf - "$(basename "$file")" | ssh "${ssh_[@]}" jane@127.0.0.1 'tar -xf - -C C:/test'; done ;;
  get) ssh "${ssh_[@]}" jane@127.0.0.1 "tar -cf - -C C:/test $1" | tar -xf - -C "${2:-$here}" ;;
  shot) vm shot "/vm/shots/$1.png" ;;
  key|type|click|double|move|wheel|plug|unplug|reset|quit) vm "$action" "$@" ;;
  down) vm quit 2> /dev/null || :; podman rm -f -t 1 $box > /dev/null ;;
  *) sed -n 2,10p "$0"; exit 1 ;;
esac
