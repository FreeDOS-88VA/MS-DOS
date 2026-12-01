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
        MOV     AL,0F0H         ;Private read-back mismatch status.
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

; Source letter in AL. Read the full source set before any target changes.
TDLOADSYS:
        MOV     [SYSLTR],AL
        MOV     [TDPASS],0
        JMP     SHORT TDSPASS

; Reuse the raw track buffers for file I/O. Install, flush and reopen
; both files for a byte-for-byte comparison (including exact EOF).
TDSAVESYS:
        MOV     [TDPASS],1
        CALL    TDSPASS
        JC      TDSSRET
        MOV     AH,0DH
        INT     21H
        MOV     [TDPASS],2
        CALL    TDSPASS
TDSSRET:RET

TDSPASS:MOV     [SYSIDX],0
TDSFILE:CALL    TDSSTREAM
        JC      TDSERROR
        ADD     [SYSIDX],2
        CMP     [SYSIDX],2*NSYS
        JB      TDSFILE
        CLC
        RET
TDSERROR:
        MOV     DX,OFFSET S_NOSYS
        CMP     [TDPASS],0
        JE      TDSERRRET
        MOV     DX,OFFSET S_NOROOM
        CMP     [TDPASS],1
        JE      TDSERRRET
        MOV     DX,OFFSET S_TDVER
TDSERRRET:STC
        RET

TDSSTREAM:
        MOV     BX,[SYSIDX]
        MOV     SI,[SYSNAME+BX]
        MOV     AL,[SYSLTR]
        MOV     [SI],AL
        MOV     [TDOUT],0FFFFH
        MOV     [TDTOTAL],0
        MOV     DX,SI
        MOV     AX,3D00H
        INT     21H
        JC      TDSSTREAMRET
        MOV     [TDIN],AX
        CMP     [TDPASS],0
        JNE     TDSDEST
        MOV     BX,AX
        MOV     AX,5700H
        INT     21H
        JC      TDSOPENERR
        MOV     BX,[SYSIDX]
        MOV     [SYSTIME+BX],CX
        MOV     [SYSDATE+BX],DX
        JMP     SHORT TDSCHUNK
TDSDEST:MOV     AL,[DRV]
        ADD     AL,'A'
        MOV     [SI],AL
        MOV     DX,SI
        CMP     [TDPASS],1
        JNE     TDSOPENVERIFY
        MOV     AX,4301H
        XOR     CX,CX
        INT     21H
        MOV     DX,SI
        MOV     AH,41H
        INT     21H
        MOV     DX,SI
        MOV     BX,[SYSIDX]
        MOV     CX,[SYSATTR+BX]
        MOV     AH,3CH
        JMP     SHORT TDSOPEN
TDSOPENVERIFY:
        MOV     AX,3D00H
TDSOPEN:INT     21H
        JC      TDSOPENERR
        MOV     [TDOUT],AX
        JMP     SHORT TDSCHUNK
TDSOPENERR:
        JMP     TDSCLOSE
TDSSTREAMRET:
        RET

TDSCHUNK:
        MOV     BX,[TDIN]
        MOV     AX,[TDWORK]
        MOV     CX,4096
        CALL    TDSREAD
        JC      TDSBADCHUNK
        MOV     [TDRCOUNT],AX
        ADD     [TDTOTAL],AX
        JC      TDSBADCHUNK
        CMP     [TDTOTAL],0FFF0H
        JAE     TDSBADCHUNK
        CMP     [TDPASS],0
        JE      TDSMORE
        MOV     SI,[SYSIDX]
        MOV     AX,[TDTOTAL]
        CMP     AX,[SYSSIZE+SI]
        JA      TDSBADCHUNK
        MOV     BX,[TDOUT]
        CMP     [TDPASS],2
        JE      TDSCOMPARE
        MOV     CX,[TDRCOUNT]
        JCXZ    TDSMORE         ;A DOS zero-byte write would truncate.
        PUSH    DS
        MOV     DS,[TDWORK]
        XOR     DX,DX
        MOV     AH,40H
        INT     21H
        POP     DS
        JC      TDSBADCHUNK
        CMP     AX,[TDRCOUNT]
        JE      TDSMORE
TDSBADCHUNK:JMP TDSFAIL
TDSCOMPARE:
        MOV     AX,[TDVERIFY]
        MOV     CX,4096
        CALL    TDSREAD
        JC      TDSBADCHUNK
        CMP     AX,[TDRCOUNT]
        JNE     TDSBADCHUNK
        MOV     CX,AX
        JCXZ    TDSMORE
        MOV     ES,[TDVERIFY]
        XOR     SI,SI
        XOR     DI,DI
        PUSH    DS
        MOV     DS,[TDWORK]
        REPE    CMPSB
        POP     DS
        JNE     TDSBADCHUNK
TDSMORE:CMP     [TDRCOUNT],0
        JE      TDSATEND
        JMP     TDSCHUNK
TDSATEND:
        MOV     SI,[SYSIDX]
        MOV     AX,[TDTOTAL]
        OR      AX,AX
        JZ      TDSFAIL
        CMP     [TDPASS],0
        JNE     TDSCHECKSIZE
        MOV     [SYSSIZE+SI],AX
        JMP     SHORT TDSOK
TDSCHECKSIZE:
        CMP     AX,[SYSSIZE+SI]
        JNE     TDSFAIL
        CMP     [TDPASS],1
        JNE     TDSOK
        MOV     BX,[TDOUT]
        MOV     CX,[SYSTIME+SI]
        MOV     DX,[SYSDATE+SI]
        MOV     AX,5701H
        INT     21H
        JMP     SHORT TDSCLOSE
TDSFAIL:STC
        JMP     SHORT TDSCLOSE
TDSOK:  CLC
TDSCLOSE:
        PUSHF
        MOV     BX,[TDIN]
        MOV     AH,3EH
        INT     21H
        PUSHF
        MOV     BX,[TDOUT]
        CMP     BX,0FFFFH
        JE      TDSCLOSED
        MOV     AH,3EH
        INT     21H
        JC      TDSCLOSEERR
TDSCLOSED:
        POPF
        JC      TDSINCLOSEERR
        POPF
        RET
TDSCLOSEERR:
        POPF
TDSINCLOSEERR:
        POPF
        STC
        RET

TDSREAD:PUSH    DS
        MOV     DS,AX
        XOR     DX,DX
        MOV     AH,3FH
        INT     21H
        POP     DS
        RET
TDPASS  DB      0
TDIN    DW      0
TDOUT   DW      0
TDTOTAL DW      0
TDRCOUNT DW     0
        INCLUDE VATDBOOT.INC
