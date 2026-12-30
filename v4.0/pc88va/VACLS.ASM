        TITLE   CLS for the NEC PC-88VA
; SPDX-License-Identifier: MIT
CODE    SEGMENT BYTE PUBLIC 'CODE'
        ASSUME CS:CODE,DS:CODE
        ORG 100H
START:  CLD
        MOV     SI,81H
        CALL    VA_CLS_TOKEN
        CMP     AL,13
        JE      TEXTONLY
        CMP     AL,'3'
        JNE     USAGE
        CALL    VA_CLS_TOKEN
        CMP     AL,13
        JNE     USAGE
; With VRAM.COM active the graphics planes contain live DOS blocks.
        MOV     AX,5641H
        MOV     CL,0F2H
        INT     0DCH
        CMP     AX,5643H
        JE      TEXTONLY
        CALL    VA_CLEAR_GRAPH
TEXTONLY:
        MOV     SI,OFFSET SEQUENCE
        MOV     AH,2
        MOV     DX,8000H
        INT     83H
        MOV     AX,4C00H
        INT     21H
USAGE:  MOV     DX,OFFSET HELPMSG
        MOV     AH,9
        INT     21H
        MOV     AX,4C01H
        INT     21H
SEQUENCE DB     27,'[2J',27,'[H',0
HELPMSG DB      'Usage: CLS.COM [3]',13,10,'$'
        INCLUDE VACLEAR.INC
CODE    ENDS
        END     START
