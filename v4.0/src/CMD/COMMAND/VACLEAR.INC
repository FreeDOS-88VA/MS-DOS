; SPDX-License-Identifier: MIT
; Clear all four VA graphics planes without touching text or changing the
; displayed mode. DOS and the ROM expect the original window on return.
; Interrupt handlers must see the original map, so work in 1 KiB chunks.
VA_CLEAR_GRAPH PROC NEAR
        PUSHF
        PUSH    AX
        PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    DI
        PUSH    ES
        CLD
        MOV     BX,0A000H
        MOV     DX,153H
VA_CLEAR_CHUNK:
        MOV     ES,BX
        XOR     DI,DI
        MOV     CX,512
        PUSHF
        CLI
        IN      AL,DX
        PUSH    AX
        AND     AL,0E0H
        OR      AL,4
        OUT     DX,AL
        XOR     AX,AX
        REP     STOSW
        POP     AX
        OUT     DX,AL
        POPF
        ADD     BX,40H
        CMP     BX,0E000H
        JB      VA_CLEAR_CHUNK
        POP     ES
        POP     DI
        POP     DX
        POP     CX
        POP     BX
        POP     AX
        POPF
        RET
VA_CLEAR_GRAPH ENDP

VA_CLS_TOKEN:  LODSB
        CMP     AL,' '
        JE      VA_CLS_TOKEN
        CMP     AL,9
        JE      VA_CLS_TOKEN
        RET
