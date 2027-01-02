; SPDX-License-Identifier: MIT
; Disposable disk only: B installs a non-chaining INT 83h poison handler.
; E verifies the handler saw exactly the positive control, then verifies
; VRAM.COM's rejection-only vector. S exercises the native DOS console.
cpu 8086
org 100h
        jmp start
poison:
        inc word [cs:count]
        mov ax,0a583h
        iret
count:  dw 0
resident_end:

start:  cld
        mov al,[82h]
        cmp al,'B'
        je begin
        cmp al,'E'
        je end_test
        cmp al,'S'
        je screen_test
        cmp al,'T'
        je mode_test
        cmp al,'D'
        je scroll_test
        cmp al,'H'
        je hide_keys
        cmp al,'L'
        je abandon_keys
        cmp al,'X'
        je wrong_int20
        cmp al,'R'
        je rollback_test
        cmp al,'C'
        je show_cursor
        cmp al,'G'
        je graphics
        cmp al,'V'
        je graphics
        cmp al,'A'
        je active_test
        jmp fail
begin:  mov dx,hide
        mov cx,hide_end-hide
        call write
        mov ax,2583h
        mov dx,poison
        int 21h
        mov ax,2565h           ;Test-only pointer to the resident counter.
        mov dx,count
        int 21h
        mov ah,26h
        int 83h               ;Positive control: trace and poison both fire.
        cmp ax,0a583h
        jne fail
        mov al,20h
        call mark
        mov dx,(resident_end-$$+100h+15)/16
        mov ax,3100h
        int 21h
end_test:
        mov al,0a0h
        call mark
        mov ah,25h
        int 83h               ;Deliberate rejected call OUTSIDE measured window.
        jnc fail
        cmp ax,0ffffh
        jne fail
        mov ax,3565h
        int 21h
        cmp word [es:bx],1
        jne fail
        mov dx,verified
        mov ah,9
        int 21h
        jmp success
mark:   pushf
        cli
        mov ah,al
        mov dx,153h
        in al,dx
        or al,ah
        out dx,al
        popf
        ret

rollback_test:
        cmp word [2],0a000h    ;No change to the arena ceiling.
        jne fail
        mov dx,153h
        in al,dx
        and al,1fh
        cmp al,1               ;TVRAM, not GVRAM, remains mapped.
        jne fail
        mov ax,5641h
        mov cl,0f2h
        int 0dch
        cmp ax,5643h
        je fail
        mov ah,26h
        int 83h
        cmp ax,0ffffh          ;The rejection hook did not install.
        je fail
        jmp success

; Seed or verify every word in all four planes. Restore the exact map
; byte before enabling interrupts or calling DOS; use a disposable disk.
graphics:
        pushf
        cli
        mov dx,153h
        in al,dx
        mov ah,al
        and al,1fh
        cmp al,1
        jne .badmap
        mov al,ah
        push ax
        xor al,5
        out dx,al
        mov ax,0a000h
.plane: mov es,ax
        xor di,di
        mov cx,8000h
        cmp byte [82h],'V'
        je .verify
        rep stosw
        jmp short .next
.verify:repe scasw
        jne .restore
.next:  add ax,1000h
        cmp ax,0e000h
        jb .plane
        clc
.restore:
        pop ax
        out dx,al
        jc .badmap
        popf
        jmp success
.badmap:popf
        jmp fail

active_test:
        cmp word [2],0e000h
        jne fail
        mov ax,5641h
        mov cl,0f2h
        int 0dch
        cmp ax,5643h
        jne fail
        jmp success

show_cursor:
        mov dx,show
        mov cx,show_end-show
        call write
        jmp success
screen_test:
        mov dx,setup
        mov cx,setup_end-setup
        call write
        mov bp,220             ;Lines past the native RSA compaction limit.
.again: mov dx,row
        mov cx,row_end-row
        call write
        dec bp
        jnz .again
        mov dx,exercise
        mov cx,exercise_end-exercise
        call write
        mov ax,5641h
        mov cl,0f6h
        int 0dch
        cmp ax,5648h
        jne fail
        cmp dx,0604h           ;Position after the delete, reverse index, and text.
        jne fail
        jmp success
mode_test:
        mov dx,mode20
        mov cx,mode20_end-mode20
        call write
        jmp success
scroll_test:
        mov bp,35
.line:  mov dx,row
        mov cx,row_end-row
        call write
        dec bp
        jnz .line
        jmp success
hide_keys:
        mov dx,setup
        mov cx,setup_end-setup
        call write
        jmp success
abandon_keys:
        mov ah,62h
        int 21h
        mov dx,bx
        inc dx                  ; In-range, but not the current PSP.
        xor bx,bx
        mov cx,12f8h
        call lease
        cmp ax,5641h
        jne fail
        or bx,bx
        jnz fail
        cmp cx,12f8h
        jne fail
        mov ax,ds
        inc ax
        cmp dx,ax
        jne fail
        dec dx
        call lease
        cmp ax,564ah
        jne fail
        mov [lease_row],bx
        mov [lease_pos],dx

        ; Give a real child enough memory to try a misdirected INT 20h
        ; (its caller CS is our PSP) and then exit normally.
        mov sp,800h
        push ds
        pop es
        mov bx,80h
        mov ah,4ah
        int 21h
        jc fail
        mov [exec_tail+2],ds
        mov [exec_fcb1+2],ds
        mov [exec_fcb2+2],ds
        mov dx,self
        mov bx,exec_block
        mov ax,4b00h
        int 21h
        jc fail
        mov ah,4dh
        int 21h
        or ax,ax
        jnz fail

        mov bx,2                ; Verify we still own the row and hide the cursor.
        mov dx,[lease_pos]
        call lease
        cmp ax,564ah
        jne fail
        mov bx,[lease_row]
        pushf
        cli
        mov dx,153h
        in al,dx
        mov ah,al
        and al,0e0h
        or al,1
        out dx,al
        mov cx,0a000h
        mov es,cx
        mov word [es:bx],'!'
        test word [es:7ef8h],0200h
        mov al,ah
        out dx,al
        jnz .visible
        popf
        mov ax,4c2ah           ; Deliberately leave the lease outstanding.
        int 21h
.visible:
        popf
        jmp short fail

; Child: old-style terminate via the owner's PSP:0, with an INT 22h
; continuation back here. DOS must not treat this as the owner's exit.
wrong_int20:
        mov es,[16h]
        mov ax,es:[0ah]
        mov [old_exit],ax
        mov ax,es:[0ch]
        mov [old_exit+2],ax
        mov word es:[0ah],.returned
        mov es:[0ch],cs
        mov [parent+2],es
        jmp far [parent]
.returned:
        push cs
        pop ds
        mov es,[16h]
        mov ax,[old_exit]
        mov es:[0ah],ax
        mov ax,[old_exit+2]
        mov es:[0ch],ax
        jmp short success

lease:  mov ax,5641h
        mov cl,0f8h
        int 0dch
        ret
lease_row dw 0
lease_pos dw 0
old_exit dd 0
parent  dw 0,0
self    db 'A:\TAKEOVER.COM',0
exec_block dw 0
exec_tail dw child_tail,0
exec_fcb1 dw 5ch,0
exec_fcb2 dw 6ch,0
child_tail db 2,' X',13

success:
        mov ax,4c00h
        int 21h
fail:   mov ax,4c01h
        int 21h
write:  mov bx,1
        mov ax,4000h
        int 21h
        jc fail
        cmp ax,cx
        jne fail
        ret

verified db 'M24-NOROM-OK',13,10,'$'
hide db 27,'[>5h'
hide_end:
show db 27,'[>5l'
show_end:
setup db 27,'[>1h',27,'[2J'
setup_end:
row db 'RS',82h,0a0h,13,10
row_end:
exercise:
        db 27,'[8;1H',27,'[L','INSERT',27,'[9;1H',27,'[M'
        db 27,'[1;1H',27,'M','TOP'         ;Reverse Index moves contents down.
        db 27,'[3;10H',27,'[34;7m',82h,0a0h
        db 27,'[3;11H','X'                ;Overwrite the right half of a pair.
        db 27,'[4;14H',82h,0a0h,27,'[4;14H',27,'[1K' ;Widen prefix erase.
        db 27,'[4;10H','OK'               ;Reverse blue (VA attribute 14h).
        db 27,'[>5h',27,'[5;1H','CURSOR',27,'[0m'
exercise_end:
mode20 db 27,'[>3h',27,'[>1l',27,'[>5l',27,'[20;1H','TWENTY'
mode20_end:
