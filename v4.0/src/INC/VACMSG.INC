; Small-model C interface to DOS messages for the VA utilities.
; Based on CMD/JOIN/_MSGRET.ASM and tsupplis/msdos40-kernel 1b6a21e.
; The caller selects MSG_UTILNAME first, then supplies its message
; classes and MSGDCL.INC in the open _TEXT segment.

_TEXT   SEGMENT BYTE PUBLIC 'CODE'
_TEXT   ENDS
_DATA   SEGMENT WORD PUBLIC 'DATA'
_DATA   ENDS
CONST   SEGMENT WORD PUBLIC 'CONST'
CONST   ENDS
_BSS    SEGMENT WORD PUBLIC 'BSS'
_BSS    ENDS
DGROUP  GROUP CONST, _BSS, _DATA
        ASSUME CS:_TEXT, DS:_TEXT, SS:DGROUP, ES:DGROUP

_DATA   SEGMENT
        MSG_SERVICES <MSGDATA>
_DATA   ENDS

_TEXT   SEGMENT
        MSG_SERVICES <LOADmsg,GETmsg,DISPLAYmsg,CHARmsg,NUMmsg,FARmsg>

; void service(union REGS *in, union REGS *out)
; The input and output pointer may be the same.
CService MACRO cproc,service
        PUBLIC cproc
cproc   PROC NEAR
        PUSH    BP
        MOV     BP,SP
        PUSH    DI
        PUSH    SI
        MOV     DI,[BP+4]
        MOV     AX,[DI]
        MOV     BX,[DI+2]
        MOV     CX,[DI+4]
        MOV     DX,[DI+6]
        MOV     SI,[DI+8]
        MOV     DI,[DI+10]
        PUSH    BP
        CALL    service
        POP     BP
        PUSH    DI
        MOV     DI,[BP+6]
        MOV     [DI],AX
        MOV     [DI+2],BX
        MOV     [DI+4],CX
        MOV     [DI+6],DX
        MOV     [DI+8],SI
        SBB     AX,AX
        NEG     AX
        MOV     [DI+12],AX
        POP     WORD PTR [DI+10]
        POP     SI
        POP     DI
        POP     BP
        RET
cproc   ENDP
        ENDM

        CService _sysloadmsg,sysloadmsg
        CService _sysdispmsg,sysdispmsg
