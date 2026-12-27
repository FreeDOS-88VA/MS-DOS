; X3d. Read the volume ID on scratch drive B, or inject DOS errors
; for a LABEL child. The parent never changes any on-disk data.
bits 16
cpu 8086
org 100h

%ifdef SHOW
    mov dx,dta
    mov ah,1ah
    int 21h
    mov dx,fcb
    mov ah,11h
    int 21h
    mov dx,empty
    test al,al
    jnz .print
    mov dx,dta+8
.print:
    mov bx,1
    mov cx,11
    mov ah,40h
    int 21h
    jc .fail
    cmp ax,11
    jne .fail
    mov ax,4c00h
    int 21h
.fail:
    mov ax,4c01h
    int 21h
fcb db 0ffh,0,0,0,0,0,8,2,'???????????'
    times 25 db 0
empty times 11 db 0
dta times 128 db 0
%else
    mov sp,stack_top
    mov bx,(stack_top-$$+100h+15)/16
    mov ah,4ah
    int 21h
    jnc .ready
    mov ax,4c02h
    int 21h
.ready:
    mov [params+4],cs
    mov [params+8],cs
    mov [params+12],cs
    mov al,[82h]
    mov [mode],al
    cmp al,'R'
    jne .install
    mov word [params+2],prompt
.install:
    mov ax,3521h
    int 21h
    mov [old21],bx
    mov [old21+2],es
    mov dx,inject
    mov ax,2521h
    int 21h
    push cs
    pop es
    mov bx,params
    mov dx,program
    mov ax,4b00h
    int 21h
    push cs
    pop ds
    jc .unhook
    mov ah,4dh
    int 21h
    test ah,ah
    jnz .unhook
    test al,al
    jz .unhook
    mov al,1
    cmp byte [mode],'B'
    jne .once
    inc al
.once:
    cmp al,[faults]
    jne .unhook
    dec byte [status]
.unhook:
    lds dx,[old21]
    mov ax,2521h
    int 21h
    push cs
    pop ds
    mov al,[status]
    mov ah,4ch
    int 21h

inject:
    pushf
    cmp ah,13h
    jne .read
    cmp byte [cs:mode],'D'
    jne .chain
    inc byte [cs:faults]
    mov al,0ffh                 ; FCB delete
    popf
    iret
.read:
    cmp ah,3fh
    jne .create
    test bx,bx
    jnz .chain
    cmp byte [cs:mode],'R'       ; standard input
    je .fail
    jmp short .chain
.create:
    cmp ah,5bh
    jne .close
    cmp cx,8
    jne .chain
    inc byte [cs:creates]
    cmp byte [cs:mode],'B'       ; fail creation and rollback
    je .fail
    cmp byte [cs:mode],'F'       ; too many open files on first create
    jne .chain
    cmp byte [cs:creates],1
    je .fail
    jmp short .chain
.close:
    cmp ah,3eh
    jne .chain
    cmp byte [cs:mode],'C'
    jne .chain
    cmp byte [cs:creates],1
    jne .chain
    cmp byte [cs:faults],0
    jne .chain
.fail:
    inc byte [cs:faults]
    popf
    push bp
    mov bp,sp
    or word [bp+6],1
    pop bp
    mov ax,4
    iret
.chain:
    popf
    jmp far [cs:old21]

old21 dd 0
mode db 0
creates db 0
faults db 0
status db 1
params dw 0,tail,0,5ch,0,6ch,0
program db 'LABEL.COM',0
tail db end_tail-$-1,' B:NEWLABEL'
end_tail db 13
prompt db 3,' B:',13
    align 2
    times 512 db 0
stack_top:
%endif
