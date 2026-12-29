; SPDX-License-Identifier: MIT
; Query C: through DOS, without writing to the volume.
cpu 8086
org 100h
    mov ax,4408h
    mov bx,3
    int 21h
    mov dx,error
    jc report
    mov dx,removable
    or ax,ax
    jz report
    mov dx,error
    cmp ax,1
    jne report
    mov dx,fixed
report:
    mov ah,9
    int 21h
    int 20h
fixed     db 'C FIXED',13,10,'$'
removable db 'C REMOVABLE',13,10,'$'
error     db 'C QUERY FAILED',13,10,'$'
