; Removable PC-88VA2/VA3 BD device, serialized by the common IO.SYS
; request entry. Only linked after the guarded boot-time discovery.
TDDEV   DW      -1,-1
        DW      2040H
        DW      STRATEGY,TDINT
TDUNITS DB      0
        DB      7 DUP (0)

TDINT:  PUSH    SI
        MOV     SI,OFFSET TDTABLE
        JMP     ENTRY
TDTABLE DW      TDINIT,TDMEDIA,TDBUILD,CMDERR,TDIO,CMDERR,TDOK,TDOK
        DW      TDIO,TDIO,TDOK,TDOK,CMDERR

; BPBs are immutable; each unit keeps its independently validated BPB.
TDBYTES EQU     0
TDTOTAL EQU     8
TDMID   EQU     10
TDSPT   EQU     13
TDN     EQU     25              ;BIOS sector length code (0 for native).
TDMODE  EQU     26
TDPENDING EQU   2               ;DOS has not rebuilt its DPB for this disk.
TDBD    DW      0,1,0,1         ;Active BPB pointer and pending-change flag.
TDARRAY DW      TDNATIVE,TDNATIVE
TDNATIVE DW     512
        DB      8
        DW      1
        DB      2
        DW      976,18240
        DB      0E9H
        DW      7,38,2
        DD      0,0
        DB      0,2
TDHD    DW      1024
        DB      1
        DW      1
        DB      2
        DW      192,1232
        DB      0FEH
        DW      2,8,2
        DD      0,0
        DB      3,1
TDDD    DW      512
        DB      2
        DW      1
        DB      2
        DW      112,1280
        DB      0FBH
        DW      2,8,2
        DD      0,0
        DB      2,0
TD720   DW      512
        DB      2
        DW      1
        DB      2
        DW      112,1440
        DB      0F9H
        DW      3,9,2
        DD      0,0
        DB      2,0

; Preserve caller state except AX and CF, with DF cleared. Enable IRQs
; in the ROM even if DOS entered with IF clear.
TDROM:  PUSHF
        PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    SI
        PUSH    DI
        PUSH    BP
        PUSH    DS
        PUSH    ES
        PUSH    [CALLFL]
        POPF
        CLC
        INT     0B9H
        PUSHF
        POP     BX
        MOV     BP,SP
        AND     BX,1
        AND     WORD PTR [BP+16],0FBFEH ;Saved flags: clear DF and old CF.
        OR      [BP+16],BX
        POP     ES
        POP     DS
        POP     BP
        POP     DI
        POP     SI
        POP     DX
        POP     CX
        POP     BX
        POPF
        RET

TDINIT: LDS     BX,[PTRSAV]
        MOV     AL,CS:[TDUNITS]
        MOV     [BX+INITUNITS],AL
        MOV     WORD PTR [BX+INITBPB],OFFSET TDARRAY
        MOV     WORD PTR [BX+INITBPB+2],CS
TDOK:   XOR     AL,AL
        JMP     EXIT

; AL = request unit. Return BH = BIOS unit, SI = pointer to its state.
TDFIND: CMP     AL,[TDUNITS]
        JB      TDFOUND
        POP     AX
        JMP     BADUNIT
TDFOUND:MOV     BH,AL
        XOR     AH,AH
        SHL     AX,1
        SHL     AX,1
        MOV     SI,AX
        ADD     SI,OFFSET TDBD
        RET

; A swap invalidates even a same-density BPB. Keep reporting changed
; until DOS rebuilds it. A write with stale geometry must not proceed.
TDCHANGE:
        MOV     AX,0800H
        CALL    TDROM
        JNC     TDCHRET
        MOV     WORD PTR [SI],0
        MOV     BYTE PTR [SI+TDPENDING],1
TDCHRET:RET
TDMEDIA:CALL    TDFIND
        CALL    TDCHANGE
        MOV     AL,1
        CMP     BYTE PTR [SI+TDPENDING],0
        JE      TDSTATUS
        MOV     AL,-1
TDSTATUS:
        LDS     BX,[PTRSAV]
        MOV     [BX+MEDSTAT],AL
        JMP     TDOK

TDBUILD:CALL    TDFIND
        CALL    TDPROBEVOL
        JNC     TDBREPLY
        JMP     ERR_EXIT
TDBREPLY:
        MOV     BYTE PTR [SI+TDPENDING],0
        LDS     BX,[PTRSAV]
        MOV     AL,CS:[DI+TDMID]
        MOV     [BX.MEDIA],AL
        MOV     [BX+BPBPTR],DI
        MOV     WORD PTR [BX+BPBPTR+2],CS
        JMP     TDOK

; BH = unit, SI = unit state. Return DI = validated BPB or CF/AL error.
; A probe alone never clears the pending DOS media-change notification.
TDPROBEVOL:
        CALL    TDCHANGE
        MOV     WORD PTR [SI],0
        MOV     BYTE PTR [SI+TDPENDING],1
        MOV     DI,OFFSET TDNATIVE
TDDENS: MOV     AL,[DI+TDMODE]
        MOV     AH,9
        CALL    TDROM
        JC      TDBERROR
        MOV     AX,0700H
        CALL    TDROM
        JC      TDBERROR
        PUSH    CS
        POP     ES
        MOV     BP,OFFSET TDBUF
        XOR     CX,CX
        MOV     DH,2            ;LBA 1: first FAT in all supported formats.
        MOV     DL,[DI+TDN]
        MOV     AX,8101H
        CALL    TDROM
        JNC     TDBFAT
        CMP     AH,4
        JE      TDBNOTREADY
        JMP     SHORT TDNEXT
TDBFAT: CMP     WORD PTR [TDBUF+1],0FFFFH
        JNE     TDNEXT
        MOV     AL,[TDBUF]
        CMP     AL,[DI+TDMID]
        JE      TDBVALID
        CMP     DI,OFFSET TDDD
        JNE     TDNEXT
        CMP     AL,0F9H
        JNE     TDNEXT
        MOV     DI,OFFSET TD720
TDBVALID:
        ; Do not commit a BPB if the disk changed during the probe.
        CALL    TDCHANGE
        JC      TDBNOTREADY
        MOV     [SI],DI
        CLC
        RET
TDNEXT: CMP     DI,OFFSET TDDD
        JE      TDBUNKNOWN
        MOV     DI,OFFSET TDDD
        CMP     DL,0
        JNE     TDDENS
        MOV     DI,OFFSET TDHD
        JMP     TDDENS
TDBUNKNOWN:
        MOV     AL,7
        JMP     SHORT TDBERRRET
TDBNOTREADY:
        MOV     AL,2
        JMP     SHORT TDBERRRET
TDBERROR:
        CALL    TDMAP
TDBERRRET:
        STC
        RET

TDHIGH: CMP     DI,19
        JE      TDIDENT
        CMP     DI,23
        JB      TDBADCMD
        CMP     DI,24
        JA      TDBADCMD
        JMP     DSK_OWN
TDIDENT:CALL    TDFIND
        PUSH    BX
        LDS     BX,[PTRSAV]
        MOV     AX,[BX+13]
        LES     DI,[BX+19]
        PUSH    CS
        POP     DS
        POP     BX
        CMP     AL,8
        JNE     TDBADCMD
        CMP     AH,60H
        JE      TDGDP
        CMP     AH,67H
        JE      TDACCESS
        CMP     AH,0F3H         ;Private identity, no media needed.
        JNE     TDBADCMD
        MOV     WORD PTR ES:[DI],0D6BDH
        JMP     TDOK
TDACCESS:JMP    GIO_GAF
TDBADCMD:
        JMP     CMDERR
TDGDP:  MOV     AX,OFFSET TDNATIVE
        TEST    BYTE PTR ES:[DI],1
        JZ      TDGDPREPLY
        CALL    TDCHANGE
        MOV     AX,[SI]
        OR      AX,AX
        JNZ     TDGDPREPLY
        PUSH    ES
        PUSH    DI
        CALL    TDPROBEVOL
        MOV     DX,DI
        POP     DI
        POP     ES
        JC      TDGDPFAIL
        MOV     AX,DX
TDGDPREPLY:
        MOV     SI,AX
        MOV     BYTE PTR ES:[DI+1],7 ;Other removable device.
        MOV     WORD PTR ES:[DI+2],0
        MOV     AX,[SI+TDTOTAL]
        XOR     DX,DX
        DIV     WORD PTR [SI+TDSPT]
        SHR     AX,1           ;Two heads for every supported BPB.
        MOV     ES:[DI+4],AX
        MOV     BYTE PTR ES:[DI+6],0
        ADD     DI,7
        MOV     CX,25
        REP     MOVSB
        XOR     AL,AL
        MOV     CX,6
        REP     STOSB
        JMP     TDOK
TDGDPFAIL:
        JMP     ERR_EXIT

TDOP    DB      0
TDDONECNT DW    0
TDLBA   DW      0
TDLEFT  DW      0
TDUNIT  DB      0
TDSTATE DW      0

TDIO:   CALL    TDFIND
        MOV     [TDUNIT],BH
        MOV     [TDSTATE],SI
        MOV     [TDDONECNT],0
        MOV     [TDLEFT],CX
        MOV     [TDLBA],DX
        PUSH    BX
        PUSH    DS
        LDS     BX,[PTRSAV]
        MOV     AL,[BX.CMD]
        POP     DS
        POP     BX
        MOV     [TDOP],AL
        JCXZ    TDZERO
        CALL    TDCHANGE
        MOV     BX,SI
        MOV     SI,[SI]
        OR      SI,SI
        JZ      TDNOTREADY
        CMP     [TDOP],4
        JE      TDIORANGE
        CMP     BYTE PTR [SI+TDMODE],2
        JNE     TDPROTECT
        CMP     BYTE PTR [BX+TDPENDING],0
        JNE     TDNOTREADY
TDIORANGE:
        MOV     AX,DX
        ADD     AX,CX
        JC      TDBOUNDS
        CMP     AX,[SI+TDTOTAL]
        JA      TDBOUNDS
        ; Normalize caller pointer once so REP never wraps its offset.
        MOV     AX,DI
        MOV     CL,4
        SHR     AX,CL
        MOV     BX,ES
        ADD     AX,BX
        JC      TDBOUNDS
        MOV     ES,AX
        AND     DI,15
        ; Reject a transfer whose final byte would wrap the far pointer.
        MOV     AX,[SI+TDBYTES]
        SHR     AX,CL
        MUL     WORD PTR [TDLEFT]
        OR      DX,DX
        JNZ     TDBOUNDS
        OR      DI,DI
        JNZ     TDBUFEND
        DEC     AX
TDBUFEND:
        MOV     BX,ES
        ADD     AX,BX
        JC      TDBOUNDS
        JMP     SHORT TDSECTOR
TDZERO: JMP     TDOK
TDNOTREADY:
        MOV     AL,2
        JMP     TDFAIL
TDPROTECT:
        XOR     AL,AL
        JMP     TDFAIL
TDBOUNDS:
        MOV     AL,8
        JMP     TDFAIL

; Always bounce one sector, so every BIOS request is track- and page-safe
; and partial completion is exact. The same buffer handles readback verify.
TDSECTOR:
        CMP     [TDOP],4
        JE      TDREADSEC
        PUSH    DS
        PUSH    ES
        PUSH    DI
        MOV     CX,[SI+TDBYTES]
        SHR     CX,1
        PUSH    SI
        PUSH    ES
        POP     DS
        PUSH    CS
        POP     ES
        MOV     SI,DI
        MOV     DI,OFFSET TDBUF
        REP     MOVSW
        POP     SI
        POP     DI
        POP     ES
        POP     DS
        MOV     AH,82H
        CALL    TDSECTORIO
        JC      TDFAIL
        CMP     [TDOP],9
        JNE     TDADVANCE
        MOV     AH,81H
        CALL    TDSECTORIO
        JC      TDFAIL
        PUSH    SI
        PUSH    DI
        MOV     CX,[SI+TDBYTES]
        SHR     CX,1
        MOV     SI,OFFSET TDBUF
        REPE    CMPSW
        POP     DI
        POP     SI
        JE      TDADVANCE
        MOV     AL,4
        JMP     SHORT TDFAIL
TDREADSEC:
        MOV     AH,81H
        CALL    TDSECTORIO
        JC      TDFAIL
        PUSH    DI
        PUSH    SI
        MOV     CX,[SI+TDBYTES]
        SHR     CX,1
        MOV     SI,OFFSET TDBUF
        REP     MOVSW
        POP     SI
        POP     DI
TDADVANCE:
        INC     [TDDONECNT]
        DEC     [TDLEFT]
        JZ      TDZERO
        INC     [TDLBA]
        MOV     AX,[SI+TDBYTES]
        MOV     CL,4
        SHR     AX,CL
        MOV     BX,ES
        ADD     AX,BX
        MOV     ES,AX
        JMP     TDSECTOR
TDFAIL: LDS     BX,[PTRSAV]
        MOV     CX,CS:[TDDONECNT]
        MOV     [BX.COUNT],CX
        JMP     ERR_EXIT

; AH = single-attempt command; return CF plus mapped DOS error in AL.
TDSECTORIO:
        PUSH    ES
        PUSH    AX
        MOV     AX,[TDLBA]
        XOR     DX,DX
        DIV     WORD PTR [SI+TDSPT]
        MOV     CX,AX
        MOV     DH,DL
        INC     DH
        MOV     DL,[SI+TDN]
        MOV     BH,[TDUNIT]
        PUSH    CS
        POP     ES
        MOV     BP,OFFSET TDBUF
        POP     AX
        MOV     AL,1
        MOV     BL,3
TDATTEMPT:
        PUSH    AX
        PUSH    SI
        MOV     SI,[TDSTATE]
        CALL    TDCHANGE
        POP     SI
        POP     AX
        JC      TDIOCHANGE
        PUSH    AX
        CALL    TDROM
        JNC     TDIOOK
        CALL    TDMAP
        CMP     AL,4
        JE      TDRETRY
        CMP     AL,6
        JE      TDRETRY
        CMP     AH,0EH
        JE      TDRETRY
        CMP     AH,0FH
        JNE     TDIOBAD
TDRETRY:DEC     BL
        JZ      TDIOBAD
        CMP     BL,2
        JNE     TDTRYAGAIN
        MOV     AX,8500H
        CALL    TDROM
TDTRYAGAIN:
        POP     AX
        JMP     SHORT TDATTEMPT
TDIOOK: POP     AX
        POP     ES
        RET
TDIOBAD:POP     CX
        POP     ES
        STC
        RET
TDIOCHANGE:
        POP     ES
        MOV     AL,2
        STC
        RET

TDMAP:  MOV     AL,12
        CMP     AH,15
        JA      TDMAPRET
        PUSH    BX
        MOV     BL,AH
        XOR     BH,BH
        MOV     AL,[BX+TDERRORS]
        POP     BX
TDMAPRET:RET
TDERRORS DB     12,12,12,2,2,0,4,4,8,6,6,7,8,12,12,12

; IO.SYS loads at 1000:0. Align for a 1024-byte 2HD sector as well.
        DB      ((-($-INIT)) AND 1023) DUP (0)
TDBUF   DB      1024 DUP (0)
TDEND   LABEL   BYTE
