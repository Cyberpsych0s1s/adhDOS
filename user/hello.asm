[org 0xC0000000]
bits 32

buffer_size equ 256

_start:
    sub esp, buffer_size

    mov eax, 4
    mov ebx, 1
    mov ecx, msg
    mov edx, msg_len
    int 0x80

    cmp eax, msg_len
    jne error

    mov eax, 3
    mov ebx, 0
    mov ecx, esp
    mov edx, buffer_size
    int 0x80
    cmp eax, 0
    jle error
    mov esi, eax

    mov eax, 4
    mov ebx, 1
    mov ecx, reply
    mov edx, reply_len
    int 0x80
    cmp eax, reply_len
    jne error

    mov eax, 4
    mov ebx, 1
    mov ecx, esp
    mov edx, esi
    int 0x80
    cmp eax, esi
    jne error

    mov ebx, 0
    jmp exit

error:
    mov ebx, 1

exit:
    add esp, buffer_size
    mov eax, 1
    int 0x80
    jmp $

msg:       db "Enter a line: "
msg_len:   equ $ - msg
reply:     db "You typed: "
reply_len: equ $ - reply
