; SPDX-License-Identifier: MIT
; Compare a DOS write from GVRAM with the original ROM console.
cpu 8086
org 100h
        cmp word [2],0e000h
        jne fail
        cmp byte [82h],'R'
        jne .hook
        mov ax,4400h
        mov bx,1
        int 21h
        jc fail
        mov [stdflags],dl
        and dx,27h
        or dx,20h
        mov ax,4401h
        int 21h
        jc fail
.hook:  mov ax,3583h
        int 21h
        mov [old83],bx
        mov [old83+2],es
        mov dx,trace83
        mov ax,2583h
        int 21h
        cld
        mov ax,0d000h
        mov es,ax
        mov di,1000h
        mov si,body
        mov cx,body_end-body+1
        rep movsb
        mov ds,ax
        cmp byte [cs:82h],'S'
        je .string
        mov ax,4000h
        mov bx,1
        mov cx,body_end-body
        mov dx,1000h
        int 21h
        push cs
        pop ds
        jc .badwrite
        cmp ax,body_end-body
        je .restore
.badwrite:
        mov byte [write_failed],1
        jmp short .restore
.string:mov dx,1000h
        mov ah,09h
        int 21h
        push cs
        pop ds
.restore:
        push ds
        lds dx,[old83]
        mov ax,2583h
        int 21h
        pop ds
        cmp byte [82h],'R'
        jne .save
        mov dl,[stdflags]
        and dx,7
        mov ax,4401h
        mov bx,1
        int 21h
        jc fail
.save:  cmp byte [write_failed],0
        jne fail
        mov dx,filename
        xor cx,cx
        mov ah,3ch
        int 21h
        jc fail
        mov bx,ax
        mov dx,counts
        mov cx,8
        mov ah,40h
        int 21h
        jc fail
        mov ah,3eh
        int 21h
        mov ax,4c00h
        int 21h
fail:   mov ax,4c01h
        int 21h

trace83:
        pushf
        cmp ah,26h
        jne .attr
        inc word [cs:counts]
.attr:  cmp ah,27h
        jne .addr
        inc word [cs:counts+2]
.addr:  cmp ah,1ah
        jne .loc
        inc word [cs:counts+4]
.loc:   cmp ah,8
        jne .chain
        inc word [cs:counts+6]
.chain: popf
        jmp far [cs:old83]

stdflags db 0
write_failed db 0
old83   dd 0
counts  dw 0,0,0,0
filename db 'COUNTS.BIN',0
body:   db 27,'[2J',27,'[H'
%assign n 0
%rep 27
        db 'line to scroll ', '0'+n/10, '0'+n % 10, ': abcdefghijklmnopqrstuvwxyz 0123456789',13,10
%assign n n+1
%endrep
        db 27,'[31;7m', 'Reversed color test', 27,'[0m',13,10
        db 80 dup ('W'),'wrapped ASCII',13,10
        db 80 dup ('c'),13,'reset full row',13,10
        db 79 dup ('x'), 82h,0a0h,' after pair',13,10
        db 'before reset',13,'CR',13,10
        db 'before LF',10,'after LF',13,10
        db 'overwrite ',82h,0a0h,13,'overwrite ASCII',13,10
        db 27,'[36;7m','last line in reverse cyan',13,10,27,'[0m'
body_end: db '$'
