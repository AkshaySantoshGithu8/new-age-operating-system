# New Age Linux

A small x86-64 operating system for experimenting in a virtual machine. The first goal is to understand what happens between starting a computer and typing a command.

## Boot from PowerShell

From this folder, run the following command. The first run builds if the images are missing.

```powershell
wsl -d Ubuntu -- bash os.sh run
```

Wait for the welcome message. You are now root inside the guest. Try these commands one at a time.

```sh
tour
cat /init
cat /proc/uptime
echo "my first file" > /root/note
cat /root/note
exit
```

Boot again and try `cat /root/note`. The file is gone because the guest stores everything in RAM. The VM has 512 MiB of memory, no network adapter and no attached storage disk. It has no graphical desktop, login protection or installed package manager. Use it for learning. Keep important files outside the VM.

## Follow one boot through the code

1. [os.sh](os.sh) runs on the host. It asks Ubuntu's package manager which generic kernel the virtual machine package depends on. It downloads that kernel and BusyBox as precompiled packages and unpacks them without installing them into WSL. The repository contains the custom OS scripts, not the upstream kernel source.
2. The build copies [rootfs](rootfs) into a temporary Linux directory. This directory represents the guest's top-level folder, called `/`. The build adds BusyBox and a shell, then packs the directory into `build/initramfs.gz`. This archive is the initial filesystem.
3. QEMU emulates a PC and loads `build/vmlinuz` directly, skipping a disk bootloader. Linux takes control of the virtual CPU, manages memory, starts device drivers and unpacks the archive.
4. Linux runs [rootfs/init](rootfs/init) as process number 1. This script makes BusyBox commands available and mounts three views of the running system. Look in `/dev` for devices, `/proc` for process and memory information, and `/sys` for hardware information.
5. The script starts an interactive shell. When you type `tour`, the shell finds [rootfs/bin/tour](rootfs/bin/tour) in `/bin` and runs it. When you exit the shell, process 1 powers off the VM.

## Make your first change

Edit the welcome line in `rootfs/init` on Windows. Save it with LF line endings. Then run these commands in PowerShell.

```powershell
wsl -d Ubuntu -- bash os.sh build
wsl -d Ubuntu -- bash os.sh test
wsl -d Ubuntu -- bash os.sh run
```

Check for your new greeting. Both run and test reuse existing images, so rebuild after each edit. The test boots the guest, checks PID 1, devices, sysfs, shell file access and tour, then shuts down. Look for `SELFTEST PASS` in `build/test.log`.

Next, add `cat /proc/uptime` to the tour script. Run it twice in one session. The first number changes because Linux generates this information when you read the file.

## Setup and updates

Tested with Ubuntu 26.04 LTS on x86-64 in WSL 2. For a fresh Ubuntu environment, run these commands inside Ubuntu.

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends qemu-system-x86 cpio
```

Refresh the package index and rebuild to pick up Ubuntu updates. Check `build/packages.txt` for the exact versions. Builds require internet access. Running an existing image works offline. Generated files are excluded from Git.
