; X3c. Disposable 8086 fixtures for mem-test.py. No product dependencies.
bits 16
cpu 8086

%ifdef DEVICE
; A character device whose file name differs from its device name.
    dd -1
    dw 8000h,strategy,request
    db 'VADEV   '
packet dd 0
strategy:
    mov [cs:packet],bx
    mov [cs:packet+2],es
    retf
request:
    push es
    push bx
    les bx,[cs:packet]
    mov word [es:bx+3],100h
    cmp byte [es:bx+2],0
    jne .done
    mov word [es:bx+14],resident_end
    mov [es:bx+16],cs
.done:
    pop bx
    pop es
    retf
resident_end:

%elifdef KEEP
org 100h
; Keep a small program and environment. Change its own MCB name only.
; /DEBUG should find KEEP via PSP:2Ch, /C should group by MCB name.
    mov ax,cs
    dec ax
    mov es,ax
    mov di,8
    mov si,system
    cmp byte [82h],'S'
    je .copy
    mov si,dbcs
.copy:
    mov cx,8
    cld
    rep movsb
    mov dx,20h
    mov ax,3100h
    int 21h
system db 'system  '
dbcs   db 95h,5ch,82h,61h,'abc',81h     ; SJIS trail 5C, 61 and incomplete lead

%elifdef LOAD
org 100h
; Leave one small block above the JFP dictionary so its T mark is in
; a non-final system allocation. DOS owns no part of this extra block.
    mov sp,300h
    mov bx,30h
    mov ah,4ah
    int 21h
    jc fail
    mov ax,5800h
    int 21h
    push ax
    mov ax,5801h
    mov bx,2
    int 21h
    jc fail
    mov bx,4
    mov ah,48h
    int 21h
    jc fail
    pop bx
    mov bh,0
    mov ax,5801h
    int 21h
    jc fail
    mov dx,30h
    mov ax,3100h
    int 21h
fail:
    mov ax,4c01h
    int 21h

%elifdef OOM
org 100h
; Form 96 distinct 32-byte allocations with separate owners, then
; leave MEM just enough space for EXEC and startup, and a small heap.
; Restore ownership before DOS reclaims the parent's blocks on exit.
    mov sp,stack_top
    mov bx,(stack_top-$$+100h+15)/16
    mov ah,4ah
    int 21h
    jc finish
    mov [params+4],cs
    mov [params+8],cs
    mov [params+12],cs
    xor di,di
.add:
    mov bx,1
    mov ah,48h
    int 21h
    jc finish
    dec ax
    mov es,ax
    mov [blocks+di],ax
    inc ax
    mov [es:1],ax
    mov ax,di
    mov cl,5
    shr al,cl
    mov bx,di
    and bl,30
    shr bl,1
    mov ah,bl
    add ax,4141h
    mov [es:8],ax
    mov byte [es:10],0
    inc word [count]
    add di,2
    cmp di,192
    jb .add
    mov bx,0ffffh
    mov ah,48h
    int 21h
    sub bx,MINPARA+32+1
    jc finish
    mov ah,48h
    int 21h
    jc finish
    push cs
    pop es
    mov dx,program
    mov bx,params
    mov ax,4b00h
    int 21h
    push cs
    pop ds
    jc finish
    mov ah,4dh
    int 21h
    cmp ax,1
    jne finish
    dec byte [status]
finish:
    mov si,blocks
    mov cx,[count]
    jcxz .exit
.restore:
    mov es,[si]
    mov [es:1],cs
    add si,2
    loop .restore
.exit:
    mov al,[status]
    mov ah,4ch
    int 21h
params  dw 0,tail,0,5ch,0,6ch,0
program db 'MEM.EXE',0
tail    db 3,' /C',13
status  db 1
count   dw 0
blocks  times 96 dw 0
    align 2
    times 512 db 0
stack_top:

%elifdef TAIL
org 100h
; EXEC takes exactly 128 bytes from the command-tail pointer, including
; its count byte. Bytes beyond the count must be ignored. The last
; test presents a private wrapping MCB to AH=52h without touching DOS.
%macro child 2
    mov word [params+2],%1
    push cs
    pop es
    mov bx,params
    mov dx,program
    mov ax,4b00h
    int 21h
    push cs
    pop ds
    jc %%bad
    mov ah,4dh
    int 21h
    cmp ax,%2
    je %%pass
%%bad:
    inc byte [failures]
%%pass:
%endmacro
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
    child short_tail,0
    child long_tail,0
    child bad_count,1
    child bad_nul,1
    child bad_cr,1
    mov ax,3521h
    int 21h
    mov [old21],bx
    mov [old21+2],es
    mov ax,cs
    add ax,(fake-$$+100h)/16
    mov [head],ax
    mov dx,inject
    mov ax,2521h
    int 21h
    child short_tail,1
    lds dx,[old21]
    mov ax,2521h
    int 21h
    push cs
    pop ds
    cmp byte [faults],1
    je .exit
    inc byte [failures]
.exit:
    mov al,[failures]
    mov ah,4ch
    int 21h
inject:
    pushf
    cmp ah,52h
    jne .chain
    inc byte [cs:faults]
    push cs
    pop es
    mov bx,head+2
    popf
    iret
.chain:
    popf
    jmp far [cs:old21]
old21      dd 0
faults     db 0
failures   db 0
params     dw 0,0,0,5ch,0,6ch,0
program    db 'MEM.EXE',0
short_tail db 3,' /C /BAD',13
long_tail  db 127,' /C'
           times 124 db ' '
bad_count  db 128,' /C'
           times 124 db ' '
bad_nul    db 5,' /C',0,'X',13
bad_cr     db 5,' /C',13,'X',13
head       dw 0
           align 16
fake       db 'M'
           dw 0,0ffffh
           align 2
           times 512 db 0
stack_top:

%else
org 100h
; Write our PSP, first MCB and the 16-byte DOS allocation headers in
; address order. Include system subheaders, never program payloads.
    mov ah,52h
    int 21h
    mov ax,[es:bx-2]
    mov [first],ax
    mov [self],cs
    mov dx,self
    mov cx,4
    call write
    mov ax,[first]
.next:
    mov ds,ax
    mov di,ax
    add di,[3]
    inc di
    cmp di,ax
    jbe fail
    cmp di,0a000h
    ja fail
    call header
    mov si,ds
    cmp word [1],8
    jne .advance
    inc ax
.sub:
    cmp ax,di
    jae .advance
    mov ds,ax
    call header
    mov bx,ax
    add ax,[3]
    inc ax
    cmp ax,bx
    jbe fail
    jmp .sub
.advance:
    mov ds,si
    mov ax,di
    cmp byte [0],'M'
    je .next
    cmp byte [0],'Z'
    jne fail
    mov ax,4c00h
    int 21h
header:
    xor dx,dx
    mov cx,16
write:
    push ax
    mov bx,1
    mov ah,40h
    int 21h
    jc fail
    cmp ax,cx
    jne fail
    pop ax
    ret
fail:
    mov ax,4c01h
    int 21h
self dw 0
first dw 0
%endif
