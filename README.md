# New Age OS

This repository has two independent builds. **build.sh** compiles our own BIOS boot sector and 64-bit C kernel. **os.sh** runs the earlier Linux experiment documented below. Both use Ubuntu as a development environment and QEMU as the virtual PC.

## Try the standalone OS

In PowerShell in this folder, run the following command. The QEMU window needs WSLg. Click inside to type. Ctrl+Alt+G releases captured input.

```powershell
wsl -d Ubuntu -- bash build.sh run
```

Try these commands in the guest. Use lowercase letters and spaces.

```text
help
write note hello world
ls
read note
inspect
off
```

Run the next command after the VM shuts down. Select a file with keys 1 through 8 or click its row. Press Q to power off. The viewer is read-only. Edit notes from the shell by writing the same name again.

```powershell
wsl -d Ubuntu -- bash build.sh desktop
```

The shell and viewer share **build/data.img**. Keep a backup outside build before cleaning generated files. The disk holds eight notes, each with a name of up to 11 characters and text of up to 51 characters. Only use this with the supplied QEMU setup. The driver writes sector zero of the primary IDE slave. Never attach a physical disk.

## Follow the code

| Step | Where to look | What happens |
|---|---|---|
| Build | [build.sh](build.sh) | NASM creates a 512-byte boot sector. GCC compiles C without a standard library. The linker places the kernel at 0x10000 using [linker.ld](linker.ld). The build limits the kernel binary to 32 KiB. |
| Boot | [boot.asm](boot/boot.asm) | QEMU's BIOS starts our sector. It reads 64 sectors, sets up a 2 MiB identity mapping, switches to 64-bit mode and calls the kernel. Desktop mode also copies the BIOS font. |
| Start | [kernel.c](kernel/kernel.c), start | Zero uninitialized globals, clear VGA text memory, print the greeting and test page reuse. |
| Memory | allocate and release | A 32-bit bitmap records which of 32 fixed 4 KiB pages are in use. The shell uses one for its input line. |
| Input | key, keyboard, schedule and terminal | Poll PS/2 scan codes, queue characters and alternate between two functions. They share one stack and return voluntarily. |
| Storage | transfer and command | Read or write a 512-byte IDE sector containing eight fixed records. There are no directories or crash recovery. |
| Shell | consume and command | Collect a line, separate words and run built-in commands. Try inspect before and after reading a file to see disk requests change. |
| Graphics | [desktop.h](kernel/desktop.h) | Draw a 320 by 200 pixel file viewer and handle mouse packets and key presses. This mode runs its own input loop. |

This is an educational prototype for QEMU. Interrupts stay disabled after startup. It has no preemptive scheduling, process isolation, executable loader, general window manager or support for arbitrary PCs. A kernel fault can stop the VM. The BIOS, compiler, firmware font and emulator are existing tools and components.

## Build and test

On a fresh Ubuntu x86-64 development host install the tools with `sudo apt-get update` and `sudo apt-get install gcc binutils nasm python3 qemu-system-x86 qemu-system-gui`. Each command below rebuilds the image. Tests use temporary disks and run without a display.

```powershell
wsl -d Ubuntu -- bash build.sh build
wsl -d Ubuntu -- bash build.sh test
wsl -d Ubuntu -- bash build.sh test-desktop
```

The [shell test](boot/test.py) checks VGA text, keyboard input, page reuse, disk activity and persistence across two boots. The [viewer test](boot/desktop.py) checks selection through the keyboard, framebuffer and mouse.

## Linux reference build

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
