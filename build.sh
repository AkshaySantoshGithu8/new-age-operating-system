#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
flags=()
case ${1:-run} in desktop|test-desktop) flags+=(-DDESKTOP) ;; esac
nasm "${flags[@]}" -f bin boot/boot.asm -o build/boot.bin
gcc -std=c11 -Os -Wall -Wextra -Werror -ffreestanding -fno-pie -fno-stack-protector \
    -mno-red-zone -mgeneral-regs-only -c kernel/kernel.c -o build/kernel.o
nasm -f elf64 kernel/switch.asm -o build/switch.o
ld -T linker.ld -o build/kernel.elf build/kernel.o build/switch.o
objcopy -O binary build/kernel.elf build/kernel.bin
test "$(stat -c %s build/kernel.bin)" -le 32768
cat build/boot.bin build/kernel.bin > build/new-age.img
truncate -s 1M build/new-age.img
vm=(qemu-system-x86_64 -m 32M -nic none -no-reboot -drive file=build/new-age.img,format=raw,if=ide -debugcon file:build/debug.log)
case ${1:-run} in
  build) ;;
  test) python3 boot/test.py "${vm[@]}" ;;
  test-desktop) python3 boot/desktop.py "${vm[@]}" ;;
  run|desktop) [[ -e build/data.img ]] || truncate -s 1M build/data.img
       "${vm[@]}" -drive file=build/data.img,format=raw,if=ide,index=1 -display gtk ;;
  *) exit 2 ;;
esac
