; SPDX-License-Identifier: MIT
; Disposable VA guest. Install a known INT 1Ch target for one boot.
cpu 8086
bits 16
org 100h
    cmp byte [82h],'I'
    jne probe
    mov ax,351ch
    int 21h
    mov [previous],bx
    mov [previous+2],es
    mov dx,handler
    mov ax,251ch
    int 21h
    mov dx,(resident_end-$$+100h+15)/16
    mov ax,3100h
    int 21h
handler:
    pushf
    cmp ax,036ah
    jne .forward
    popf
    jnc .error                 ; The wrapper must preserve entry flags.
    mov ax,0beefh
    mov bx,handler
    push cs
    pop es
.error:
    iret
.forward:
    popf
    jmp far [cs:previous]
previous dd 0
resident_end:

probe:
    mov ax,036ah
    stc
    int 1ch
    jnc fail
    cmp ax,0beefh
    jne fail
    cmp byte [82h],'/'
    je child
    ; Outside /MSC the synthetic handler must still head the chain.
    mov si,bx
    mov di,es
    mov ax,351ch
    int 21h
    cmp bx,si
    jne fail
    mov ax,es
    cmp ax,di
    jne fail
    mov ax,4c00h
    int 21h
fail:
    mov ax,4cffh
    int 21h
child:
    push cs
    pop es
    cld
    mov si,80h
    mov di,tail
    mov cx,tail_end-tail
    repe cmpsb
    jne fail
    mov bx,callback
    mov cx,10
    mov ah,02h
    mov di,sp
    stc
    int 1ch
    jnc fail
    cmp sp,di
    jne fail
    cmp byte [events],1
    jne fail
    mov ax,4c2ah
    int 21h
callback:
    jnc .done
    inc byte [cs:events]
.done:
    iret
events db 0
tail db 3,' /L',13
tail_end:
