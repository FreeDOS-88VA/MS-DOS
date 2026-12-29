; Disposable vaeg fixture. The first argument selects seed or check mode.
cpu 8086
bits 16
org 100h
    mov dx,153h
    in al,dx
    and al,0fh
    cmp al,1
    jne fail
    mov ax,0a000h
    mov es,ax
    mov di,3feah
    cmp byte [80h],0
    je child
    cmp byte [82h],'S'
    jne check
    mov byte [es:di],0a2h
check:
    cmp byte [es:di],0a2h
    jne fail
    mov ax,4c00h
    int 21h
child:
    cmp byte [81h],13
    jne fail
    mov si,5ch
    call blank
    mov si,6ch
    call blank
    cmp byte [es:di],0a4h
    jne fail
    mov byte [es:di],5bh
    ; Leave a different system bank selected for the launcher to restore.
    in al,dx
    and al,0f0h
    out dx,al
    mov ax,4c2ah
    int 21h
fail:
    mov ax,4cffh
    int 21h
blank:
    lodsb
    or al,al
    jnz fail
    mov cx,11
.next:
    lodsb
    cmp al,' '
    jne fail
    loop .next
    ret
