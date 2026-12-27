; X3e. Inspect ASSIGN using its DOS multiplex call, then test ordinary
; and extended FCBs on a pair of disposable disks with B assigned to A.
bits 16
cpu 8086
org 100h

%ifdef TD
; On VA2 B is a floppy, C is native BD0. B=C must route both private
; DISKCOPY calls to that unit. Read one sector only. No format or write.
    mov ax,440dh
    mov bx,2
    mov cx,08f6h
    mov dx,identity
    int 21h
    jc fail
    cmp word [identity],0d600h
    jne fail
    ; Align the transfer area to a 512-byte boundary within this COM.
    mov ax,cs
    add ax,(end_code-$$+100h+15)/16+31
    and ax,0ffe0h
    mov [buffer],ax
    mov es,ax
    mov word [es:0],0
    mov al,0
    call raw
    jc fail
    mov al,1
    call raw
    pushf
    mov al,3
    call raw
    jc fail
    popf
    jc fail
    mov es,[buffer]
    cmp word [es:0],0ffe9h     ; FAT12 media byte and reserved entry
    jne fail
    cmp byte [es:2],0ffh
    jne fail
    mov ax,4c00h
    int 21h
fail:
    mov ax,4c01h
    int 21h
raw:
    mov [packet],al
    mov byte [packet+1],0ffh
    mov ax,440dh
    mov bx,2
    mov cx,08f7h
    mov dx,packet
    int 21h
    jc .done
    cmp byte [packet+1],1
    cmc
.done:
    ret
identity dw -1
packet db 0,0
       dw 1,1
buffer dw 0
end_code:

%else
    cmp byte [82h],'F'
    je exercise
    mov ax,0600h
    int 2fh
    cmp al,0ffh
    jne .write
    mov ax,0601h
    int 2fh
    mov [resident],es
    mov ax,[es:2ch]
    mov [envseg],ax
    mov ax,es
    dec ax
    mov es,ax
    mov ax,[es:1]
    mov [owner],ax
    mov ax,[es:3]
    mov [paragraphs],ax
.write:
    mov dx,resident
    mov cx,8
    mov bx,1
    mov ah,40h
    int 21h
    jc fail
    cmp ax,8
    jne fail
    mov ax,4c00h
    int 21h
fail:
    mov ax,4c01h
    int 21h
resident   dw 0
envseg     dw 0
owner      dw 0
paragraphs dw 0

exercise:
    mov ah,19h
    int 21h
    mov [original],al
    mov dl,1
    mov ah,0eh
    int 21h
    mov ah,19h
    int 21h
    cmp al,1
    jne fail
    mov dx,dta
    mov ah,1ah
    int 21h
    mov word [arg],fcb
    call pair
    mov word [arg],ext
    call pair
    mov dl,[original]
    mov ah,0eh
    int 21h
    mov al,[failed]
    mov ah,4ch
    int 21h
pair:
    mov byte [wanted],0         ; keep 00h even though default is now B
    call test_fcb
    mov byte [wanted],2         ; explicit B
test_fcb:
    mov al,[wanted]
    mov [fcb],al
    mov ah,11h
    call invoke
    mov ah,0fh
    call invoke
    mov byte [fcb+32],0
    mov byte [dta],0
    mov ah,14h
    call invoke
    cmp byte [dta],'A'          ; A:SAME.TXT is different from B:SAME.TXT
    je .ok
    inc byte [failed]
.ok:
    mov ah,10h
invoke:
    mov dx,[arg]
    int 21h
    or al,al
    jnz .bad
    mov al,[wanted]
    cmp [fcb],al
    je .ret
.bad:
    inc byte [failed]
.ret:
    ret
original db 0
failed   db 0
wanted   db 0
arg dw 0
ext db 0ffh,0,0,0,0,0,0
fcb db 0,'SAME    TXT'
    times 25 db 0
dta times 128 db 0
%endif
