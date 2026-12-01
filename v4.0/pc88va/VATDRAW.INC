; SPDX-License-Identifier: MIT
; Private 08F4h native media maintenance, ES:DI request:
; DB operation (0 begin, 1 read, 2 write, 3 end), BIOS status on return;
; DW LBA, sector count, transfer segment (offset zero, 32 KiB aligned).
; One track per operation. No DOS BPB or FAT needed for begin.
TDRAW:  MOV     AL,0FFH         ;Invalid packet, wrong density or changed disk.
        MOV     ES:[DI+1],AL
        CMP     BYTE PTR ES:[DI],0
        JNE     TDRAWCHECKEND
        JMP     TDRAWBEGIN
TDRAWCHECKEND:
        CMP     BYTE PTR ES:[DI],3
        JNE     TDRAWCHECK
        JMP     TDRAWEND
TDRAWOK:JMP     TDOK
TDRAWCHECK:
        CMP     BYTE PTR [SI+TDSESSION],1
        JNE     TDRAWOK
        CALL    TDCHANGE
        JC      TDRAWOK
        MOV     AX,ES:[DI+2]
        CMP     AX,18240
        JAE     TDRAWOK
        XOR     DX,DX
        MOV     CX,38
        DIV     CX
        SUB     CX,DX
        MOV     BP,ES:[DI+4]
        OR      BP,BP
        JZ      TDRAWOK
        CMP     BP,CX
        JA      TDRAWOK
        MOV     CX,AX
        MOV     DH,DL
        INC     DH
        XOR     DL,DL
        MOV     AX,ES:[DI+6]
        TEST    AX,07FFH
        JNZ     TDRAWOK
        MOV     AX,BP
        XOR     BP,BP
        MOV     AH,ES:[DI]
        CMP     AH,1
        JE      TDRAWREAD
        CMP     AH,2
        JNE     TDRAWOK
        ; Sample the latch again immediately before a write.
        PUSH    AX
        PUSH    DX
        MOV     DX,1ECH
        OR      BH,BH
        JZ      TDRAWLATCH
        ADD     DX,10H
TDRAWLATCH:
        IN      AL,DX
        TEST    AL,2
        POP     DX
        POP     AX
        JNZ     TDRAWOK
        MOV     WORD PTR [SI+TDPENDING],1 ;Unknown identity after any raw write.
TDRAWREAD:
        OR      AH,80H
        PUSH    ES
        MOV     ES,ES:[DI+6]
        CALL    TDROM
        POP     ES
        JC      TDRAWSTATUS
        JMP     SHORT TDRAWSUCC
TDRAWBEGIN:
        MOV     BYTE PTR [SI+TDSESSION],0
        CALL    TDCHANGE        ;Consume any change from inserting this disk.
        MOV     AX,0902H
        CALL    TDROM
        JC      TDRAWSTATUS
        MOV     AX,0700H
        CALL    TDROM
        JC      TDRAWSTATUS
        PUSH    ES
        PUSH    CS
        POP     ES
        MOV     DH,1
        CALL    TDREADID        ;Density-specific ID check before writes.
        POP     ES
        JC      TDRAWSTATUS
        CALL    TDCHANGE
        JC      TDRAWEXIT
        MOV     BYTE PTR [SI+TDSESSION],1
        JMP     SHORT TDRAWSUCC
TDRAWEND:
        MOV     BYTE PTR [SI+TDSESSION],0
TDRAWSUCC:
        XOR     AH,AH
TDRAWSTATUS:
        MOV     ES:[DI+1],AH
TDRAWEXIT:JMP   TDOK
