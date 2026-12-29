; SPDX-License-Identifier: MIT
; Disposable VA guest. Without arguments write the six vectors and
; untrapped port reads to stdout for bytewise before/after comparison.
cpu 8086
bits 16
org 100h
    cld
    xor cx,cx
    mov cl,[80h]
    mov si,81h
.skip:
    jcxz report
    lodsb
    cmp al,' '
    jne child
    loop .skip
report:
    mov di,snapshot
    mov al,18h
    call vector
    mov al,7ch
    call vector
    mov al,7dh
    call vector
    mov al,1ch
    call vector
    mov al,0ah
    call vector
    mov al,2fh
    call vector
    in al,60h
    stosb
    in al,62h
    stosb
    mov dx,153h
    in al,dx
    stosb
    push ds
    mov ax,0a000h
    mov ds,ax
    mov al,[3feah]
    pop ds
    stosb
    ; A COM process receives the largest available memory block.
    mov ax,[2]
    mov bx,cs
    sub ax,bx
    stosw
    mov dx,snapshot
    mov cx,30
    mov bx,1
    mov ah,40h
    int 21h
    jc fail
    cmp ax,30
    jne fail
    mov ax,4c00h
    int 21h
vector:
    push es
    mov ah,35h
    int 21h
    mov ax,es
    pop es
    xchg ax,bx
    stosw
    xchg ax,bx
    stosw
    ret
fail:
    mov ax,4cffh
    int 21h
child:
    cmp byte [82h],'H'
    jne query
    cmp byte [83h],'A'
    je handles
    cmp byte [83h],'O'
    jne query
    jmp hook
    ; The INT 18h vector points into the resident PSP segment.
handles:
    mov ax,3518h
    int 21h
    cmp word [es:2ch],0
    jne fail
    mov di,18h
    mov cx,20
    mov al,0ffh
    repe scasb
    jne fail
    mov ax,4c00h
    int 21h
query:
    mov si,80h
    mov di,tail
    mov cx,tail_end-tail
    repe cmpsb
    jne fail
    mov ah,13h
    mov dx,2*(12*80+23)
    int 18h
    ; SETUP needs both edges via DX. Check the immediate read shares phase.
    in al,60h
    mov bl,al
    mov dx,60h
    mov cx,3
.edge:
    in al,dx
    xor bl,20h
    cmp al,bl
    jne fail
    loop .edge
    and al,5
    cmp al,4
    jne fail
    mov al,0e0h
    out 62h,al
    call response
    mov dx,62h
    mov al,0e0h
    out dx,al
    call response
    call screen
    mov dx,ready
    mov ah,09h
    int 21h
    mov ah,0
    int 18h
    cmp al,'a'
    jne fail
    mov ax,4c2ah
    int 21h
response:
    mov dx,60h
    in al,dx
    and al,5
    cmp al,5
    jne fail
    in al,62h
    mov bl,al
    mov dx,62h
    in al,dx
    mov bh,al
    cmp bx,12*80+23
    jne fail
    mov cx,3
.more:
    in al,62h
    test al,al
    jnz fail
    loop .more
    in al,60h
    test al,1
    jnz fail
    ret
tail db 10,' HELLO.C X',13
tail_end:
ready db 'QC READY',13,10,'$'
snapshot times 30 db 0

; End-of-test TSR forwards INT 18h to VA98. Removing VA98 from
; underneath this handler must fail without disturbing either hook.
hook:
    mov ax,3518h
    int 21h
    mov [previous],bx
    mov [previous+2],es
    mov dx,forward
    mov ax,2518h
    int 21h
    mov dx,(resident_end-$$+100h+15)/16
    mov ax,3100h
    int 21h
forward:
    jmp far [cs:previous]
previous dd 0
resident_end:

; QTEST runs both through EXEC and under /R. Save all three planes
; above the COM image, outside the test TSR's retained prefix.
screen:
    mov ax,0a000h
    mov ds,ax
    xor si,si
    mov di,save
    call copy_plane
    mov si,2000h
    call copy_plane
    mov si,8000h
    call copy_plane
    push ds
    pop es
    push cs
    pop ds
    xor di,di
    mov ax,' '
    call fill_plane
    mov word [es:0],542ah
    mov word [es:2],54aah
    mov di,2000h
    mov ax,0e1h
    call fill_plane
    mov di,8000h
    xor ax,ax
    call fill_plane
    mov cx,2
.poll:
    push cx
    mov ah,1
    int 18h
    pop cx
    cmp word [es:0],542ah
    jne .restore
    cmp word [es:2],0d42ah
    jne .restore
    cmp word [es:2000h],0e1h
    jne .restore
    push cx
    mov di,8000h
    mov ax,70h
    mov cx,80*25
    repe scasw
    pop cx
    jne .restore
    loop .poll
    ; Simulate the reverse-video menu and QuickC returning to DOS.
    mov word [es:2000h],0a5h
    mov ah,1
    int 18h
    cmp word [es:8000h],54h
    jne .restore
    xor ax,ax
    mov di,2000h
    call fill_plane
    ; Let VRTC finish before restoring the original VA attributes.
    mov cx,8
.wait:
    sti
    hlt
    cmp word [es:8000h],70h
    loopne .wait
.restore:
    pushf
    xor di,di
    mov si,save
    call copy_plane
    mov di,2000h
    call copy_plane
    mov di,8000h
    call copy_plane
    push cs
    pop es
    popf
    jne fail
    ret
copy_plane:
    mov cx,80*25
    rep movsw
    ret
fill_plane:
    mov cx,80*25
    rep stosw
    ret
save:
