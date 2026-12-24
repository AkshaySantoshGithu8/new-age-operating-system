#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
nasm -f bin boot/boot.asm -o build/boot.bin
printf '\xf4' > build/kernel.bin
test "$(stat -c %s build/kernel.bin)" -le 32768
cat build/boot.bin build/kernel.bin > build/new-age.img
truncate -s 1M build/new-age.img
vm=(qemu-system-x86_64 -m 32M -nic none -no-reboot -drive file=build/new-age.img,format=raw,if=ide -debugcon file:build/debug.log)
case ${1:-run} in
  build) ;;
  test) python3 boot/test.py "${vm[@]}" ;;
  run) "${vm[@]}" -display curses ;;
  *) exit 2 ;;
esac
