; X2: run only on disposable 2HD media from fat-fail.py.
; Inspired by tsupplis/msdos40-kernel 810e47c test/fatwrite.asm.
; Fail a FAT lookup during a growing write. On a VA the ROM floppy
; call is INT 80h. Each FAT occupies two 1024-byte sectors on track 0.
bits 16
cpu 8086
org 100h
%ifndef WRITE_BYTES
%define WRITE_BYTES 2048
%endif
    mov dx,file
    mov ax,3d02h
    int 21h
    jc early
    mov [handle],ax
    mov ax,3580h
    int 21h
    mov [rom],bx
    mov [rom+2],es
    mov dx,critical
    mov ax,2524h
    int 21h
%ifndef DISK_FULL
    mov dx,floppy
    mov ax,2580h
    int 21h
%endif

    mov bx,[handle]
    mov dx,pattern
    mov cx,WRITE_BYTES
    mov ah,40h
    int 21h
    mov [result],ax
    jnc restore
    mov byte [carry],'1'
restore:
    push ds
    lds dx,[rom]
    mov ax,2580h
    int 21h
    pop ds
    mov bx,[handle]
    mov ah,3eh
    int 21h
    jc early
    mov ah,0dh
    int 21h
    mov ax,[result]
    mov di,hexval+3
    mov cx,4
    call digits
    mov al,[first]
    mov di,fat1+1
    call bytehex
    mov al,[second]
    mov di,fat2+1
    call bytehex
    mov al,[errors]
    mov di,errval+1
    call bytehex
    mov dx,line
    mov ah,9
    int 21h
    mov ax,4c00h
%ifdef ALLOCATION
    ; DOS may return a short write of zero bytes on allocation failure.
    cmp word [result],0
    je finish
%endif
    cmp byte [carry],'1'
    jne failed
finish:
    int 21h
early:
    mov dx,other
    mov ah,9
    int 21h
failed:
    mov ax,4c01h
    int 21h

bytehex:
    mov cx,2
digits:
    mov dl,al
    and dl,15
    add dl,'0'
    cmp dl,'9'
    jbe put
    add dl,7
put:
    mov [di],dl
    dec di
    ror ax,1
    ror ax,1
    ror ax,1
    ror ax,1
    loop digits
    ret

critical:
    inc byte [cs:errors]
    mov al,3                    ; Fail
    iret

floppy:
    pushf
    cmp byte [cs:errors],0      ; fault only until DOS reports the first error
    jne chain
    cmp ah,81h                  ; read, no ROM retries
    jne chain
    or cx,cx                    ; drive A, track 0
    jnz chain
    cmp dh,3                    ; second sector, primary FAT
    jne mirror
    inc byte [cs:first]
    jmp short fault
mirror:
    cmp dh,5                    ; second sector, mirror FAT
    jne chain
    inc byte [cs:second]
fault:
    mov ah,0bh                  ; CRC error
    popf
    stc
    retf 2
chain:
    popf
    jmp far [cs:rom]

rom     dd 0
handle  dw 0
result  dw 0
file    db 'A:\X2DATA.BIN',0
other   db 'X2 OPEN/CLOSE ERROR',13,10,'$'
line    db 'X2 CF='
carry   db '0 AX='
hexval  db '0000 FAT='
fat1    db '00/'
fat2    db '00 INT24='
errval  db '00',13,10,'$'
first   db 0
second  db 0
errors  db 0
pattern times WRITE_BYTES db 5ah
