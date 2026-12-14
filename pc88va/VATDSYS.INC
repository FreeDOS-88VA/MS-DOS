; SPDX-License-Identifier: MIT
; Install on an existing native FAT12 volume, preserving unrelated files.
TDSYS:  CMP     [D5OP],0
        JNE     TDSUSAGE
        MOV     AL,[DRV]
        ADD     AL,'A'
        CMP     AL,[SOURCE]
        JNE     TDSBOOT
        MOV     DX,OFFSET S_SAME
        JMP     ERROR
TDSUSAGE:JMP    USAGE
TDSBOOT:MOV     AX,3305H
        INT     21H
        DEC     DL
        CMP     DL,[DRV]
        JNE     TDSMALLOC
        MOV     DX,OFFSET S_BOOT
        JMP     ERROR
TDSMALLOC:
        CALL    TDALLOC
        JC      TDSLOADERR
        MOV     AL,[SOURCE]
        CALL    TDLOADSYS
        JNC     TDSFLUSH
TDSLOADERR:JMP  ERROR
TDSFLUSH:MOV    AH,0DH
        INT     21H
        XOR     AL,AL
        CALL    TDCTL
        JNC     TDSREADIPL
        JMP     TDSIOERR
TDSREADIPL:MOV  AX,[TDWORK]
        MOV     [TDSEG],AX
        MOV     [TDLBA],0
        MOV     AL,1
        CALL    TDCTL
        JC      TDSIOERR
        MOV     ES,[TDWORK]
        XOR     DI,DI
        MOV     SI,OFFSET TDBOOTCODE
        MOV     CX,256
        REPE    CMPSW
        JE      TDSNATIVE
        XOR     DI,DI
        MOV     AL,ES:[DI]
        CMP     AL,0
        JE      TDSBLANK
        CMP     AL,0E5H
        JNE     TDSOLD
TDSBLANK:MOV    CX,512
        REPE    SCASB
        JE      TDSNATIVE
TDSOLD: PUSH    DS
        PUSH    ES
        POP     DS
        XOR     SI,SI
        MOV     CX,512
        CALL    CRC16
        POP     DS
        CMP     DX,7E2EH       ;Full va.4 (b208e6d) VATDBOOT sector CRC.
        JE      TDSNATIVE
TDSWARN:CALL    HCONFSTDIN
        JC      TDSABORT
        MOV     DX,OFFSET S_TDIPL
        CALL    PUTS
        CALL    HYES
        JC      TDSABORT
TDSNATIVE:
        MOV     [TDLBA],1
        MOV     AL,1
        CALL    TDCTL          ;Also rechecks the latch after confirmation.
        JC      TDSIOERR
        MOV     ES,[TDWORK]
        CMP     WORD PTR ES:[0],0FFE9H
        JNE     TDSIOERR
        CMP     BYTE PTR ES:[2],0FFH
        JNE     TDSIOERR
        PUSH    CS
        POP     ES
        CALL    TDSAVESYS
        JC      TDSABORT
        CALL    TDPUBLISH      ;Never write the new IPL before verification.
        JC      TDSIOERR
        MOV     AL,3
        CALL    TDCTL
        MOV     AH,0DH
        INT     21H
        JMP     SUCCESS
TDSIOERR:MOV    DX,OFFSET S_TDERR
TDSABORT:MOV    AL,3
        CALL    TDCTL
TDSREFUSE:JMP   ERROR
S_TDIPL DB      'Replace the existing 2TD IPL? Type Y and press Enter: $'
