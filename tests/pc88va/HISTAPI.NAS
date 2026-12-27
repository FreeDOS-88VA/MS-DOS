; Probe console input outside COMMAND and force a transient reload.
cpu 8086
bits 16
org 100h

    mov dx,buffered
    mov ah,09h
    int 21h
    mov dx,buf
    mov ah,0ah
    xor bx,bx
    xor cx,cx
    int 21h
    cmp byte [buf+1],2
    jne error
    cmp word [buf+2],780bh       ; Up and lowercase x
    jne error
    cmp byte [buf+4],13
    jne error
    mov dx,cooked
    mov ah,09h
    int 21h
    xor bx,bx
    mov cx,128
    mov dx,buf
    mov ah,3fh
    int 21h
    jc error
    cmp ax,4
    jne error
    cmp word [buf],790bh         ; Up and lowercase y
    jne error
    cmp word [buf+2],0a0dh
    jne error
    mov dx,raw
    mov ah,09h
    int 21h
    mov ah,07h
    int 21h
    cmp al,0bh
    jne error
    ; Fill only the last 48 KiB of the memory DOS assigned to this COM.
    ; Keep the executing image and stack well below it.
    mov ax,[2]
    mov bx,cs
    sub ax,bx
    jc error
    cmp ax,1c00h
    jb error
    sub ax,0c00h
    add ax,bx
    mov es,ax
    xor di,di
    mov cx,6000h
    mov ax,0a55ah
    cld
    rep stosw
    mov dx,success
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
buffered db 'BUFFERED>','$'
cooked   db 13,10,'COOKED>','$'
raw      db 13,10,'RAW>','$'
success  db 13,10,'CONSOLE API PASS',13,10,'$'
failed   db 13,10,'CONSOLE API FAIL',13,10,'$'
buf      db 128,4,'TOOL',13
         times 123 db 0
