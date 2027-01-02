        TITLE   CLS for the NEC PC-88VA
; SPDX-License-Identifier: MIT
CODE    SEGMENT BYTE PUBLIC 'CODE'
        ASSUME CS:CODE,DS:CODE
        ORG 100H
START:  CLD
        MOV     SI,81H
        CALL    VA_CLS_TOKEN
        CMP     AL,13
        JE      CHECKMODE
        CMP     AL,'3'
        JNE     USAGE
        CALL    VA_CLS_TOKEN
        CMP     AL,13
        JNE     USAGE
; With VRAM.COM active the graphics planes contain live DOS blocks.
CHECKMODE:
        MOV     AX,5641H
        MOV     CL,0F2H
        INT     0DCH
        CMP     AX,5643H
        JE      NATIVECLS
        MOV     SI,81H
        CALL    VA_CLS_TOKEN
        CMP     AL,13
        JE      TEXTONLY
        CALL    VA_CLEAR_GRAPH
TEXTONLY:
        MOV     SI,OFFSET SEQUENCE
        MOV     AH,2
        MOV     DX,8000H
        INT     83H
DONE:   MOV     AX,4C00H
        INT     21H
NATIVECLS:
        MOV     AX,3D01H        ;Clear CON even when stdout is redirected.
        MOV     DX,OFFSET CONNAME
        INT     21H
        JC      IOFAIL
        MOV     BX,AX
        MOV     AH,40H
        MOV     CX,SEQEND-SEQUENCE
        MOV     DX,OFFSET SEQUENCE
        INT     21H
        PUSHF
        MOV     AH,3EH
        INT     21H
        POPF
        JNC     DONE
IOFAIL: MOV     AX,4C01H
        INT     21H
USAGE:  MOV     DX,OFFSET HELPMSG
        MOV     AH,9
        INT     21H
        MOV     AX,4C01H
        INT     21H
CONNAME DB      'CON',0
SEQUENCE DB     27,'[2J',27,'[H'
SEQEND  DB      0
HELPMSG DB      'Usage: CLS.COM [3]',13,10,'$'
        INCLUDE VACLEAR.INC
CODE    ENDS
        END     START
