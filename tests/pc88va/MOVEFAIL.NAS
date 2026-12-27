; X3b. Test MOVE.EXE on two disposable 2HD images (move-test.py).
; Fail the indicated DOS call once in each child. Restore the vector
; before returning to COMMAND.COM. No resident code.
bits 16
cpu 8086
org 100h

%macro exercise 3
    mov byte [mode],%1
    mov byte [faults],0
    mov byte [renames],0
    mov word [params+2],%2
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
    cmp ax,1                    ; normal exit, MOVE reported an error
    jne %%bad
    cmp byte [faults],1
    jne %%bad
    cmp byte [renames],%3
    je %%ok
%%bad:
    inc byte [failed]
%%ok:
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
    mov ax,3521h
    int 21h
    mov [old21],bx
    mov [old21+2],es
    mov dx,inject
    mov ax,2521h
    int 21h

    ; Old destination backed up, promotion fails, old name restored.
    exercise 1,local_move,3
    exercise 1,cross_move,3
    ; Short input or extra data after the recorded size. No rename.
    exercise 2,cross_move,0
    exercise 3,cross_move,0
    ; Failed source deletion after successful promotion. Keep both copies.
    exercise 4,locked_move,2

    lds dx,[old21]
    mov ax,2521h
    int 21h
    push cs
    pop ds
    mov al,[failed]
    mov ah,4ch
    int 21h

inject:
    pushf
    cmp ah,56h
    jne .other
    inc byte [cs:renames]
    cmp byte [cs:mode],1
    jne .chain
    cmp byte [cs:renames],2
    je .deny
    jmp short .chain
.other:
    cmp byte [cs:faults],0
    jne .chain
    cmp byte [cs:mode],4
    jne .read
    cmp ah,41h
    je .deny
    jmp short .chain
.read:
    cmp ah,3fh
    jne .chain
    cmp byte [cs:mode],2
    jne .extra
    cmp cx,4096
    jne .chain
    xor ax,ax
    jmp short .success
.extra:
    cmp byte [cs:mode],3
    jne .chain
    cmp cx,1
    jne .chain
    mov ax,1
.success:
    inc byte [cs:faults]
    popf
    push bp
    mov bp,sp
    and word [bp+6],0fffeh
    pop bp
    iret
.deny:
    inc byte [cs:faults]
    popf
    push bp
    mov bp,sp
    or word [bp+6],1
    pop bp
    mov ax,5
    iret
.chain:
    popf
    jmp far [cs:old21]

old21       dd 0
mode        db 0
faults      db 0
renames     db 0
failed      db 0
params      dw 0,0,0,5ch,0,6ch,0
program     db 'MOVE.EXE',0
local_move  db local_end-$-1,' /Y SRC.BIN A:\OLD.BIN'
local_end   db 13
cross_move  db cross_end-$-1,' /Y SRC.BIN B:\OLD.BIN'
cross_end   db 13
locked_move db locked_end-$-1,' /Y RO.BIN B:\HOLD.BIN'
locked_end  db 13
            align 2
            times 512 db 0
stack_top:
