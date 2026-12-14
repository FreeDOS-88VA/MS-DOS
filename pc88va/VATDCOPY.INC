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
        MOV     CX,08F6H
        MOV     DX,OFFSET TDIDENT
        INT     21H
        POP     DX
        POP     CX
        POP     BX
        JC      TDTRET
        MOV     AX,[TDIDENT]
        AND     AX,0FFFEH
        CMP     AX,0D600H
        MOV     AL,BYTE PTR [TDIDENT]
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
        CMP     [TDONE],0
        JE      TDCBASE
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
TDCFLUSH:MOV    AX,2523H
        MOV     DX,OFFSET TDBREAK
        INT     21H
        MOV     AH,0DH           ;Flush DOS before asking for removable media.
        INT     21H
        CALL    TDPOLL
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
        CALL    TDHASH
        MOV     [TDSIGS+BX],DX
        MOV     [TDSIGS+BX+2],DI
        INC     [TDTRK]
        CMP     [TDTRK],TDTRACKS
        JB      TDSCAN

        CALL    TDASKDST
        MOV     DX,OFFSET TDSCANMSG
        CALL    MESSAGE
        ; Read every target track at native density, including all IDs.
        ; Require a distinguishing track even on two drives: the user
        ; may have moved the source into the target at the insert prompt.
        MOV     AX,[TDSCRATCH]
        MOV     [TDBUFSEG],AX
TDDSCAN:CALL    TDREADTRACK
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
        CMP     [TDONE],0
        JE      TDWRTRACK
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
        MOV     [TDROLE],0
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
        MOV     [TDROLE],4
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
TDCDONE:CALL    TDPOLL
        CALL    TDCLOSE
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
        CALL    TDSYSTEM
        CMP     [TDABORT],0
        JE      TDCPASS
        MOV     DX,OFFSET TDCANCEL
        CALL    MESSAGE
        JMP     BADEND
TDCSUCCESS:
        CALL    TDPOLL
TDCPASS:MOV     DX,OFFSET TDCOMPLETED
        CALL    MESSAGE
        JMP     SUCCESS
TDCFAIL:CALL    MESSAGE
        CALL    TDCLOSE
        CMP     [TDONE],0
        JE      TDCEXIT
        CALL    TDSYSTEM
TDCEXIT:JMP     BADEND

; Even an unchecked Ctrl-C at the final media prompt cancels success.
; Still wait for Enter so COMMAND.COM can reload from the DOS disk.
TDSYSTEM:MOV    DX,OFFSET SYSTEMQ
        CALL    MESSAGE
TDSYSKEY:MOV    AH,07H
        INT     21H
        CMP     AL,3
        JNE     TDSYSENTER
        MOV     [TDABORT],1
TDSYSENTER:CMP  AL,13
        JNE     TDSYSKEY
        RET

; DOS retries the interrupted call after IRET. Defer cleanup until DOS
; returns; poll with the nonblocking, Ctrl-C-aware console status call.
TDBREAK:MOV     CS:[TDABORT],1
        IRET
TDPOLL: PUSH    AX
        MOV     AH,0BH
        INT     21H
        POP     AX
        CMP     [TDABORT],0
        JE      TDPORET
TDCBREAK:MOV    DX,OFFSET TDCANCEL
        CALL    MESSAGE
        CALL    TDCLOSE
        CALL    TDSYSTEM
        JMP     BADEND
TDPORET:RET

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
TDCBEGIN:MOV    [TDROLE],AL     ;0 = source, 4 = target (even for aliases).
        MOV     [TDTRK],0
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
TDCWAIT:CALL    TDPOLL
        MOV     AH,07H
        INT     21H
        CMP     AL,3            ;Unchecked input may deliver Ctrl-C itself.
        JE      TDCBREAK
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
        CMP     DX,1000H-TDPARAS ;1000h paragraphs per DMA page.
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
        CALL    TDPOLL
        CALL    TDCALL
        OR      AL,AL
        JNZ     TDCIOERR
        RET
TDCIOERR:
        PUSH    AX
        CMP     AL,5
        JNE     TDCERRMSG
        MOV     DX,OFFSET TDSWPERR
        CMP     [TDROLE],0
        JE      TDCERRMSG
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
        MOV     CX,08F7H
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
TDSRCUNIT DB    0
TDONE   DB      0
TDABORT DB      0
TDROLE  DB      0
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
TDSWPERR DB     '2TD source is write protected. $'
TDNODIAG DB     '/T is not supported on 2TD drives.',13,10,'$'
TDREADERR DB    '2TD read error. $'
TDWRITEERR DB   '2TD write error. $'
TDVERIFYERR DB  '2TD verify error. $'
TDSTATUSMSG DB  'Track '
TDTRKHEX DB     '0000h, status '
TDSTATHEX DB    '00h. Copy aborted.',13,10,'$'
TDCOMPLETED DB  'Copy complete (read-back verified).',13,10,'$'
