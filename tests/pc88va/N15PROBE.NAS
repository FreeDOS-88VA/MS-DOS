; SPDX-License-Identifier: MIT
; Exercise a temporary graphics session with the project FEP.
cpu 8086
bits 16
org 100h
    mov ah,26h
    int 6fh
    push cs
    pop ds
    mov ah,40h
    int 18h

    ; ZENKAKU, nihongo, Space. No input reaches the document yet.
    mov cx,9
.reading:
    call request
    test ax,ax
    jnz fail
    loop .reading
    call request                 ; Return commits the selected candidate.
    cmp ax,200h
    jne fail
    mov cx,[packet+0eh]
    cmp cx,word_end-word_start
    jne fail
    mov es,[packet+10h]
    mov di,[packet+12h]
    mov si,word_start
    cld
    repe cmpsb
    jne fail
    call request                 ; ZENKAKU off
    test ax,ax
    jnz fail
    call request
    cmp ax,100h
    jne fail
    cmp word [packet+2],'b'
    jne fail
    mov al,42
    jmp short done
fail:
    xor al,al
done:
    push ax
    mov ah,41h
    int 18h
    pop ax
    mov ah,4ch
    int 21h

request:
    mov ah,1
    int 18h
    test bh,bh
    jz request
    mov [packet],ah
    xor ah,ah
    mov [packet+2],ax
    mov word [packet+5ah],0ffffh
    mov si,packet
    mov ah,41h
    int 6fh
    xor ah,ah
    int 18h
    mov ax,[packet+5ah]
    ret

word_start db 93h,0fah,96h,7bh,8ch,0eah ; Shift-JIS for nihongo
word_end:
packet times 100 db 0
