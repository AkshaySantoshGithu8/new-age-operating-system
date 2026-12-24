bits 16
org 0x7c00
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    sti
    ; BIOS reads sectors 1..64 into physical address 0x10000.
    mov si, packet
    mov ah, 0x42
    int 0x13
    jc failure
%ifdef DESKTOP
    mov ax, 0x13
    int 0x10
    ; Copy the firmware 8x8 font before leaving real mode.
    mov ax, 0x1130
    mov bh, 3
    int 0x10
    push ds
    push es
    pop ds
    xor ax, ax
    mov es, ax
    mov si, bp
    mov di, 0x5000
    mov cx, 2048
    cld
    rep movsb
    pop ds
    mov byte [0x4000], 1
%else
    mov byte [0x4000], 0
%endif
    cli
    in al, 0x92
    or al, 2
    out 0x92, al

    ; Identity map the low 2 MiB with one large page.
    xor ax, ax
    mov es, ax
    mov di, 0x1000
    mov cx, 6144
    cld
    rep stosw
    mov word [0x1000], 0x2003
    mov word [0x2000], 0x3003
    mov word [0x3000], 0x83
    mov eax, 0x20
    mov cr4, eax
    mov eax, 0x1000
    mov cr3, eax
    mov ecx, 0xc0000080
    rdmsr
    or eax, 1 << 8
    wrmsr
    lgdt [descriptor]
    mov eax, cr0
    or eax, 0x80000001
    mov cr0, eax
    jmp 8:long_mode
failure:
    mov al, '!'
    out 0xe9, al
    cli
    hlt

align 8
packet: db 16,0
    dw 64,0,0x1000
    dq 1
gdt: dq 0, 0x00af9a000000ffff, 0x00cf92000000ffff
descriptor: dw 23
    dd gdt
bits 64
long_mode:
    mov ax, 16
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov rsp, 0x90000
    cld
    mov al, 'L'
    out 0xe9, al
    call 0x10000
    hlt
times 510-($-$$) db 0
dw 0xaa55
