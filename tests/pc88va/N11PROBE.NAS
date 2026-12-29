; SPDX-License-Identifier: MIT
; Disposable VA guest. Record the vector, exercise the shim, or supply
; a live handler to check that VA98 leaves existing FEPs alone.
cpu 8086
bits 16
org 100h
    cmp byte [82h],'S'
    je snapshot
    cmp byte [82h],'I'
    jne check_live
    mov dx,handler
    mov ax,256fh
    int 21h
    mov dx,(resident_end-$$+100h+15)/16
    mov ax,3100h
    int 21h
handler:
    mov ax,1234h
    iret
resident_end:
check_live:
    cmp byte [82h],'L'
    jne child
    mov ax,6affh
    int 6fh
    cmp ax,1234h
    jne fail
    jmp success
snapshot:
    mov ax,356fh
    int 21h
    mov [vector],bx
    mov [vector+2],es
    mov bx,1
    mov dx,vector
    mov cx,4
    mov ah,40h
    int 21h
    jc fail
    cmp ax,4
    jne fail
    mov ax,4c00h
    int 21h
vector dd 0
fail:
    cld
    mov ax,4cffh
    int 21h
child:
    mov ax,356fh
    int 21h
    cmp word [es:bx+0dh],'AT'
    jne fail
    cmp word [es:bx+0fh],'OK'
    jne fail
    cmp byte [es:bx+17h],30h
    jne fail
    mov ax,26ffh
    int 6fh
    cmp ax,2600h
    jne fail
    mov ax,ds
    mov cx,es
    cmp ax,cx
    jne fail
    cld
    mov di,dx
    mov cx,100h
    xor al,al
    repe scasb
    jne fail
    mov si,dx
    mov di,dx
    add di,52h
    mov cx,9
    mov ax,0beefh
    rep stosw
    mov ax,6affh
    int 6fh
    cmp ax,6a00h
    jne fail
    mov ah,64h
    int 6fh
    or dx,dx
    jnz fail
    mov dx,5678h
    mov ah,65h
    int 6fh
    mov bl,0
.next:
    mov ah,6
    add ah,bl
    int 6fh
    mov ax,6affh
    int 6fh
    cmp al,bl
    jne bad
    inc bl
    cmp bl,6
    jb .next
    mov dx,3456h
    mov ax,0ffffh
    stc
    int 6fh
    jnc bad
    cmp ax,0ff00h
    jne bad
    cmp dx,3456h
    jne bad
    mov ah,64h
    int 6fh
    cmp dx,5678h
    jne bad
    push cs
    pop ds
    mov ah,26h
    int 6fh
    cmp dx,si
    jne bad
    mov di,dx
    add di,52h
    mov cx,9
    mov ax,0beefh
    repe scasw
    jne bad
success:
    mov ax,4c2ah
    int 21h
bad:
    jmp fail
