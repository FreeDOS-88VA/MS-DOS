; SPDX-License-Identifier: MIT
; Shared native FORMAT/SYS installation and file verification.
TDREQ   DB      0,0
TDLBA   DW      0
TDNUM   DW      1
TDSEG   DW      0
TDWORK  DW      0
TDVERIFY DW     0
S_TDMEM DB      'Not enough memory for the 2TD buffers.',13,10,'$'
S_TDERR DB      '2TD operation failed (requires native media with sector IDs).',13,10,'$'
S_TDVER DB      'Cannot verify the installed system files.',13,10,'$'

TDALLOC:MOV     AX,[WORKSEG]
        ADD     AX,07FFH
        AND     AX,0F800H
        MOV     [TDWORK],AX
        ADD     AX,0800H
        MOV     [TDVERIFY],AX
        ADD     AX,04C0H        ;38 sectors (19 KiB) in the second slot.
        CMP     AX,DS:[2]
        JA      TDAMEM
        MOV     [NEXTSEG],AX
        CLC
        RET
TDAMEM: MOV     DX,OFFSET S_TDMEM
        STC
        RET

; AL = maintenance operation. Return AL = status, CF set on failure.
TDCTL:  MOV     [TDREQ],AL
        MOV     BYTE PTR [TDREQ+1],0FFH
        PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    SI
        PUSH    DI
        PUSH    BP
        PUSH    ES
        MOV     BL,[DRV]
        INC     BL
        XOR     BH,BH
        MOV     DX,OFFSET TDREQ
        MOV     CX,08F4H
        MOV     AX,440DH
        INT     21H
        POP     ES
        POP     BP
        POP     DI
        POP     SI
        POP     DX
        POP     CX
        POP     BX
        MOV     AL,[TDREQ+1]
        OR      AL,AL
        JZ      TDCTLEND
        STC
TDCTLEND:RET

; Write from TDWORK, then read back TDNUM sectors and compare the bytes.
TDWRITE:MOV     AX,[TDWORK]
        MOV     [TDSEG],AX
        MOV     AL,2
        CALL    TDCTL
        JC      TDWEND
        MOV     AX,[TDVERIFY]
        MOV     [TDSEG],AX
        MOV     AL,1
        CALL    TDCTL
        JC      TDWEND
        PUSH    SI
        PUSH    DI
        PUSH    CX
        PUSH    DS
        PUSH    ES
        MOV     CX,[TDNUM]
        MOV     AX,[TDWORK]
        MOV     ES,[TDVERIFY]
        MOV     DS,AX
        XOR     SI,SI
        XOR     DI,DI
        XCHG    CH,CL
        REPE    CMPSW
        POP     ES
        POP     DS
        POP     CX
        POP     DI
        POP     SI
        JE      TDWEND          ;Equal leaves CF clear.
        MOV     AL,9            ;Treat a read-back mismatch as a data error.
        STC
TDWEND: RET

TDPUBLISH:
        MOV     ES,[TDWORK]
        XOR     DI,DI
        MOV     SI,OFFSET TDBOOTCODE
        MOV     CX,256
        REP     MOVSW
        MOV     [TDLBA],0
        MOV     [TDNUM],1
        JMP     TDWRITE

; Save a staged set through DOS. Flush/invalidate, reopen and byte-compare.
TDSAVESYS:
        MOV     AL,[DRV]
        ADD     AL,'A'
        MOV     CX,NSYS
        CALL    SAVESYS
        JNC     TDSVERIFY
        RET
TDSVERIFY:MOV   AH,0DH
        INT     21H
        MOV     [SYSIDX],0
TDSNEXT:MOV     BX,[SYSIDX]
        MOV     DX,[SYSNAME+BX]
        MOV     AX,3D00H
        INT     21H
        JNC     TDSOPEN
        JMP     TDSFAIL
TDSOPEN:MOV     [HANDLE],AX
        MOV     BX,AX
        MOV     AX,4202H
        XOR     CX,CX
        XOR     DX,DX
        INT     21H
        JC      TDSINVALID
        MOV     SI,[SYSIDX]
        OR      DX,DX
        JNZ     TDSINVALID
        CMP     AX,[SYSSIZE+SI]
        JE      TDSREWIND
TDSINVALID:JMP  TDSCLOSE
TDSREWIND:XOR   CX,CX
        XOR     DX,DX
        MOV     AX,4200H
        INT     21H
        JC      TDSCLOSE
        MOV     SI,[SYSIDX]
        MOV     CX,[SYSSIZE+SI]
        ; A staged system file can exceed a track buffer. Compare chunks.
        MOV     [TDLEFTF],CX
        MOV     [TDOFF],0
TDSCHUNK:
        MOV     CX,[TDLEFTF]
        CMP     CX,512
        JBE     TDSREAD
        MOV     CX,512
TDSREAD:MOV     [TDRCOUNT],CX
        PUSH    DS
        MOV     DS,[TDVERIFY]
        MOV     BX,CS:[HANDLE]
        XOR     DX,DX
        MOV     AH,3FH
        INT     21H
        POP     DS
        JC      TDSCLOSE
        CMP     AX,[TDRCOUNT]
        JNE     TDSCLOSE
        MOV     CX,AX
        MOV     BX,[SYSIDX]
        MOV     SI,[TDOFF]
        MOV     ES,[TDVERIFY]
        XOR     DI,DI
        PUSH    DS
        MOV     DS,[SYSSEG+BX]
        REPE    CMPSB
        POP     DS
        JNE     TDSCLOSE
        ADD     [TDOFF],AX
        SUB     [TDLEFTF],AX
        JNZ     TDSCHUNK
        MOV     BX,[HANDLE]
        MOV     AH,3EH
        INT     21H
        JC      TDSFAIL
        ADD     [SYSIDX],2
        CMP     [SYSIDX],2*NSYS
        JAE     TDSDONE
        JMP     TDSNEXT
TDSDONE:CLC
        RET
TDSCLOSE:MOV    BX,[HANDLE]
        MOV     AH,3EH
        INT     21H
TDSFAIL:MOV     DX,OFFSET S_TDVER
        STC
        RET
TDLEFTF DW      0
TDOFF   DW      0
TDRCOUNT DW     0
        INCLUDE VATDBOOT.INC
