; X2d. Run on the disposable 2HD image made by exec-test.py --suite reloc.
bits 16
cpu 8086
org 100h

%ifdef CHILD
    ; MZ entry point. Verify the three batches of relocation words
    ; in the child itself. The first value in the file was zero.
    push cs
    pop ds
    mov dx,cs
    mov si,40h
    mov cx,205
    cld
.next:
    lodsw
    cmp ax,dx
    jne .wrong
    inc dx
    loop .next
    mov ax,4c2ah
    int 21h
.wrong:
    mov ax,4c01h
    int 21h
%else

%macro check 3
    mov dx,%1
    mov cx,%2
    call %3
    mov dx,%1
    call report
%endmacro
    mov sp,stack_top
    mov bx,(stack_top-$$+100h+15)/16
    mov ah,4ah
    int 21h
    jc fatal
    mov [params+4],cs
    mov [params+8],cs
    mov [params+12],cs
    mov dx,critical
    mov ax,2524h
    int 21h
    call largest
    mov [initial],bx
    mov bx,80h
    mov ah,48h
    int 21h
    jc fatal
    mov [overlay],ax
    mov [overlay+2],ax
    jmp short start
fatal:
    mov ax,4cffh
    int 21h
largest:
    mov bx,0ffffh
    mov ah,48h
    int 21h
    jnc fatal
    cmp ax,8
    jne fatal
    ret
start:
    check empty,0,load_overlay
    check one,1,load_overlay
    check batch,99,load_overlay
    check next,100,load_overlay
    check exact,198,load_overlay
    check last,205,load_overlay
    ; The deliberately short overlays have no resident code to run.
    ; Use a zero relocation factor for the old-kernel comparisons.
    mov word [overlay+2],0
    check cutfirst,-1,load_overlay
    check cutlast,-1,load_overlay
    check missing,-1,load_overlay
    mov es,[overlay]
    mov ah,49h
    int 21h
    jnc .released
    jmp fatal
.released:
    check resident,1,execute
    check table,1,execute
    check program,0,execute
    call largest
    cmp bx,[initial]
    mov dx,memory
    call report
    mov al,[errors]
    mov ah,4ch
    int 21h

; Return ZF on success. Inspect every word in the image and a guard.
load_overlay:
    mov [count],cx
    mov byte [faults],0
    mov es,[overlay]
    mov ax,7e7eh
    mov cx,1024
    xor di,di
    cld
    rep stosw
    push cs
    pop es
    mov bx,overlay
    mov ax,4b03h
    int 21h
    push cs
    pop ds
    jc .error
    cmp byte [faults],0
    jne .done
    cmp word [count],-1
    je wrong
    mov es,[overlay]
    xor di,di
    xor dx,dx
    cld
.verify:
    mov ax,dx
    cmp dx,[count]
    jae .plain
    add ax,[overlay+2]
.plain:
    scasw
    jne .done
    inc dx
    cmp dx,512
    jb .verify
    mov ax,7e7eh
    mov cx,512
    repe scasw
.done:
    ret
.error:
    cmp byte [faults],0
    jne .done
    cmp word [count],-1
    jne .done
    cmp ax,11
    ret
wrong:
    or sp,sp
    ret

; An actual disk error must produce INT 24h Fail and a failed EXEC.
execute:
    mov [count],cx
    mov byte [faults],0
    push cs
    pop es
    mov bx,params
    mov ax,4b00h
    int 21h
    push cs
    pop ds
    jc .io
    mov ah,4dh
    int 21h
    cmp word [count],0
    jne .done
    cmp byte [faults],0
    jne .done
    cmp ax,42
.done:
    ret
.io:
    cmp word [count],1
    jne .done
    cmp byte [faults],1
    jne .done
    cmp ax,11
    ret
critical:
    inc byte [cs:faults]
    mov al,3
    iret

report:
    mov bx,ok
    je .text
    inc byte [errors]
    mov bx,bad
.text:
    push bx
    mov si,dx
    cld
.next:
    lodsb
    or al,al
    jz .suffix
    mov dl,al
    mov ah,2
    int 21h
    jmp short .next
.suffix:
    pop dx
    mov ah,9
    int 21h
    ret

params   dw 0,80h,0,5ch,0,6ch,0
overlay  dw 0,0
count    dw 0
initial  dw 0
faults   db 0
errors   db 0
empty    db 'ZERO.EXE',0
one      db 'ONE.EXE',0
batch    db 'BATCH.EXE',0
next     db 'NEXT.EXE',0
exact    db 'EXACT.EXE',0
last     db 'LAST.EXE',0
cutfirst db 'CUTFIRST.EXE',0
cutlast  db 'CUTLAST.EXE',0
missing  db 'MISSING.EXE',0
resident db 'IOERR.EXE',0
table    db 'BADTAB.EXE',0
program  db 'PROGRAM.EXE',0
memory   db 'MEMORY',0
ok       db ' OK',13,10,'$'
bad      db ' FAIL',13,10,'$'
         align 2
         times 512 db 0
stack_top:
%endif
