; Test only. Toggle raw mode on the inherited console handle around
; COMMAND prompts. Check that the starting and ending modes match.
bits 16
cpu 8086
org 100h

    cmp byte [80h],2
    jne error
    xor bx,bx
    mov ax,4400h
    int 21h
    jc error
    test dl,80h
    jz error
    mov si,enabled
    cmp byte [82h],'R'
    je enable
    cmp byte [82h],'C'
    jne error
    mov si,disabled
    test dl,20h
    jz error
    jmp short change
enable:
    test dl,20h
    jnz error
change:
    xor dl,20h
    xor dh,dh
    mov ax,4401h
    int 21h
    jc error
    mov ax,4400h
    int 21h
    jc error
    test dl,20h
    jz cooked
    cmp si,enabled
    jne error
    jmp short good
cooked:
    cmp si,disabled
    jne error
good:
    mov dx,si
    mov ah,09h
    int 21h
    mov ax,4c00h
    int 21h
error:
    mov dx,failed
    mov ah,09h
    int 21h
    mov ax,4c01h
    int 21h
enabled  db 'RAW ON',13,10,'$'
disabled db 'RAW OFF',13,10,'$'
failed   db 'MODE ERROR',13,10,'$'
