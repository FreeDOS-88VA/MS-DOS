; Removable PC-88VA2/VA3 BD device, serialized by the common IO.SYS
; request entry. Only linked after the guarded boot-time discovery.
TDDEV   DW      -1,-1
        DW      2040H
        DW      STRATEGY,TDINT
TDDEVN  DB      0
        DB      7 DUP (0)
TDDEV1  DW      -1,-1
        DW      2040H,STRATEGY,TDINT1
        DB      1,7 DUP (0)
TDUNITS DB      0               ;Physical units, not this header's count.
TDBIAS  DB      0

TDINT1: MOV     CS:[TDBIAS],1
        JMP     SHORT TDENTRY
TDINT:  MOV     CS:[TDBIAS],0
TDENTRY:PUSH    SI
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
TDPENDING EQU   2               ;DOS has not accepted a media change.
TDKNOWN EQU     3               ;Both native identity sectors are known.
TDIDPTR EQU     4
TDROOT  EQU     15              ;Native first root sector (LBA).
TDSESSION EQU   6               ;Raw native write session; cleared on change.
TDBD    DW      0,1,OFFSET TDID0,0,0,1,OFFSET TDID1,0
TDBDSIZE EQU    8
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
        PUSH    BX
        XOR     BX,BX
        MOV     ES,BX
        CMP     WORD PTR ES:[0B9H*4+2],0F000H
        POP     BX
        POP     ES
        PUSH    ES
        JNE     TDROMBAD
        PUSH    [CALLFL]
        POPF
        CLC
        INT     0B9H
        JMP     SHORT TDROMFLAGS
TDROMBAD:
        MOV     AH,2
        STC
TDROMFLAGS:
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
        MOV     AL,CS:[TDDEVN]
        MOV     DX,OFFSET TDARRAY
        CMP     CS:[TDBIAS],0
        JE      TDINIT1
        MOV     AL,1
        ADD     DX,2
TDINIT1:MOV     [BX+INITUNITS],AL
        MOV     [BX+INITBPB],DX
        MOV     WORD PTR [BX+INITBPB+2],CS
TDOK:   XOR     AL,AL
        JMP     EXIT

; AL = request unit. Return BH = BIOS unit, SI = pointer to its state.
TDFIND: MOV     BH,[TDDEVN]
        CMP     [TDBIAS],0
        JE      TDCHECK
        MOV     BH,1
TDCHECK:CMP     AL,BH
        JAE     TDBADUNIT
        ADD     AL,[TDBIAS]
        JMP     SHORT TDFOUND
TDBADUNIT:
        POP     AX
        JMP     BADUNIT
TDFOUND:MOV     BH,AL
        MOV     SI,OFFSET TDBD
        OR      AL,AL
        JZ      TDFRET
        ADD     SI,TDBDSIZE
TDFRET:
        RET

; Keep the previous geometry and identity in quarantine until the
; same disk is confirmed or DOS accepts a new volume via Build BPB.
TDCHANGE:
        MOV     AX,0800H
        CALL    TDROM
        JNC     TDCHRET
        MOV     BYTE PTR [SI+TDPENDING],1
        MOV     BYTE PTR [SI+TDSESSION],0
TDCHRET:RET
TDMEDIA:CALL    TDFIND
        CALL    TDCHANGE
        CALL    TDRESEAT
        MOV     AL,1
        CMP     BYTE PTR [SI+TDPENDING],0
        JE      TDSTATUS
        MOV     AL,-1
TDSTATUS:
        LDS     BX,[PTRSAV]
        MOV     [BX+MEDSTAT],AL
        JMP     TDOK

TDBUILD:CALL    TDFIND
        CALL    TDCHANGE
        MOV     WORD PTR [SI],0
        MOV     WORD PTR [SI+TDPENDING],1
        CALL    TDPROBEVOL
        JC      TDBFAIL
        CMP     DI,OFFSET TDNATIVE
        JNE     TDBLATCH
        PUSH    CS
        POP     ES
        PUSH    DI
        MOV     DI,[SI+TDIDPTR]
        PUSH    SI
        MOV     SI,OFFSET TDBUF
        MOV     CX,256
        REP     MOVSW
        POP     SI
        MOV     DH,TDROOT+1
        CALL    TDREADID
        JC      TDBROOTERR
        PUSH    SI
        MOV     SI,OFFSET TDBUF
        MOV     CX,256
        REP     MOVSW
        POP     SI
        POP     DI
        MOV     BYTE PTR [SI+TDKNOWN],1
TDBLATCH:
        CALL    TDCHANGE
        JC      TDBSWAP
        MOV     [SI],DI
        MOV     BYTE PTR [SI+TDPENDING],0
        LDS     BX,[PTRSAV]
        MOV     AL,CS:[DI+TDMID]
        MOV     [BX.MEDIA],AL
        MOV     [BX+BPBPTR],DI
        MOV     WORD PTR [BX+BPBPTR+2],CS
        JMP     TDOK
TDBROOTERR:
        POP     DI
        CALL    TDMAP
        JMP     SHORT TDBFAIL
TDBSWAP:MOV     BYTE PTR [SI+TDKNOWN],0
        MOV     AL,2
TDBFAIL:JMP     ERR_EXIT

; Compare both native identity sectors without issuing any writes.
; Preserve the request registers for a subsequent transfer.
TDRESEAT:
        CMP     BYTE PTR [SI+TDPENDING],0
        JE      TDRESEATOK
        CMP     BYTE PTR [SI+TDKNOWN],1
        JNE     TDRESEATBAD
        PUSH    CX
        PUSH    DX
        PUSH    DI
        PUSH    ES
        PUSH    CS
        POP     ES
        MOV     AX,0902H
        CALL    TDROM
        JC      TDRESEND
        MOV     DI,[SI+TDIDPTR]
        MOV     DH,2
        CALL    TDCMPID
        JC      TDRESEND
        MOV     DH,TDROOT+1
        CALL    TDCMPID
        JC      TDRESEND
        CALL    TDCHANGE        ;Reject a second change during identification.
        JC      TDRESEND
        MOV     BYTE PTR [SI+TDPENDING],0
TDRESEND:
        POP     ES
        POP     DI
        POP     DX
        POP     CX
        RET
TDRESEATOK:
        CLC
        RET
TDRESEATBAD:
        STC
        RET
TDCMPID:CALL    TDREADID
        JC      TDCMPRET
        PUSH    SI
        MOV     SI,OFFSET TDBUF
        MOV     CX,256
        REPE    CMPSW
        POP     SI
        JE      TDCMPRET        ;Equal comparison leaves CF clear.
        STC
TDCMPRET:RET
TDREADID:
        XOR     CX,CX
        XOR     DL,DL
        MOV     BP,OFFSET TDBUF
        MOV     AX,8101H
        JMP     TDROM

; BH = unit. Return DI = candidate BPB or CF/AL error. Do not adopt it
; until Build BPB: a geometry IOCTL is not DOS accepting changed media.
TDPROBEVOL:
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
        JNE     TDUNITID
        MOV     WORD PTR ES:[DI],0D6BDH
        JMP     TDOK
TDUNITID:CMP    AH,0F6H         ;Private identity with physical BD unit.
        JNE     TDNOTID
        MOV     AL,BH
        MOV     AH,0D6H
        MOV     ES:[DI],AX
        JMP     TDOK
TDNOTID:CMP     AH,0F4H
        JE      TDRAWOP
        CMP     AH,0F7H         ;Same raw packet; ASSIGN maps DISKCOPY only.
        JNE     TDBADCMD
TDRAWOP:JMP     TDRAW
TDACCESS:JMP    GIO_GAF
TDBADCMD:
        JMP     CMDERR
TDGDP:  MOV     AX,OFFSET TDNATIVE
        TEST    BYTE PTR ES:[DI],1
        JZ      TDGDPREPLY
        CALL    TDCHANGE
        MOV     AX,[SI]
        CMP     BYTE PTR [SI+TDPENDING],0
        JE      TDGDPREPLY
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
TDCOUNT DW      0               ;Sectors in current BIOS command.
TDBOUNCE DB     0
TDSINGLE DW     0               ;Exclusive LBA limit for single-sector replay.
TDVLEFT DW      0               ;Sectors in a written batch not yet verified.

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
        MOV     BL,[SI+TDPENDING]
        CALL    TDCHANGE
        JNC     TDIOIDENT
        OR      BL,BL          ;First hit: surface the error to DOS.
        JZ      TDNOTREADY
TDIOIDENT:
        CALL    TDRESEAT
        JC      TDNOTREADY
        MOV     SI,[SI]
        OR      SI,SI
        JZ      TDNOTREADY
        CMP     [TDOP],4
        JE      TDIORANGE
        CMP     BYTE PTR [SI+TDMODE],2
        JNE     TDPROTECT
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
        MOV     AH,9            ;The BIOS mode can be reset outside DOS.
        MOV     AL,[SI+TDMODE]
        MOV     BH,[TDUNIT]
        CALL    TDROM
        JC      TDNOTREADY
        MOV     [TDSINGLE],0
        JMP     TDSECTOR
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

; Limit a direct DMA command by the track, requested length, and
; physical (not segment-relative) bytes to the next 64 KiB boundary.
TDSECTOR:
        MOV     [TDBOUNCE],0
        MOV     AX,[TDLBA]
        XOR     DX,DX
        DIV     WORD PTR [SI+TDSPT]
        MOV     BX,[SI+TDSPT]
        SUB     BX,DX
        CMP     BX,[TDLEFT]
        JBE     TDSTRIDE
        MOV     BX,[TDLEFT]
TDSTRIDE:
        MOV     AX,ES
        MOV     CL,4
        SHL     AX,CL
        ADD     AX,DI
        NEG     AX
        JZ      TDLIMIT
        XOR     DX,DX
        DIV     WORD PTR [SI+TDBYTES]
        OR      AX,AX
        JNZ     TDFIT
        INC     [TDBOUNCE]
        INC     AX
TDFIT:  CMP     BX,AX
        JBE     TDLIMIT
        MOV     BX,AX
TDLIMIT:MOV     AX,[TDLBA]
        CMP     AX,[TDSINGLE]
        JB      TDONES
        CMP     [TDOP],4
        JE      TDSIZE
        ; Isolate identity writes so an unconfirmed partial batch cannot
        ; overwrite the saved identity for another sector.
        MOV     AX,[TDLBA]
        CMP     AX,1
        JBE     TDONES
        CMP     AX,TDROOT
        JE      TDONES
        JA      TDSIZE
        NEG     AX
        ADD     AX,TDROOT
        CMP     BX,AX
        JBE     TDSIZE
        MOV     BX,AX
        JMP     SHORT TDSIZE
TDONES: MOV     BX,1
TDSIZE: MOV     [TDCOUNT],BX
        CMP     [TDOP],4
        JNE     TDWRITE
        MOV     AH,81H
        CALL    TDSECTORIO
        JNC     TDREADOK
        JMP     TDCHUNKERR
TDREADOK:
        CMP     [TDBOUNCE],0
        JNE     TDREADCOPY
        JMP     TDADVANCE
TDREADCOPY:
        PUSH    DI
        PUSH    SI
        MOV     CX,[SI+TDBYTES]
        SHR     CX,1
        MOV     SI,OFFSET TDBUF
        REP     MOVSW
        POP     SI
        POP     DI
        JMP     TDADVANCE
TDWRITE:
        CMP     [TDBOUNCE],0
        JE      TDWRDIRECT
        MOV     AX,OFFSET TDBUF
        CALL    TDSAVECOPY
TDWRDIRECT:
        MOV     AH,82H
        CALL    TDSECTORIO
        JC      TDWRITEERR
        CALL    TDIDDEST
        JC      TDVERIFY
        CALL    TDSAVECOPY
TDVERIFY:
        CMP     [TDOP],9
        JNE     TDADVANCE
        MOV     AX,[TDCOUNT]
        MOV     [TDVLEFT],AX
        MOV     [TDCOUNT],1
        MOV     [TDBOUNCE],1
TDVSECTOR:
        MOV     AH,81H
        CALL    TDSECTORIO
        JC      TDFAIL
        PUSH    SI
        PUSH    DI
        MOV     CX,256          ;Only native sectors are writable.
        MOV     SI,OFFSET TDBUF
        REPE    CMPSW
        POP     DI
        POP     SI
        JNE     TDVBAD
        DEC     [TDVLEFT]
        JZ      TDADVANCE
        CALL    TDADV1
        JMP     TDVSECTOR
TDVBAD: MOV     AL,4
        JMP     SHORT TDFAIL
TDWRITEERR:
        PUSH    AX
        CALL    TDIDDEST
        JC      TDWRERRRET
        ; If the write may have modified an identity sector, do not
        ; trust its old snapshot for any subsequent reseat.
        POP     AX
        PUSH    AX
        CMP     AL,0            ;Write protect cannot modify the sector.
        JE      TDWRERRRET
        CMP     AL,2            ;Includes software refusing before I/O.
        JE      TDWRERRRET
        MOV     BX,[TDSTATE]
        MOV     BYTE PTR [BX+TDKNOWN],0
TDWRERRRET:
        POP     AX
TDCHUNKERR:
        CMP     WORD PTR [TDCOUNT],1
        JBE     TDFAIL
        ; No public BIOS residual. Replay the same range singly; the
        ; non-consuming latch test below forbids replay after a swap.
        MOV     AX,[TDLBA]
        ADD     AX,[TDCOUNT]
        MOV     [TDSINGLE],AX
        JMP     TDSECTOR
TDADVANCE:
        MOV     AX,[TDCOUNT]
        CMP     [TDLEFT],AX
        JNE     TDNEXTCHUNK
        JMP     TDZERO
TDNEXTCHUNK:
        CALL    TDADV1
        JMP     TDSECTOR
TDADV1: MOV     AX,[TDCOUNT]
        ADD     [TDDONECNT],AX
        SUB     [TDLEFT],AX
        ADD     [TDLBA],AX
        MUL     WORD PTR [SI+TDBYTES]
        MOV     CL,4
        SHR     AX,CL
        MOV     BX,ES
        ADD     AX,BX
        MOV     ES,AX
        RET
TDFAIL: LDS     BX,[PTRSAV]
        MOV     CX,CS:[TDDONECNT]
        MOV     [BX.COUNT],CX
        JMP     ERR_EXIT

; Return the relevant native identity destination in AX, or CF set.
TDIDDEST:
        MOV     BX,[TDSTATE]
        MOV     AX,[BX+TDIDPTR]
        CMP     [TDLBA],1
        JE      TDIDYES
        CMP     [TDLBA],TDROOT
        JNE     TDIDNO
        ADD     AX,512
TDIDYES:CLC
        RET
TDIDNO: STC
        RET

; Copy the native write sector ES:DI to CS:AX (bounce or identity).
TDSAVECOPY:
        PUSH    DS
        PUSH    ES
        PUSH    DI
        PUSH    SI
        PUSH    ES
        POP     DS
        PUSH    CS
        POP     ES
        MOV     SI,DI
        MOV     DI,AX
        MOV     CX,256
        REP     MOVSW
        POP     SI
        POP     DI
        POP     ES
        POP     DS
        RET

; AH = single-attempt BIOS command, TDCOUNT = count. The ROM's AH=08h
; latch consume/recalibrate runs once at request entry. Sample the
; controller's status bit without clearing it before each DMA command
; so a swap between chunks (or before replay) cannot start a write.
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
        MOV     BP,DI
        CMP     [TDBOUNCE],0
        JE      TDDMA
        PUSH    CS
        POP     ES
        MOV     BP,OFFSET TDBUF
TDDMA:  POP     AX
        MOV     AL,BYTE PTR [TDCOUNT]
        MOV     BL,3
TDATTEMPT:
        PUSH    AX
        PUSH    DX
        MOV     DX,1ECH         ;BD0/BD1 are separate controllers here.
        OR      BH,BH
        JZ      TDLATCH
        ADD     DX,10H
TDLATCH:IN      AL,DX
        TEST    AL,2
        POP     DX
        POP     AX
        JNZ     TDIOCHANGE
        PUSH    AX
        CALL    TDROM
        JNC     TDIOOK
        CALL    TDMAP
        CMP     WORD PTR [TDCOUNT],1
        JA      TDIOBAD        ;Replay failed batches without a batch retry.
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
        MOV     BX,[TDSTATE]
        MOV     BYTE PTR [BX+TDPENDING],1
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

        INCLUDE VATDRAW.INC

; BIOSSEG:0 is 1 KiB aligned. Align offsets for 1024-byte sectors too.
        DB      ((-($-INIT)) AND 1023) DUP (0)
TDBUF   DB      1024 DUP (0)
TDID0   DB      1024 DUP (0)
TDID1   DB      1024 DUP (0)
TDEND   LABEL   BYTE
