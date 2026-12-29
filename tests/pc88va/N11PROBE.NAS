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
    cmp byte [83h],'R'         ;SR runs with the resident hooks active.
    jne .record
    mov ah,40h
    int 18h
.record:
    mov dx,153h
    in al,dx
    mov [mapping],al
    and al,0fh
    cmp al,1
    jne fail
    mov ax,0a000h
    mov es,ax
    mov al,[es:3feah]
    mov [sw3],al
    mov ax,356fh
    int 21h
    mov [vector],bx
    mov [vector+2],es
    mov bx,1
    mov dx,vector
    mov cx,6
    mov ah,40h
    int 21h
    jc fail
    cmp ax,6
    jne fail
    mov ax,4c00h
    int 21h
vector dd 0
mapping db 0
sw3 db 0
fail:
    cld
    mov ax,4cffh
    int 21h
child:
    call before_session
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
    ; Even during the session, do not write into the wrapper itself.
    mov ah,41h
    int 6fh
    cmp word [si+5ah],0beefh
    jne bad
    push cs
    pop ds
    call raw_key
    call graphics
success:
    mov ax,4c2ah
    int 21h
bad:
    jmp fail

before_session:
    mov si,keydata
    mov ax,41ffh
    int 6fh
    cmp word [keydata+5ah],0beefh
    jne bad
    mov ah,40h
    int 18h
    call bank
    cmp al,1
    jne bad
    ret

raw_key:
    ; If SI wraps, an unchecked store would hit keydata+58h.
    mov ax,cs
    add ax,(keydata-$$+100h)/16
    mov ds,ax
    mov si,0fffeh
    mov ah,41h
    int 6fh
    push cs
    pop ds
    cmp word [keydata+58h],0cafeh
    jne bad
    mov si,keydata
    mov cx,1234h
    mov ax,41ffh
    stc
    int 6fh
    jnc bad
    cmp ax,4100h
    jne bad
    cmp cx,1234h
    jne bad
    cmp si,keydata
    jne bad
    cmp word [si+2],1e61h
    jne bad
    cmp word [si+5ah],100h
    jne bad
    cmp word [si+5ch],0faceh
    jne bad
    ret

bank:
    mov dx,153h
    in al,dx
    and al,0fh
    ret

graphics:
    mov ax,40a5h
    mov dx,5678h
    std
    stc
    int 18h
    jnc .bad
    cld
    cmp ax,40a5h
    jne .bad
    cmp dx,5678h
    jne .bad
    call bank
    cmp al,4
    jne .bad
    ; A repeated start must not clear the plane again.
    mov ax,0c800h
    mov es,ax
    mov word [es:0],5555h
    mov ah,40h
    int 18h
    cmp word [es:0],5555h
    jne .bad
    mov ah,41h
    int 18h
    call bank
    cmp al,1
    jne .bad
    ; Leave graphics active at exit to exercise EXEC cleanup.
    mov ah,40h
    int 18h
    call bank
    cmp al,4
    jne .bad
    ret
.bad:
    jmp fail

align 16
keydata:
    dw 0,1e61h
    times 58h-($-keydata) db 0
    dw 0cafeh,0beefh,0faceh
