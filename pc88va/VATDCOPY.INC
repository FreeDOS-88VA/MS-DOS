; SPDX-License-Identifier: MIT
; Native 2TD DISKCOPY. Use IO.SYS raw sessions, never write via SOURCE.
TDTRACKS EQU    480
TDSPANS  EQU    38
TDWORDS  EQU    TDSPANS*256
TDPARAS  EQU    TDWORDS/8

TDCTYPE:PUSH    BX
        PUSH    CX
        PUSH    DX
        MOV     BL,AL
        INC     BL
        XOR     BH,BH
        MOV     [TDIDENT],0
        MOV     AX,440DH
        MOV     CX,08F3H
        MOV     DX,OFFSET TDIDENT
        INT     21H
        POP     DX
        POP     CX
        POP     BX
        JC      TDTRET
        CMP     [TDIDENT],0D6BDH
        JE      TDTRET
        STC
TDTRET: RET

TDCOPY: MOV     AX,OFFSET STACKTOP+15
        MOV     CL,4
        SHR     AX,CL
        MOV     DX,CS
        ADD     AX,DX
        CALL    TDSLOT
        MOV     [TDSCRATCH],AX   ;Scan/read-back slot.
        ADD     AX,TDPARAS
        MOV     DL,[SOURCE]
        CMP     DL,[TARGET]
        JNE     TDCBASE
        MOV     [TDONE],1
        CALL    TDSLOT
        MOV     [TDSAVED],AX     ;Original contents for last write (witness).
        ADD     AX,TDPARAS
TDCBASE:CALL    TDSLOT
        MOV     [TDBASE],AX
        MOV     [TDCUR],AX
        ADD     AX,TDPARAS
        CMP     AX,DS:[2]
        JBE     TDCMEM
        MOV     DX,OFFSET NOMEN
        JMP     FAIL
TDCMEM: MOV     [TDLIMIT],AX     ;Two drives need only one data slot.
        CMP     [TDONE],0
        JE      TDCFLUSH
        MOV     AX,DS:[2]
        MOV     [TDLIMIT],AX
TDCFLUSH:MOV    AH,0DH           ;Flush DOS before asking for removable media.
        INT     21H
        MOV     [SWAPS],-1
        CALL    TDASKSRC
        MOV     DX,OFFSET TDSCANMSG
        CALL    MESSAGE
        ; Scan every source track before any write. Keep the first batch
        ; as we scan, so the initial target insertion is not wasted.
TDSCAN: MOV     AX,[TDCUR]
        CALL    TDFITS
        JBE     TDSCANSAVE
        MOV     AX,[TDSCRATCH]
        JMP     SHORT TDSCANREAD
TDSCANSAVE:
        INC     [TDLAST]
        CALL    TDNEXTSLOT
TDSCANREAD:
        MOV     [TDBUFSEG],AX
        CALL    TDREADTRACK
        CMP     [TDONE],0
        JE      TDSCANNEXT
        CALL    TDHASH
        MOV     [TDSIGS+BX],DX
        MOV     [TDSIGS+BX+2],DI
TDSCANNEXT:
        INC     [TDTRK]
        CMP     [TDTRK],TDTRACKS
        JB      TDSCAN

        CALL    TDASKDST
        MOV     DX,OFFSET TDSCANMSG
        CALL    MESSAGE
        ; Read every target track at native density, including all IDs.
        ; On one drive find a track that distinguishes target from source.
        MOV     AX,[TDSCRATCH]
        MOV     [TDBUFSEG],AX
TDDSCAN:CALL    TDREADTRACK
        CMP     [TDONE],0
        JE      TDDSNEXT
        CMP     [TDWITNESS],-1
        JNE     TDDSNEXT
        CALL    TDHASH
        CMP     DX,[TDSIGS+BX]
        JNE     TDWFOUND
        CMP     DI,[TDSIGS+BX+2]
        JE      TDDSNEXT
TDWFOUND:MOV    AX,[TDTRK]
        MOV     [TDWITNESS],AX
        MOV     [TDDSTSIG],DX
        MOV     [TDDSTSIG+2],DI
TDDSNEXT:INC    [TDTRK]
        CMP     [TDTRK],TDTRACKS
        JB      TDDSCAN
        CMP     [TDONE],0
        JE      TDCOPYGO
        CMP     [TDWITNESS],-1
        JNE     TDCOPYGO
        MOV     DX,OFFSET TDAMBIG
        JMP     TDCFAIL

TDCOPYGO:
        MOV     DX,OFFSET TDCOPYMSG
        CALL    MESSAGE
TDWRBATCH:
        MOV     AX,[TDFIRST]
        MOV     [TDTRK],AX
        MOV     AX,[TDBASE]
        MOV     [TDCUR],AX
TDWRNEXT:MOV    AX,[TDCUR]
        CALL    TDNEXTSLOT
        MOV     [TDBUFSEG],AX
        MOV     BX,[TDTRK]
        CMP     BX,[TDWITNESS]
        JNE     TDWRTRACK
        ; Keep the target witness unchanged through every prompt and
        ; write it only after the final batch, without reopening the session.
        PUSH    DS
        MOV     DS,AX
        MOV     ES,CS:[TDSAVED]
        XOR     SI,SI
        XOR     DI,DI
        MOV     CX,TDWORDS
        REP     MOVSW
        POP     DS
        JMP     SHORT TDWRINC
TDWRTRACK:
        CALL    TDWRITEBACK
TDWRINC:INC     [TDTRK]
        MOV     AX,[TDTRK]
        CMP     AX,[TDLAST]
        JB      TDWRNEXT
        CMP     AX,TDTRACKS
        JNE     TDMORE
        JMP     TDCFINISH
TDMORE: MOV     [TDFIRST],AX
        CMP     [TDONE],0
        JE      TDRDBATCH
        CALL    TDASKSRC
        CALL    TDWREAD
        CMP     DX,[TDSIGS+BX]
        JNE     TDWRONGS
        CMP     DI,[TDSIGS+BX+2]
        JNE     TDWRONGS
TDRDBATCH:
        MOV     AL,[SOURCE]
        MOV     [DRIVE],AL
        MOV     AX,[TDFIRST]
        MOV     [TDTRK],AX
        MOV     AX,[TDBASE]
        MOV     [TDCUR],AX
TDRDNEXT:MOV    AX,[TDCUR]
        CALL    TDFITS
        JA      TDRDDONE
        CALL    TDNEXTSLOT
        MOV     [TDBUFSEG],AX
        CALL    TDREADTRACK
        CMP     [TDONE],0
        JE      TDRDINC
        CALL    TDHASH
        CMP     DX,[TDSIGS+BX]
        JNE     TDWRONGS
        CMP     DI,[TDSIGS+BX+2]
        JNE     TDWRONGS
TDRDINC:INC     [TDTRK]
        CMP     [TDTRK],TDTRACKS
        JB      TDRDNEXT
TDRDDONE:MOV    AX,[TDTRK]
        MOV     [TDLAST],AX
        MOV     AL,[TARGET]
        MOV     [DRIVE],AL
        CMP     [TDONE],0
        JE      TDGOWRITE
        CALL    TDASKDST
        CALL    TDWREAD
        CMP     DX,[TDDSTSIG]
        JNE     TDWRONGT
        CMP     DI,[TDDSTSIG+2]
        JNE     TDWRONGT
TDGOWRITE:JMP   TDWRBATCH
TDWRONGS:MOV    DX,OFFSET TDBADSRC
        JMP     SHORT TDCFAIL
TDWRONGT:MOV    DX,OFFSET TDBADDST
        JMP     SHORT TDCFAIL
TDCFINISH:
        CMP     [TDONE],0
        JE      TDCDONE
        MOV     AX,[TDWITNESS]
        MOV     [TDTRK],AX
        MOV     AX,[TDSAVED]
        MOV     [TDBUFSEG],AX
        CALL    TDWRITEBACK
TDCDONE:CALL    TDCLOSE
        MOV     DX,OFFSET TDCOMPLETED
        CALL    MESSAGE
        CMP     [TDONE],0
        JE      TDCSUCCESS
        PUSH    DS
        POP     ES
        MOV     DI,OFFSET SWAPNUM
        MOV     AL,BYTE PTR [SWAPS+1]
        CALL    HEX
        MOV     AL,BYTE PTR [SWAPS]
        CALL    HEX
        MOV     DX,OFFSET SWAPMSG
        CALL    MESSAGE
        CALL    RETURNMEDIA
TDCSUCCESS:JMP  SUCCESS
TDCFAIL:CALL    MESSAGE
        CALL    TDCLOSE
        CALL    RETURNMEDIA
        JMP     BADEND

; No BIOS operation on an unchecked drive. Same-drive Escape takes the
; native cleanup path instead of the floppy BIOS work-area restore.
TDASKSRC:MOV    AL,[SOURCE]
        MOV     DX,OFFSET SOURCEQ
        CALL    TDCPROMPT
        XOR     AL,AL
        JMP     SHORT TDCBEGIN
TDASKDST:MOV    AL,[TARGET]
        MOV     DX,OFFSET TARGETQ
        CALL    TDCPROMPT
        MOV     AL,4
TDCBEGIN:MOV    [TDTRK],0
        MOV     DX,OFFSET TDOPENERR
        CALL    TDCHECKIO
        RET
TDCPROMPT:
        MOV     [DRIVE],AL
        ADD     AL,'A'
        MOV     [LETTER],AL
        CALL    MESSAGE
        MOV     DX,OFFSET INSERTEND
        CALL    MESSAGE
TDCWAIT:MOV     AH,07H
        INT     21H
        CMP     AL,13
        JE      TDCENTER
        CMP     AL,27
        JNE     TDCWAIT
        MOV     DX,OFFSET TDCANCEL
        JMP     TDCFAIL
TDCENTER:INC    [SWAPS]
        RET

TDCLOSE:MOV     AL,[SOURCE]
        MOV     [DRIVE],AL
        MOV     AL,3
        CALL    TDCALL
        CMP     [TDONE],0
        JNE     TDCLRET
        MOV     AL,[TARGET]
        MOV     [DRIVE],AL
        MOV     AL,3
        CALL    TDCALL
TDCLRET:RET

; Slots have no inter-track padding except when stepping over a DMA page.
TDSLOT: MOV     DX,AX
        AND     DX,0FFFH
        CMP     DX,1000H-TDPARAS
        JBE     TDSLRET
        ADD     AX,0FFFH
        AND     AX,0F000H
TDSLRET:RET
TDNEXTSLOT:
        PUSH    AX
        ADD     AX,TDPARAS
        CALL    TDSLOT
        MOV     [TDCUR],AX
        POP     AX
        RET
TDFITS: MOV     DX,AX
        ADD     DX,TDPARAS
        CMP     DX,[TDLIMIT]
        RET

TDWREAD:MOV     AX,[TDWITNESS]
        MOV     [TDTRK],AX
        MOV     AX,[TDSCRATCH]
        MOV     [TDBUFSEG],AX
        CALL    TDREADTRACK
; Two 16-bit rolling sums over track words (Fletcher, end-around carry).
; A difference proves the tracks differ; equality is not a serial number.
; In particular, no collision lets the unchanged source pass as target:
; its checksum on the witness track is known to differ from the target's.
TDHASH: PUSH    DS
        MOV     DS,[TDBUFSEG]
        XOR     SI,SI
        XOR     DX,DX
        XOR     DI,DI
        MOV     CX,TDWORDS
TDHASH1:LODSW
        ADD     DX,AX
        ADC     DX,0
        ADD     DI,DX
        ADC     DI,0
        LOOP    TDHASH1
        POP     DS
        MOV     BX,[TDTRK]
        SHL     BX,1
        SHL     BX,1
        RET

TDWRITEBACK:
        MOV     DX,OFFSET TDWRITEERR
        MOV     AL,2
        CALL    TDTRACKIO
        PUSH    WORD PTR [TDBUFSEG]
        MOV     AX,[TDSCRATCH]
        MOV     [TDBUFSEG],AX
        MOV     DX,OFFSET TDVERIFYERR
        MOV     AL,1
        CALL    TDTRACKIO
        POP     AX
        PUSH    DS
        MOV     DS,AX
        MOV     ES,CS:[TDSCRATCH]
        XOR     SI,SI
        XOR     DI,DI
        MOV     CX,TDWORDS
        REPE    CMPSW
        POP     DS
        JE      TDVRET
        MOV     AL,0F0H
        JMP     SHORT TDCIOERR
TDVRET: RET
TDREADTRACK:
        MOV     DX,OFFSET TDREADERR
        MOV     AL,1
TDTRACKIO:
        PUSH    DX
        PUSH    AX
        MOV     AX,[TDTRK]
        MOV     DX,TDSPANS
        MUL     DX
        MOV     [TDBLBA],AX
        POP     AX
        POP     DX
TDCHECKIO:
        CALL    TDCALL
        OR      AL,AL
        JNZ     TDCIOERR
        RET
TDCIOERR:
        PUSH    AX
        CMP     AL,5
        JNE     TDCERRMSG
        MOV     DX,OFFSET TDWPERR
TDCERRMSG:
        CALL    MESSAGE
        PUSH    DS
        POP     ES
        MOV     DI,OFFSET TDTRKHEX
        MOV     AX,[TDTRK]
        XCHG    AL,AH
        CALL    HEX
        MOV     AL,BYTE PTR [TDTRK]
        CALL    HEX
        MOV     DI,OFFSET TDSTATHEX
        POP     AX
        CALL    HEX
        MOV     DX,OFFSET TDSTATUSMSG
        JMP     TDCFAIL

TDCALL: MOV     [TDPACKET],AL
        MOV     [TDRETSTAT],0FFH
        PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    SI
        PUSH    DI
        PUSH    BP
        PUSH    ES
        MOV     BL,[DRIVE]
        INC     BL
        XOR     BH,BH
        MOV     AX,440DH
        MOV     CX,08F4H
        MOV     DX,OFFSET TDPACKET
        INT     21H
        POP     ES
        POP     BP
        POP     DI
        POP     SI
        POP     DX
        POP     CX
        POP     BX
        MOV     AL,[TDRETSTAT]
        RET

TDIDENT DW      0
TDONE   DB      0
TDPACKET DB     0
TDRETSTAT DB    0
TDBLBA  DW      0
        DW      TDSPANS
TDBUFSEG DW     0
TDSCRATCH DW    0
TDSAVED DW      0
TDBASE  DW      0
TDLIMIT DW      0
TDCUR   DW      0
TDFIRST DW      0
TDLAST  DW      0
TDTRK   DW      0
TDWITNESS DW    -1
TDDSTSIG DW     2 DUP (?)
TDSIGS  DW      2*TDTRACKS DUP (?)
TDSCANMSG DB    'Checking all tracks before copying...',13,10,'$'
TDCOPYMSG DB    'Copying and verifying 2TD...',13,10,'$'
TDAMBIG DB      'Cannot distinguish source and target. Nothing written.',13,10,'$'
TDBADSRC DB     'Wrong or changed source disk. Copy aborted.',13,10,'$'
TDBADDST DB     'Wrong or changed target disk. Copy aborted.',13,10,'$'
TDCANCEL DB     'Copy aborted.',13,10,'$'
TDOPENERR DB    'Cannot open native 2TD. $'
TDWPERR DB      '2TD target is write protected. $'
TDREADERR DB    '2TD read error. $'
TDWRITEERR DB   '2TD write error. $'
TDVERIFYERR DB  '2TD verify error. $'
TDSTATUSMSG DB  'Track '
TDTRKHEX DB     '0000h, status '
TDSTATHEX DB    '00h. Copy aborted.',13,10,'$'
TDCOMPLETED DB  'Copy complete (read-back verified).',13,10,'$'
