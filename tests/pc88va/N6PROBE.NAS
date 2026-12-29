; SPDX-License-Identifier: MIT
; Disposable VA guest. Install a known INT 1Ch target for one boot.
cpu 8086
bits 16
org 100h
    cmp byte [82h],'H'
    jne install
    ; Cover the resident INT 1Ch and forward every request unchanged.
    mov ax,351ch
    int 21h
    mov [previous],bx
    mov [previous+2],es
    mov dx,cover
    mov ax,251ch
    int 21h
    jmp stay
install:
    cmp byte [82h],'I'
    jne probe
    mov ax,352fh
    int 21h
    mov [previous2f],bx
    mov [previous2f+2],es
    mov dx,reset_probe
    mov ax,252fh
    int 21h
    mov ax,350ah
    int 21h
    mov [previous0a],bx
    mov [previous0a+2],es
    mov dx,count_frame
    mov ax,250ah
    int 21h
    mov ax,351ch
    int 21h
    mov [previous],bx
    mov [previous+2],es
    mov dx,handler
    mov ax,251ch
    int 21h
stay:
    mov dx,(resident_end-$$+100h+15)/16
    mov ax,3100h
    int 21h
handler:
    pushf
    cmp ax,036ah
    jne .forward
    popf
    jnc .error                 ; The wrapper must preserve entry flags.
    mov ax,0beefh
    mov bx,handler
    push cs
    pop es
.error:
    iret
.forward:
    popf
cover:
    jmp far [cs:previous]
previous dd 0
previous2f dd 0
previous0a dd 0
frames dw 0
count_frame:
    pushf
    inc word [cs:frames]
    popf
    jmp far [cs:previous0a]
; Swallow only the marked synthetic reset. Real DOS exits chain.
reset_probe:
    pushf
    cmp ax,1122h
    jne .forward
    cmp byte [cs:testing],1
    jne .forward
    mov byte [cs:testing],0
    popf
    iret
.forward:
    popf
    jmp far [cs:previous2f]
testing db 0
pending db 0
late_callback:
    mov byte [cs:pending],2
    iret
resident_end:

probe:
    mov ax,036ah
    stc
    int 1ch
    jnc fail
    cmp ax,0beefh
    jne fail
    mov [counter_seg],es
    cmp byte [82h],'A'
    je arm_exit
    cmp byte [82h],'V'
    je verify_exit
    cmp byte [82h],'/'
    je child
    ; After VA98 removal the synthetic handler must still head the chain.
    mov si,bx
    mov di,es
    mov ax,351ch
    int 21h
    cmp bx,si
    jne fail
    mov ax,es
    cmp ax,di
    jne fail
    mov ax,350ah
    int 21h
    cmp bx,count_frame
    jne fail
    mov ax,es
    cmp ax,di
    jne fail
    mov ax,352fh
    int 21h
    cmp bx,reset_probe
    jne fail
    mov ax,es
    cmp ax,di
    jne fail
    mov ax,4c00h
    int 21h
fail:
    cld
    mov ax,4cffh
    int 21h
; ES points into the fixture TSR, so a late delivery is safe even
; after this process exits and DOS reuses its memory.
arm_exit:
    cli
    mov byte [es:pending],1
    mov bx,late_callback
    mov cx,10
    mov ah,2
    int 1ch
    mov ax,4c00h
    int 21h
verify_exit:
    mov dx,[es:frames]
    mov bp,8
    xor cx,cx
    sti
.wait:
    mov ax,[es:frames]
    sub ax,dx
    cmp ax,10                  ; Seven frames would have fired the timer.
    jae .check
    loop .wait
    dec bp
    jnz .wait
    jmp fail
.check:
    cmp byte [es:pending],1
    jne fail
    mov ax,4c00h
    int 21h
child:
    push cs
    pop es
    cld
    mov si,80h
    mov di,tail
    mov cx,tail_end-tail
    repe cmpsb
    jne fail
    ; Delay zero means 65536 units. Let several frames pass before
    ; replacing it with a shorter request, all while outside DOS.
    cli
    mov bx,wrong
    xor cx,cx
    mov ah,2
    int 1ch
    cmp byte [events],0
    jne failed
    mov es,[counter_seg]
    mov dx,[es:frames]
    xor cx,cx
    mov bp,8
    sti
.zero:
    mov ax,[es:frames]
    sub ax,dx
    cmp ax,9
    jae replace_timer
    loop .zero
    dec bp
    jnz .zero
failed:
    sti
    jmp fail
replace_timer:
    cli
    cmp byte [events],0
    jne failed
    push cs
    pop es
    mov bx,wrong
    mov cx,1
    mov ah,2
    int 1ch
    mov bx,callback
    mov cx,10
    mov ah,2
    mov di,sp
    stc
    int 1ch
    jnc failed
    cmp sp,di
    jne failed
    cmp byte [events],0
    jne failed
    mov es,[counter_seg]
    mov dx,[es:frames]
    mov bp,8
    xor cx,cx
    std
    sti
.wait:
    mov ax,[es:frames]
    sub ax,dx
    cmp ax,12
    jae .check
    loop .wait
    dec bp
    jnz .wait
    cld
    jmp failed
.check:
    pushf
    pop ax
    cld
    test ax,400h
    jz failed
    cmp sp,di
    jne failed
    cmp byte [events],1
    jne failed
    ; VA98 fires before chaining to count_frame on the seventh IRQ.
    cmp word [elapsed],6
    jne failed
    cli
    push cs
    pop es
    mov bx,wrong
    mov cx,1
    mov ah,2
    int 1ch
    mov es,[counter_seg]
    mov byte [es:testing],1
    mov ax,1122h
    int 2fh
    cmp byte [es:testing],0
    mov byte [es:testing],0
    jne failed
    mov dx,[es:frames]
    mov bp,8
    xor cx,cx
    sti
.cancel:
    mov ax,[es:frames]
    sub ax,dx
    cmp ax,5
    jae .done
    loop .cancel
    dec bp
    jnz .cancel
    jmp fail
.done:
    cmp byte [events],1
    jne fail
    mov ax,4c2ah
    int 21h
wrong:
    mov byte [cs:events],80h
    iret
callback:
    inc byte [cs:events]
    mov es,[cs:counter_seg]
    mov ax,[es:frames]
    sub ax,dx
    mov [cs:elapsed],ax
    xor di,di
    mov es,di
    mov ds,di
    iret
counter_seg dw 0
elapsed dw 0
events db 0
tail db 3,' /L',13
tail_end:
