; SPDX-License-Identifier: MIT
; On a disposable disk, sample one word in each plane before and after
; CLS. Only touch memory covered by this COM program's allocation.
cpu 8086
org 100h
        mov ax,cs
        cmp ax,9000h
        jae fail
        cmp word [2],0e000h
        jne fail
        cmp byte [80h],0
        je markers
        cmp byte [82h],'H'
        je exercise
markers:
        mov ax,0a000h
plane:  mov es,ax
        cmp byte [80h],0
        je check
        mov [es:4000h],ax
check:  cmp [es:4000h],ax
        jne fail
        add ax,1000h
        cmp ax,0e000h
        jb plane
        mov ax,4c00h
        int 21h
fail:   mov ax,4c01h
        int 21h

; Run from the fourth plane with a high stack and a high DOS buffer.
; Verify the rest of the allocation after repeated interrupt entries.
exercise:
        cld
        mov ax,0a000h
fill:   mov es,ax
        xor di,di
        mov cx,8000h
        rep stosw
        add ax,1000h
        cmp ax,0e000h
        jb fill
        mov di,100h
        mov si,high
        mov cx,endhigh-high
        rep movsb
        mov ax,es
        cli
        mov ss,ax
        mov sp,0fffeh
        sti
        push cs
        mov bx,back
        push bx
        jmp 0d000h:100h
back:   mov ax,cs
        cli
        mov ss,ax
        mov sp,0fffeh
        sti
        mov ds,ax
        mov ax,0a000h
scan:   mov es,ax
        xor di,di
        mov cx,8000h
        cmp ax,0d000h
        jne verify
        ; Exclude the copied code and the active stack.
        mov di,200h
        mov cx,7600h
verify: repe scasw
        jne failed
        add ax,1000h
        cmp ax,0e000h
        jb scan
        mov dx,good
        mov ah,9
        int 21h
        int 20h
failed: jmp fail
good    db 'HIGH MEMORY OK',13,10,'$'
high:   push cs
        pop ds
        mov dx,100h+msg-high
        mov ah,9
        int 21h
        mov bx,1
        mov dx,100h+msg-high
        mov cx,stop-msg
        mov ah,40h
        int 21h
        retf
msg     db 'HIGH DOS TEXT',13,10
stop    db '$'
endhigh:
