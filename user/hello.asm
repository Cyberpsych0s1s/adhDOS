[org 0xC0000000]
bits 32

_start:
    mov eax, 4
    mov ebx, 1
    mov ecx, msg
    mov edx, msg_len
    int 0x80

    ; Exit successfully only if write returned the exact byte count.
    xor ebx, ebx
    cmp eax, msg_len
    setne bl
    mov eax, 1
    int 0x80

    jmp $

msg:     db "Hello from userspace!", 10
msg_len: equ $ - msg
