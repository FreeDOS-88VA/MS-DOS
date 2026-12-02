; SPDX-License-Identifier: MIT
; Private 08F4h native media maintenance, ES:DI request:
; DB operation (0 begin, 1 read, 2 write, 3 end, 4 begin writable),
; BIOS status on return; DW LBA, sector count, transfer segment.
; Offset zero, DMA span must not cross a physical 64 KiB page.
; One track per operation. No DOS BPB or FAT needed for begin.
TDRAW:  MOV     AL,0FFH         ;Invalid packet, wrong density or changed disk.
        MOV     ES:[DI+1],AL
        CMP     BYTE PTR ES:[DI],0
        JE      TDRAWOPEN
        CMP     BYTE PTR ES:[DI],4
        JNE     TDRAWCHECKEND
TDRAWOPEN:JMP   TDRAWBEGIN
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
        ; At offset zero, enough paragraphs must remain in this DMA page.
        PUSH    CX
        MOV     AX,BP
        MOV     CL,5
        SHL     AX,CL           ;1..38 sectors -> 32..1216 paragraphs.
        NEG     AX
        AND     AX,0FFFH        ;Largest permissible page-relative segment.
        MOV     CX,ES:[DI+6]
        AND     CX,0FFFH
        CMP     CX,AX
        POP     CX
        JA      TDRAWOK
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
        CMP     BYTE PTR ES:[DI],4
        JNE     TDRAWREADY
        MOV     DX,1ECH         ;Controller status: bit 0 = write protect.
        OR      BH,BH
        JZ      TDRAWWP
        ADD     DX,10H
TDRAWWP:IN      AL,DX
        MOV     AH,5
        TEST    AL,1
        JNZ     TDRAWSTATUS
TDRAWREADY:
        MOV     BYTE PTR [SI+TDSESSION],1
        JMP     SHORT TDRAWSUCC
TDRAWEND:
        MOV     BYTE PTR [SI+TDSESSION],0
TDRAWSUCC:
        XOR     AH,AH
TDRAWSTATUS:
        MOV     ES:[DI+1],AH
TDRAWEXIT:JMP   TDOK
