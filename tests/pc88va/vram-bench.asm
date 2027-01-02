; SPDX-License-Identifier: MIT
; Emulator-only probe. Payload is supplied by vram-bench.py.
cpu 8086
org 100h
buffer equ 1000h

        mov ax,cs
        cmp ax,9000h
        jae fail
        cmp word [2],0e000h     ; VRAM.COM grants this COM all four planes.
        jne fail
        mov ax,4000h
        mov bx,1
        mov cx,setup_end-setup
        mov dx,setup
        int 21h
        jc fail
        cmp ax,setup_end-setup
        jne fail

        ; Adapt the vram-guard large allocation check: fill each plane,
        ; then replace part of the last with the DOS source buffer.
        cld
        mov ax,0a000h
.fill:  mov es,ax
        xor di,di
        mov cx,8000h
        rep stosw
        add ax,1000h
        cmp ax,0e000h
        jb .fill
        mov di,buffer
        mov si,body
        mov cx,body_end-body
        rep movsb

        push ds
        push es                 ; D000h, far from DOS conventional memory.
        pop ds
        mov ax,4000h
        mov bx,1
        mov cx,body_end-body
        mov dx,buffer
        call begin_trace
        int 21h
        call end_trace
        pop ds
        jc fail
        cmp ax,body_end-body
        jne fail

        cld
        mov ax,0a000h
.scan:  mov es,ax
        xor di,di
        mov cx,8000h
        cmp ax,0d000h
        je .last
        repe scasw
        jne fail
        add ax,1000h
        jmp short .scan
.last:  mov cx,buffer/2
        repe scasw
        jne fail
        mov cx,body_end-body
        mov si,body
        repe cmpsb
        jne fail
        mov cx,(10000h-buffer-(body_end-body))/2
        repe scasw
        jne fail
        mov ax,4c00h
        int 21h
fail:   mov ax,4c01h
        int 21h

; Markers set only ignored bits in vaeg's 0153h handler. Preserve both the
; caller's flags and registers, and make the port read/write atomic.
%macro trace_marker 2
%1:     pushf
        cli
        push ax
        push dx
        mov dx,153h
        in al,dx
        or al,%2
        out dx,al
        pop dx
        pop ax
        popf
        ret
%endmacro
trace_marker begin_trace, 20h
trace_marker end_trace, 0a0h

setup:  db 27,'[2J',27,'[H'
%ifdef SCROLL
        db 27,'[99;1H'         ; Clamped to the bottom of the DOS text split.
%endif
setup_end:
body:   incbin 'payload.bin'
body_end:
%if (body_end-body) % 2 || (body_end-body) >= 10000h-buffer || body_end == body
    %error payload must be nonempty, even-sized, and leave a canary suffix
%endif
