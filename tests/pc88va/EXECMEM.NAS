; X2c. Use with exec-test.py on disposable media only.
bits 16
cpu 8086
org 100h

%ifdef CHILD_SP
    ; Inspect SS:SP before making a call or touching the stack.
    mov bp,sp
    cmp bp,CHILD_SP
    jne .bad
    mov ax,ss
    mov dx,cs
    cmp ax,dx
    jne .bad
    cmp word [bp],0
    jne .bad
    mov ax,4c2ah
    int 21h
.bad:
    mov ax,4c01h
    int 21h
%else

%define GOOD 012ah                    ; terminated normally with status 42
%macro exercise 2
    mov dx,%1
    call execute
    cmp ax,%2
    mov dx,%1
    call report
%endmacro

    mov sp,stack_top
    mov bx,(stack_top-$$+100h+15)/16
    mov ah,4ah
    int 21h
    jnc .ready
    jmp fatal
.ready:
    mov [params+4],cs
    mov [params+8],cs
    mov [params+12],cs
    mov ax,[2ch]
    mov [original_env],ax
    call largest
    mov [initial],bx
    exercise fit,GOOD
    exercise over,8
    exercise longfile,8
    exercise regular,GOOD
    exercise device,2
    exercise header,11
    exercise pages,8
    exercise badmin,8
    exercise maxmin,GOOD

    ; DOS scans at most 7FFFh bytes, including both NULs. Place
    ; the second at byte 8000h, inside our block but beyond the limit.
    mov bx,800h
    call alloc
    mov [params],ax
    mov es,ax
    xor di,di
    mov cx,7ffeh
    mov al,'A'
    cld
    rep stosb
    xor ax,ax
    stosw
    mov dx,regular
    call execute
    cmp ax,10
    mov dx,envlimit
    call report
    mov es,[params]
    mov word [params],0
    call release

    ; 4B03 loads raw bytes into the caller's block, with no PSP/stack.
    mov bx,1000h
    call alloc
    mov [overlay],ax
    mov es,ax
    mov word [es:0fefeh],0
    push cs
    pop es
    mov bx,overlay
    mov dx,over
    mov ax,4b03h
    int 21h
    push cs
    pop ds
    mov es,[overlay]
    mov dx,ovltest
    jc .bad_overlay
    cmp word [es:0fefeh],005ah
    jmp short .show_overlay
.bad_overlay:
    or dx,dx
.show_overlay:
    call report
    mov es,[overlay]
    call release

    ; Remove the environment temporarily to set an exact child limit.
    ; Leave 40h paragraphs, including its PSP and the stack word.
    mov word [2ch],0
    call largest
    sub bx,41h
    call alloc
    mov [ballast],ax
    call largest
    cmp bx,40h
    je .limited
    jmp fatal
.limited:
    exercise small,GOOD
    exercise smallover,8
    mov es,[ballast]
    call release

    ; Use a private parent environment. Consume all available memory,
    ; so even the child's environment copy must fail.
    mov bx,4
    call alloc
    mov [2ch],ax
    mov es,ax
    xor di,di
    mov si,env
    mov cx,env_end-env
    cld
    rep movsb
    call largest
    call alloc
    mov [ballast],ax
    call largest
    or bx,bx
    jz .full
    jmp fatal
.full:
    mov dx,regular
    call execute
    mov dx,envtest
    cmp ax,8
    jne .report_env
    mov ax,[2ch]
    dec ax
    mov es,ax
    mov ax,cs
    cmp [es:1],ax                    ; a borrowed block must stay ours
    jne .report_env
    mov es,[2ch]
    xor di,di
    mov si,env
    mov cx,env_end-env
    cld
    repe cmpsb
.report_env:
    call report
    mov es,[ballast]
    call release
    mov ax,[2ch]
    mov dx,[original_env]
    mov [2ch],dx
    dec ax
    mov es,ax
    mov dx,cs
    cmp [es:1],dx
    jne .already_free
    inc ax
    mov es,ax
    call release
.already_free:
    exercise again,GOOD
    call largest
    cmp bx,[initial]
    mov dx,memory
    call report
    mov al,[errors]
    mov ah,4ch
    int 21h

; Return DOS error, or 0100h + normal termination code.
execute:
    push cs
    pop es
    mov bx,params
    mov ax,4b00h
    int 21h
    push cs
    pop ds
    jc .done
    mov ah,4dh
    int 21h
    or ah,ah
    jnz .abnormal
    inc ah
.done:
    ret
.abnormal:
    mov ax,0ffffh
    ret

largest:
    mov bx,0ffffh
    mov ah,48h
    int 21h
    jnc fatal
    cmp ax,8
    jne fatal
    ret
alloc:
    mov ah,48h
    int 21h
    jc fatal
    ret
release:
    mov ah,49h
    int 21h
    jc fatal
    ret
fatal:
    mov dx,setup
    mov ah,9
    int 21h
    mov ax,4cffh
    int 21h

; Report comparison result before proceeding to the next case.
report:
    mov bx,ok
    je .print
    inc byte [errors]
    mov bx,bad
.print:
    push bx
    mov si,dx
    cld
.text:
    lodsb
    or al,al
    jz .suffix
    mov dl,al
    mov ah,2
    int 21h
    jmp short .text
.suffix:
    pop dx
    mov ah,9
    int 21h
    ret

params       dw 0,tailbuf,0,5ch,0,6ch,0
overlay      dw 0,0
original_env dw 0
ballast      dw 0
initial      dw 0
errors       db 0
fit          db 'FIT.COM',0
over         db 'OVER.COM',0
longfile     db 'LONG.COM',0
regular      db 'NORMAL.EXE',0
device       db 'NUL',0
header       db 'HEADER.EXE',0
pages        db 'PAGES.EXE',0
badmin       db 'BADMIN.EXE',0
maxmin       db 'MAXMIN.EXE',0
envlimit     db 'ENVLIMIT',0
small        db 'SMALL.COM',0
smallover    db 'LOWOVER.COM',0
again        db 'AGAIN.EXE',0
ovltest      db 'OVERLAY',0
envtest      db 'PARENT',0
memory       db 'MEMORY',0
env          db 'X2=TEST',0,0
env_end:
ok           db ' OK',13,10,'$'
bad          db ' FAIL',13,10,'$'
setup        db 'SETUP ERROR',13,10,'$'
tailbuf      db 0,13
             times 126 db 0
             align 2
             times 512 db 0
stack_top:
%endif
