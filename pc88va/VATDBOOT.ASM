        TITLE   Native 2TD IPL for the PC-88VA
; SPDX-License-Identifier: MIT
; BD0 native FAT12: FAT at LBA 1, root at 15, data at 76.
; Both kernel files may be fragmented, with exact size/chain agreement.
; Align MSDOS.SYS to the next 512-byte boundary.
BIOSSEG EQU     1340H
FATBUF  EQU     1000H

        .186
CODE    SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:CODE,DS:CODE
IPL:    CLI
        PUSH    CS
        POP     DS
        MOV     AX,3C00H        ;Keep the IPL and DMA buffers below 256 KiB.
        MOV     ES,AX
        XOR     SI,SI
        XOR     DI,DI
        MOV     CX,256
        CLD
        REP     MOVSW
        DB      0EAH
        DW      START,3C00H
; DS is still the ROM load segment (3000h). Use the legacy stack so
; SYSINIT can relocate itself to the top of 256 KiB before changing SS.
START:  PUSH    DS
        POP     SS
        MOV     SP,1000H
        STI
RETRY:  PUSH    CS
        POP     DS
        CLD
        MOV     SP,1000H        ;Drop any abandoned loader frames.
        XOR     BX,BX
        MOV     AX,0902H
        INT     0B9H
        JC      FAIL
        PUSH    CS
        POP     DS
        PUSH    CS
        POP     ES
        MOV     BP,1000H
        MOV     AX,8107H
        MOV     DX,0200H
        XOR     BX,BX
        XOR     CX,CX
        INT     0B9H
        JC      FAIL
        PUSH    CS
        POP     DS
        CMP     WORD PTR DS:[FATBUF],0FFE9H
        JNE     FAIL
        CMP     BYTE PTR DS:[FATBUF+2],0FFH
        JNE     FAIL
        MOV     AX,BIOSSEG
        MOV     [DEST],AX
        MOV     SI,OFFSET IONAME
        CALL    FILE
        PUSH    [DEST]
        MOV     SI,OFFSET DOSNAME
        CALL    FILE
        POP     DX
        MOV     AX,5654H
        XOR     BX,BX
        DB      0EAH
        DW      0,BIOSSEG

FAIL:   MOV     SI,OFFSET NONSYS
        CALL    PRINT
        MOV     AX,0A23H
        XOR     CX,CX
        INT     80H
        JC      SASI
        MOV     AX,3000H
        MOV     ES,AX
        XOR     BP,BP
        MOV     AX,8101H
        XOR     BX,BX
        XOR     CX,CX
        MOV     DX,0103H
        INT     80H
        JC      SASI
        MOV     AX,3000H
        MOV     ES,AX
        CMP     WORD PTR ES:[510],0AA55H
        JNE     SASI
        CMP     WORD PTR ES:[1022],0AA55H
        JE      CHAIN
SASI:   MOV     AX,3000H
        MOV     ES,AX
        MOV     AX,8102H
        MOV     BX,8000H
        XOR     CX,CX
        XOR     DX,DX
        XOR     BP,BP
        INT     81H
        JC      ASK
        MOV     AX,3000H
        MOV     ES,AX
        PUSH    CS
        POP     DS
        MOV     SI,OFFSET HDSIG
        XOR     DI,DI
        MOV     CX,6
        CLD
        REPE    CMPSW
        JNE     ASK
CHAIN:  DB      0EAH
        DW      0,3000H
ASK:    MOV     SI,OFFSET INSERT
        CALL    PRINT
KEY:    MOV     AH,0AH
        INT     82H
        JC      KEY
        MOV     AH,9
        INT     82H
        JMP     RETRY
PRINT:  PUSH    CS
        POP     DS
        MOV     DX,8000H
        MOV     AH,2
        INT     83H
        RET

FILE:   PUSH    CS
        POP     ES
        MOV     BP,2000H
        MOV     AX,15
ROOT:   CALL    READ1
        MOV     DI,BP
ENTRY:  CMP     BYTE PTR [DI],0
        JE      BAD
        TEST    BYTE PTR [DI+11],18H
        JNZ     SKIP
        PUSH    SI
        PUSH    DI
        MOV     CX,11
        REPE    CMPSB
        POP     DI
        POP     SI
        JE      FOUND
SKIP:   ADD     DI,32
        CMP     DI,2200H
        JB      ENTRY
        INC     AX
        CMP     AX,76
        JB      ROOT
BAD:    JMP     FAIL
FOUND:  CMP     WORD PTR [DI+30],0
        JNE     BAD
        MOV     AX,[DI+28]
        DEC     AX
        CMP     AX,0FFEFH
        JAE     BAD
        MOV     CL,9
        SHR     AX,CL
        INC     AX
        MOV     BX,[DI+26]
        MOV     DI,AX           ;Sectors remaining (at most 128).
        XOR     BP,BP
CLUSTER:MOV     AX,BX
        SUB     AX,2
        CMP     AX,2270
        JAE     BAD
        MOV     CL,3
        SHL     AX,CL
        ADD     AX,76
        MOV     SI,8
SECTOR: MOV     ES,[DEST]
        CALL    READ1
        ADD     [DEST],32
        INC     AX
        DEC     DI
        JZ      NEXT
        DEC     SI
        JNZ     SECTOR
NEXT:   MOV     SI,BX
        SHR     SI,1
        MOV     AX,[BX+SI+1000H]
        TEST    BL,1
        JZ      EVENCL
        MOV     CL,4
        SHR     AX,CL
EVENCL: AND     AX,0FFFH
        MOV     BX,AX
        OR      DI,DI
        JNZ     CLUSTER
        CMP     AX,0FF8H
        JB      BAD
        RET

; Read one sector, AX = LBA, ES:BP = page-safe DMA address.
READ1:  PUSHA
        PUSH    DS
        PUSH    ES
        XOR     DX,DX
        MOV     CX,38
        DIV     CX
        MOV     CX,AX
        MOV     DH,DL
        INC     DH
        XOR     DL,DL
        XOR     BX,BX
        MOV     AX,8101H
        INT     0B9H
        POP     ES
        POP     DS
        POPA
        CLD
        JNC     READOK
        JMP     BAD
READOK: RET

DEST    DW      0
IONAME  DB      'IO      SYS'
DOSNAME DB      'MSDOS   SYS'
NONSYS  DB      'Non-system 2TD',13,10,0
INSERT  DB      'New disk? Press key.',13,10,0
        INCLUDE VAHDSIG.INC
        ORG     511
        DB      0
CODE    ENDS
        END     IPL
