#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
out=$PWD/build

build() (
    # Use a Linux filesystem for Unix permissions and symlinks, even on WSL.
    work=$(mktemp -d /tmp/new-age.XXXXXXXX)
    trap 'rm -rf -- "$work"' EXIT
    cp -R rootfs "$work/root"
    cd "$work"
    kernel=$(apt-cache depends linux-image-virtual | awk '/Depends: linux-image-[0-9].*-generic$/ {print $2; exit}')
    test -n "$kernel" || { echo "Cannot resolve Ubuntu virtual kernel. Refresh apt indexes." >&2; exit 1; }
    apt-get download "$kernel" busybox-static
    for deb in *.deb; do
        dpkg-deb -x "$deb" pkg
        dpkg-deb -W "$deb" >> packages.txt
    done
    mkdir -p root/{bin,dev,proc,sys,tmp,etc,root}
    install -m 755 "$(find pkg -type f -name busybox -print -quit)" root/bin/busybox
    ln -s busybox root/bin/sh
    chmod 755 root/init root/bin/tour
    cp packages.txt root/etc/packages
    (cd root && find . -print0 | cpio --null -o --format=newc --owner=0:0) | gzip -1 > initramfs.gz
    cp pkg/boot/vmlinuz-* "$out/vmlinuz"
    cp initramfs.gz packages.txt "$out/"
    cat packages.txt
)

boot() {
    qemu-system-x86_64 -m 512M -display none -serial stdio -monitor none \
        -nic none -no-reboot -kernel build/vmlinuz -initrd build/initramfs.gz \
        -append "console=ttyS0 rdinit=/init quiet panic=1 $1"
}

case ${1:-run} in
    build) build ;;
    run|test)
        if [[ ! -s build/vmlinuz || ! -s build/initramfs.gz ]]; then build; fi
        if [[ ${1:-run} == test ]]; then
            export -f boot
            timeout 90 bash -c 'boot selftest=1' | tee build/test.log
            grep -q '^SELFTEST PASS' build/test.log
        else
            boot ""
        fi ;;
    *) echo "Usage: bash os.sh [build|run|test]" >&2; exit 2 ;;
esac
