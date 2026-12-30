        TITLE   VA98 for the NEC PC-88VA
; SPDX-License-Identifier: MIT
; PC-98 compatibility hooks and memory switch for one DOS EXEC.

CODE    SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:CODE,DS:CODE
        ORG     100H
START:  JMP     MAIN

; Only this prefix and the PSP survive DOS function 31h. All
; entry points have a short jump over the same identification string.
VEC18   DW      OFFSET BIOS18
SEG18   DW      0
VEC7C   DW      OFFSET TRAP7C
SEG7C   DW      0
VEC7D   DW      OFFSET TRAP7D
SEG7D   DW      0
OWNER   DW      0
MODE    DB      0

; QuickC uses only a subset of PC-98 INT 18h. Unsupported calls
; return unchanged. DX is a byte offset, GDC returns a word offset.
BIOS18: JMP     SHORT GOT18
        DB      'VA98QC'
GOT18:  CMP     AH,2
        JBE     KEYBOARD
        CMP     AH,5
        JE      KEYBOARD
        CMP     AH,13H
        JNE     OTHER18
        MOV     CS:[CURSOR],DX
        SHR     CS:[CURSOR],1
IGNORE: IRET
OTHER18:CMP     CS:[MODE],'r'   ;No transient code or data survives /R.
        JE      IGNORE
        JMP     DISPLAY18

KEYBOARD:
        PUSH    BX
        PUSH    BP
        MOV     BP,SP
        PUSH    CX
        PUSH    DX
        PUSH    SI
        PUSH    DI
        PUSH    DS
        PUSH    ES
        STI
        CLD
        CALL    SYNCTXT
        CMP     AH,2
        JE      MODS
        OR      AH,AH
        JZ      WAITKEY
        PUSH    AX
        PUSH    BP
        MOV     AH,0AH
        INT     82H
        POP     BP
        POP     DX
        MOV     BYTE PTR [BP+3],0      ;BH reports availability.
        JC      NOKEY
        MOV     BYTE PTR [BP+3],1
        CMP     DH,5                    ;AH=01 peeks, 05 consumes.
        JNE     KEYDONE
READKEY:MOV     AH,9
        INT     82H
        JMP     SHORT KEYDONE
WAITKEY:MOV     AH,0AH
        INT     82H
        JNC     READKEY
        STI
        HLT
        JMP     SHORT WAITKEY
NOKEY:  XOR     AX,AX
        JMP     SHORT KEYDONE
MODS:   MOV     AH,0BH
        INT     82H
        AND     AL,3
        JZ      NOSHIFT
        MOV     AL,1
NOSHIFT:MOV     AH,2
KEYDONE:CLI
        POP     ES
        POP     DS
        POP     DI
        POP     SI
        POP     DX
        POP     CX
        POP     BP
        POP     BX
        IRET

CURSOR  DW      0
REPLY   DW      0
        DB      0,0,0
NEXTBYTE DB     5

TRAP7C: JMP     SHORT GOT7C
MARKER  DB      'VA98QC'
GOT7C:  CALL    DECODE
        JC      OTHER7C
        IRET
OTHER7C:JMP     DWORD PTR CS:[VEC7C]
TRAP7D: JMP     SHORT GOT7D
        DB      'VA98QC'
GOT7D:  CALL    DECODE
        JC      OTHER7D
        IRET
OTHER7D:JMP     DWORD PTR CS:[VEC7D]

; Saved CS:IP points to the trapped instruction. Only advance IP
; after recognizing a scalar IN/OUT, including any segment prefixes.
DECODE: PUSH    BP
        MOV     BP,SP
        PUSH    DS
        PUSH    BX
        PUSH    DX
        PUSH    CX
        LDS     BX,[BP+4]
PREFIX: MOV     CL,[BX]
        INC     BX
        MOV     CH,CL
        AND     CH,0E7H
        CMP     CH,26H
        JE      PREFIX
        MOV     CH,CL
        AND     CH,0F4H
        CMP     CH,0E4H         ;E4-E7 immediate or EC-EF via DX.
        JE      SCALAR
        STC
        JMP     SHORT FINISH
SCALAR: TEST    CL,8
        JNZ     VIAREG
        MOV     DL,[BX]
        INC     BX
VIAREG: MOV     [BP+4],BX
        CMP     DL,0A1H
        JB      GDCPORT
        ; Only the temporary launcher can enable these ports.
        CMP     CS:[MODE],'r'
        JE      GDCPORT
        JMP     CGIO
GDCPORT:
        TEST    CL,2
        JNZ     OUTPUT
        TEST    CL,1            ;Zero-extend byte data for word IN.
        JZ      BYTEIN
        XOR     AH,AH
BYTEIN: CMP     DL,60H
        JNE     DATAIN
        ; SETUP polls for both retrace edges. Toggle per read, untimed.
        XOR     CS:[GDCSTAT],20H
        MOV     AL,CS:[GDCSTAT]
        CMP     CS:[NEXTBYTE],5
        ADC     AL,0            ;Bit 0 while cursor reply bytes remain.
        JMP     SHORT HANDLED
DATAIN: XOR     AL,AL
        XOR     BX,BX
        MOV     BL,CS:[NEXTBYTE]
        CMP     BL,5
        JAE     HANDLED
        MOV     AL,CS:[REPLY+BX]
        INC     CS:[NEXTBYTE]
        JMP     SHORT HANDLED
OUTPUT: CMP     DL,62H
        JNE     HANDLED
        MOV     CS:[NEXTBYTE],5
        CMP     AL,0E0H
        JNE     HANDLED
        MOV     BX,CS:[CURSOR]
        MOV     CS:[REPLY],BX
        MOV     CS:[NEXTBYTE],0
HANDLED:CLC
FINISH: POP     CX
        POP     DX
        POP     BX
        POP     DS
        POP     BP
        RET

GDCSTAT DB      4               ;Keep the N3 resident vector offsets.
; Timer vectors follow the original resident handlers to preserve offsets.
VEC1C   DW      OFFSET BIOS1C
SEG1C   DW      0
VEC0A   DW      OFFSET VRTC
SEG0A   DW      0
VEC2F   DW      OFFSET EXIT2F
SEG2F   DW      0
DOSBUSY DD      0
EVENTIP DW      0
EVENTCS DW      0
TICKS   DW      0
FIRING  DB      0

BIOS1C: JMP     SHORT GOT1C
        DB      'VA98QC'
GOT1C:  PUSHF
        CMP     AH,2
        JE      ARM
        POPF
        JMP     DWORD PTR CS:[VEC1C]
ARM:    POPF
        PUSH    AX
        PUSH    DX
        PUSH    CX
        MOV     CS:[EVENTIP],BX
        MOV     CS:[EVENTCS],ES
        ; 56.4 Hz VRTC. Round up and allow one partial first frame.
        ; Decrement first so CX=0 represents 65536 units of 10 ms.
        MOV     AX,CX
        DEC     AX
        MOV     CX,141
        MUL     CX
        ADD     AX,141+249
        ADC     DX,0
        MOV     CX,250
        DIV     CX
        INC     AX
        MOV     CS:[TICKS],AX
        POP     CX
        POP     DX
        POP     AX
        IRET

; NetResetEnvironment precedes memory release and also covers TSRs.
; Cancel on any exit, including nested children, and on later Net_Abort.
EXIT2F: JMP     SHORT GOT2F
        DB      'VA98QC'
GOT2F:  PUSHF
        CMP     AX,1122H
        JE      CANCEL
        CMP     AX,111DH
        JNE     CHAIN2F
CANCEL: MOV     CS:[TICKS],0
CHAIN2F:POPF
        JMP     DWORD PTR CS:[VEC2F]

; The original VRTC handler remains responsible for acknowledging IRQ2.
VRTC:   JMP     SHORT GOT0A
        DB      'VA98QC'
GOT0A:  PUSHF
        CMP     CS:[PAINTED],0
        JE      TIMER
        CALL    UNPAINT
TIMER:
        CMP     CS:[TICKS],0
        JE      CHAIN0A
        CMP     CS:[FIRING],0
        JNE     CHAIN0A
        DEC     CS:[TICKS]
        JNZ     CHAIN0A
        PUSH    BX
        PUSH    ES
        LES     BX,CS:[DOSBUSY]
        CMP     BYTE PTR ES:[BX],0
        POP     ES
        POP     BX
        JE      FIRE
        INC     CS:[TICKS]      ;Retry on the next frame outside DOS.
        JMP     SHORT CHAIN0A
FIRE:   MOV     CS:[FIRING],1   ;Already disarmed. Callback may rearm.
        PUSH    AX
        PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    SI
        PUSH    DI
        PUSH    BP
        PUSH    DS
        PUSH    ES
        CLD
        PUSHF
        CALL    DWORD PTR CS:[EVENTIP]
        POP     ES
        POP     DS
        POP     BP
        POP     DI
        POP     SI
        POP     DX
        POP     CX
        POP     BX
        POP     AX
        MOV     CS:[FIRING],0
CHAIN0A:POPF
        JMP     DWORD PTR CS:[VEC0A]

; QuickC restores the empty PC-98 attribute plane before running
; a program. Drop reverse video even when keyboard polling stops.
PAINTED DB      0
UNPAINT:PUSH    AX
        PUSH    DX
        PUSH    ES
        MOV     DX,153H
        IN      AL,DX
        AND     AL,0FH
        CMP     AL,1
        JNE     PAINTRET
        MOV     AX,0A000H
        MOV     ES,AX
        MOV     AL,ES:[2000H]
        OR      AL,ES:[2F9EH]
        JNZ     PAINTRET
        PUSH    CX
        PUSH    DI
        CLD
        MOV     DI,8000H
        MOV     CX,2000
        MOV     AX,70H
        REP     STOSW
        MOV     CS:[PAINTED],0
        POP     DI
        POP     CX
PAINTRET:
        POP     ES
        POP     DX
        POP     AX
        RET

; PC-98 direct text writers use A200:0000 for attributes. Sample
; on keyboard calls so the application has finished painting.
SYNCTXT:
        PUSH    AX
        MOV     DX,153H
        IN      AL,DX
        AND     AL,0FH
        CMP     AL,1
        JNE     TXTRET
        MOV     AX,0A000H
        MOV     DS,AX
        TEST    BYTE PTR DS:[2000H],1
        JZ      TXTRET
        TEST    BYTE PTR DS:[2F9EH],1
        JZ      TXTRET
        MOV     CS:[PAINTED],1
        MOV     ES,AX
        XOR     SI,SI
        MOV     DI,8000H
        MOV     CX,2000
TXTLOOP:MOV     AL,[SI+2000H]
        MOV     AH,AL
        AND     AL,0E0H
        SHR     AL,1
        AND     AH,4
        OR      AL,AH
        XOR     AH,AH
        STOSW
        LODSW
        ; Move the right marker only on matching JIS halves.
        TEST    AL,80H
        JZ      TXTNEXT
        CMP     AH,21H
        JB      TXTNEXT
        CMP     AH,7EH
        JA      TXTNEXT
        CMP     SI,2
        JE      TXTNEXT
        AND     AL,7FH
        JZ      TXTNEXT
        CMP     AL,5EH
        JA      TXTNEXT
        CMP     AX,[SI-4]
        JNE     TXTNEXT
        OR      AH,80H
        MOV     [SI-2],AX
TXTNEXT:LOOP    TXTLOOP
TXTRET: POP     AX
        RET

KEEP    EQU     ($-START+100H+15)/16

MAIN:   CLD
        XOR     CX,CX
        MOV     CL,BYTE PTR DS:[80H]
        MOV     SI,81H
        CMP     CL,126          ;Leave room for CR inside PSP.
        JA      USAGE
        CALL    TOKEN
        JC      USAGE
        CMP     BYTE PTR [BX],'/'
        JE      OPTION
        MOV     [CHILD],BX
        JCXZ    TOCHECK
        MOV     DI,OFFSET TAIL+1
        MOV     AL,' '
        STOSB
        MOV     [TAIL],CL
        INC     [TAIL]
        REP     MOVSB
        MOV     AL,13
        STOSB
TOCHECK:JMP     CHECKMEM

USAGE:  MOV     AL,1
        JMP     SHORT HELP
SHOWHELP:
        CALL    TOKEN
        JNC     USAGE
        XOR     AL,AL
HELP:   MOV     DX,OFFSET HELPMSG
        JMP     REPORT

OPTION: CMP     BYTE PTR [BX+2],0
        JNE     USAGE
        MOV     AL,[BX+1]
        CMP     AL,'?'
        JE      SHOWHELP
        OR      AL,20H
        MOV     [MODE],AL
        CALL    TOKEN
        JNC     USAGE
        MOV     AL,[MODE]
        CMP     AL,'r'
        JE      CHECKMEM
        CMP     AL,'s'
        JE      MANAGE
        CMP     AL,'u'
        JNE     USAGE
MANAGE: JMP     STATUS

; Consume one whitespace-delimited token into DS:BX, leaving SI/CX
; immediately after the first delimiter. CF means no token remains.
TOKEN:  JCXZ    NONELEFT
        LODSB
        DEC     CX
        CMP     AL,' '
        JE      TOKEN
        CMP     AL,9
        JE      TOKEN
        MOV     BX,SI
        DEC     BX
SCAN:   JCXZ    TOKENEND
        LODSB
        DEC     CX
        CMP     AL,' '
        JE      DELIM
        CMP     AL,9
        JNE     SCAN
DELIM:  DEC     SI
TOKENEND:
        MOV     BYTE PTR [SI],0
        INC     SI
        CLC
        RET
NONELEFT:
        STC
        RET

; VAIO probes installed conventional RAM at boot. Follow the DOS MCB
; chain to its end, since free space alone cannot tell us that size.
CHECKMEM:
        MOV     AX,5641H
        MOV     CL,0F2H
        INT     0DCH
        CMP     AX,5643H
        JNE     CHECKMCB
        MOV     DX,OFFSET VRAMMSG
        JMP     FAILURE
CHECKMCB:
        MOV     AH,52H
        INT     21H
        MOV     AX,ES:[BX-2]
NEXTMCB:CMP     AX,0A000H
        JAE     BADMEM
        MOV     ES,AX
        ADD     AX,ES:[3]
        JC      BADMEM
        INC     AX
        JZ      BADMEM
        CMP     BYTE PTR ES:[0],'M'
        JE      NEXTMCB
        CMP     BYTE PTR ES:[0],'Z'
        JNE     BADMEM
        CMP     AX,0A000H
        JE      SHRINK
BADMEM: MOV     DX,OFFSET MEMMSG
        JMP     FAILURE

; Keep a private stack below the end of the resized PSP block.
SHRINK: CMP     [MODE],'r'
        JNE     LAUNCH
        JMP     RESIDE
LAUNCH: MOV     SP,OFFSET STKTOP
        PUSH    CS
        POP     ES
        MOV     BX,OFFSET STKTOP+15
        MOV     CL,4
        SHR     BX,CL
        MOV     AH,4AH
        INT     21H
        JNC     RESIZED
        JMP     EXECERR
RESIZED:
        ; Protect the EXEC entry while the temporary vectors are live.
        MOV     AX,4A47H
        XOR     BX,BX
        MOV     CL,0F0H
        INT     0DCH
        CMP     AX,474AH
        JNE     NOJFP
        CMP     BX,3
        JNE     NOJFP
        MOV     [JREADY],1
NOJFP:  CALL    GUARDBREAK
        CALL    GETBUSY
        MOV     [TAILSEG],DS
        MOV     [FCB1SEG],DS
        MOV     [FCB2SEG],DS
        PUSHF
        CLI
        MOV     DX,153H
        IN      AL,DX
        MOV     [OLDMAP],AL
        AND     AL,0FH
        CMP     AL,1
        JE      SETSW
        POPF
        MOV     DX,OFFSET MAPMSG
        JMP     FAILURE

SETSW:  CALL    INSTALL
        JNC     HOOKED
        POPF
        JMP     FAILURE
HOOKED: CALL    TRY6F
        MOV     AX,0A000H
        MOV     ES,AX
        MOV     AL,ES:[3FEAH]
        MOV     [OLDSW],AL
        AND     AL,0F8H
        OR      AL,4
        MOV     ES:[3FEAH],AL
        POPF
        PUSH    DS
        POP     ES
        MOV     BX,OFFSET PARAMS
        MOV     DX,[CHILD]
        MOV     AX,4B00H
        INT     21H

; Restore the original mapping before accessing SW3. Preserve EXEC's
; carry across cleanup, including the file-not-found path.
        PUSHF
        CLI
        PUSH    CS
        POP     DS
        CALL    REMOVE
        CMP     [OWN6F],0
        JE      RESTMAP
        CALL    SWAP6F
RESTMAP:
        CLD
        CALL    TEXTMODE
        MOV     DX,153H
        MOV     AL,[OLDMAP]
        OUT     DX,AL
        MOV     AX,0A000H
        MOV     ES,AX
        MOV     AL,[OLDSW]
        MOV     ES:[3FEAH],AL
        PUSH    DS
        POP     ES
        POPF
        JC      EXECERR
        MOV     AH,4DH
        INT     21H
        MOV     AH,4CH
        INT     21H

EXECERR:MOV     DX,OFFSET EXECMSG
FAILURE:MOV     AL,1
REPORT: PUSH    AX
        MOV     AH,9
        INT     21H
        POP     AX
        MOV     AH,4CH
        INT     21H

; Free our inherited environment before installing. Do no console I/O
; between installing the hooks and staying resident (Ctrl-Break).
RESIDE: MOV     AX,DS:[2CH]
        OR      AX,AX
        JZ      NOENV
        MOV     ES,AX
        MOV     AH,49H
        INT     21H
        JC      FREEERR
        MOV     WORD PTR DS:[2CH],0
NOENV:  CALL    GUARDBREAK
        CALL    GETBUSY
        PUSHF
        CLI
        CALL    LOOKUP
        JC      REJECT
        POPF
        CALL    CLOSEFILES
        JC      LATEERR
        PUSHF
        CLI
        CALL    INSTALL         ;Recheck after DOS calls with IF set.
        JNC     STAY
        POPF
LATEERR:MOV     AX,4C01H        ;Standard output may already be closed.
        INT     21H
STAY:   POPF
        MOV     DX,KEEP
        MOV     AX,3100H
        INT     21H

; BREAK ON can invoke INT 23h on entry to 31h, 49h or 4Bh. Let those
; calls continue. DOS restores the PSP's saved INT 23h on exit.
GUARDBREAK:
        MOV     DX,OFFSET IGNORE
        MOV     AX,2523H
        INT     21H
        RET

STATUS: CMP     [MODE],'u'
        JNE     QUERY
        CALL    GUARDBREAK
QUERY:  PUSHF
        CLI
        CALL    LOOKUP
        JNC     REJECT
        CMP     DX,OFFSET DUPMSG
        JNE     REJECT
        CMP     [MODE],'u'
        JE      UNLOAD
        POPF
        MOV     DX,OFFSET ONMSG
        JMP     SHORT SUCCESS
REJECT: POPF
        JMP     FAILURE

; Only use the saved vectors after checking all six live entries,
; the resident PSP and its MCB. DOS free runs after restoring flags.
UNLOAD: PUSH    DS
        MOV     DS,BP
        CALL    REMOVE
        POP     DS
        MOV     ES,BP
        POPF
        MOV     AH,49H
        INT     21H
        JC      FREEERR
        MOV     DX,OFFSET GONEMSG
SUCCESS:XOR     AL,AL
        JMP     REPORT
FREEERR:MOV     DX,OFFSET FREEMSG
        JMP     FAILURE

GETBUSY:
        MOV     AH,34H
        INT     21H
        MOV     WORD PTR [DOSBUSY],BX
        MOV     WORD PTR [DOSBUSY+2],ES
        RET

; Function 31h skips DOS_ABORT, so release our inherited references
; using the PSP handle count and table pointer. Close stdin last.
CLOSEFILES:
        MOV     BX,DS:[32H]
NEXTFILE:
        OR      BX,BX
        JZ      CLOSED
        DEC     BX
        LES     DI,DS:[34H]
        CMP     BYTE PTR ES:[BX+DI],0FFH
        JE      NEXTFILE
        MOV     AH,3EH
        INT     21H
        JNC     NEXTFILE
CLOSED: RET

; CF clear if absent. CF set with DX identifying the state otherwise.
; Even one visible signature prevents overwriting a partly hidden set.
LOOKUP: CLD
        XOR     BP,BP
        XOR     BX,BX
        MOV     SI,OFFSET VEC18
        MOV     DI,18H*4
        CALL    PROBE
        MOV     DI,7CH*4
        CALL    PROBE
        MOV     DI,7DH*4
        CALL    PROBE
        MOV     SI,OFFSET VEC1C
        MOV     DI,1CH*4
        CALL    PROBE
        MOV     DI,0AH*4
        CALL    PROBE
        MOV     DI,2FH*4
        CALL    PROBE
        MOV     DX,OFFSET OFFMSG
        OR      BX,BX
        JZ      ABSENT
        MOV     DX,OFFSET BADMSG
        CMP     BX,6
        JNE     PRESENT
        CMP     BP,10H
        JB      PRESENT
        CMP     BP,0A000H-KEEP
        JA      PRESENT
        MOV     ES,BP
        CMP     ES:[OWNER],BP
        JNE     PRESENT
        CMP     WORD PTR ES:[0],20CDH
        JNE     PRESENT
        CMP     ES:[MODE],0
        JE      WRAPPED
        CMP     ES:[MODE],'r'
        JNE     PRESENT
        MOV     AX,BP
        ADD     AX,KEEP
        CMP     ES:[2],AX
        JNE     PRESENT
        MOV     AX,BP
        DEC     AX
        MOV     ES,AX
        CMP     BYTE PTR ES:[0],'M'
        JE      MCBOK
        CMP     BYTE PTR ES:[0],'Z'
        JNE     PRESENT
MCBOK:  CMP     ES:[1],BP
        JNE     PRESENT
        CMP     WORD PTR ES:[3],KEEP
        JNE     PRESENT
        MOV     DX,OFFSET DUPMSG
        JMP     SHORT PRESENT
WRAPPED:MOV     DX,OFFSET BUSYMSG
PRESENT:STC
ABSENT: RET

; BL counts signatures, BH flags a foreign layout or mixed segments.
PROBE:  XOR     AX,AX
        MOV     ES,AX
        LES     DI,ES:[DI]
        MOV     AX,DI
        ADD     DI,2
        PUSH    SI
        MOV     SI,OFFSET MARKER
        MOV     CX,6
        REPE    CMPSB
        POP     SI
        JNE     ADVANCE
        INC     BL
        CMP     AX,[SI]
        JNE     MISMATCH
        MOV     AX,ES
        CMP     BL,1
        JNE     SAMEPSP
        MOV     BP,AX
SAMEPSP:CMP     AX,BP
        JE      ADVANCE
MISMATCH:MOV    BH,1
ADVANCE:ADD     SI,4
        RET

; Both modes require exclusive use of the write-only VA trap registers,
; disabled on entry. All vector exchanges run with interrupts off.
INSTALL:
        CALL    LOOKUP
        JC      ACTIVE
        MOV     [OWNER],CS
        MOV     [SEG18],CS
        MOV     [SEG7C],CS
        MOV     [SEG7D],CS
        MOV     [SEG1C],CS
        MOV     [SEG0A],CS
        MOV     [SEG2F],CS
        CALL    VECTORS
        MOV     DX,0FFE0H
        MOV     SI,OFFSET PORTS
        MOV     CX,8
SETIO:  LODSB
        OUT     DX,AL
        INC     DX
        LOOP    SETIO
        MOV     DX,0FFEFH
        MOV     AL,3
        OUT     DX,AL
        CLC
ACTIVE: RET

REMOVE: MOV     DX,0FFEFH
        XOR     AL,AL
        OUT     DX,AL

VECTORS:
        CLD
        XOR     AX,AX
        MOV     ES,AX
        MOV     SI,OFFSET VEC18
        MOV     DI,18H*4
        MOV     CX,2
        CALL    EXCHANGE
        MOV     DI,7CH*4
        MOV     CX,4
        CALL    EXCHANGE
        MOV     [TICKS],0
        MOV     SI,OFFSET VEC1C
        MOV     DI,1CH*4
        MOV     CX,2
        CALL    EXCHANGE
        MOV     DI,0AH*4
        MOV     CX,2
        CALL    EXCHANGE
        MOV     DI,2FH*4
        MOV     CX,2
EXCHANGE:
        LODSW
        XCHG    AX,ES:[DI]
        MOV     [SI-2],AX
        ADD     DI,2
        LOOP    EXCHANGE
        RET

; Temporary EXEC only. INSTALL and REMOVE leave ES=0 with IF clear.
; Leave a live FEP alone. Both VA models normally point at IRET.
TRY6F:  MOV     AX,ES:[6FH*4]
        OR      AX,ES:[6FH*4+2]
        JZ      TAKE6F
        PUSH    ES
        LES     BX,DWORD PTR ES:[6FH*4]
        CMP     BYTE PTR ES:[BX],0CFH
        POP     ES
        JNE     SKIP6F
TAKE6F: MOV     [OWN6F],1
        MOV     [SEG6F],CS
SWAP6F: CLD
        MOV     SI,OFFSET VEC6F
        MOV     DI,6FH*4
        MOV     CX,2
        JMP     EXCHANGE
SKIP6F: RET

; PC-98 FEP detection, mode bookkeeping and raw key input. The caller may store
; pointers in the private work area, but we never invoke callbacks.
FEP6F:  JMP     SHORT GOT6F
        DB      11 DUP (0)
        DB      'ATOK'          ;+0Dh
        DB      6 DUP (0)
        DB      30H             ;+17h
GOT6F:  XOR     AL,AL
        CMP     AH,26H
        JE      TABLE6F
        CMP     AH,41H
        JE      KEY6F
        CMP     AH,64H
        JE      READ6F
        CMP     AH,65H
        JE      WRITE6F
        CMP     AH,6AH
        JE      MODE6F
        CMP     AH,6
        JB      DONE6F
        CMP     AH,0BH
        JA      DONE6F
        MOV     AL,AH
        SUB     AL,6
        MOV     CS:[FEPMODE],AL
        XOR     AL,AL
DONE6F: IRET
TABLE6F:MOV     CS:[SESSION],1
        PUSH    CS
        POP     DS
        MOV     DX,OFFSET WORK6F
        IRET
READ6F: MOV     DX,CS:[FEPWORD]
        IRET
WRITE6F:MOV     CS:[FEPWORD],DX
        IRET
MODE6F: MOV     AL,CS:[FEPMODE]
        IRET

; The caller consumes the original key word at +2. Set only the raw
; key status, in conventional memory beyond the wrapper's PSP block.
KEY6F:  CMP     CS:[SESSION],0
        JE      DONE6F
        CMP     SI,0FFA4H       ;Last byte at SI+5Bh must not wrap.
        JA      DONE6F
        PUSH    AX
        PUSH    CX
        MOV     AX,DS
        ; PSP:2 still reflects the initial allocation after resize.
        MOV     CX,CS
        SUB     AX,CX
        JC      BADKEY
        CMP     AX,(STKTOP-START+100H+15)/16
        JB      BADKEY
        MOV     AX,SI
        ADD     AX,5BH
        MOV     CL,4
        SHR     AX,CL
        MOV     CX,DS
        ADD     AX,CX
        JC      BADKEY
        CMP     AX,0A000H
        JAE     BADKEY
        MOV     WORD PTR [SI+5AH],100H
        CALL    JKEY
BADKEY: POP     CX
        POP     AX
        IRET

; Only a temporary FEP session can request the VA planar display.
; In temporary graphics mode use both trap ranges for PC-98 CG.
; Keep A6h outside the ranges. Text mode uses the GDC ports again.
CGPORTS DW      0A1H,0A5H,0A9H,0A9H
CGCODE  DW      0
CGROW   DB      0
CGDIRTY DB      1
CGBITS  DB      32 DUP (0)
CGSET:  MOV     DX,0FFE0H
        MOV     CX,8
CGREG:  MOV     AL,CS:[SI]
        OUT     DX,AL
        INC     SI
        INC     DX
        LOOP    CGREG
        RET

CGIO:   TEST    CL,2
        JZ      CGREAD
        CMP     DL,0A5H
        JNE     CGCHAR
        MOV     CS:[CGROW],AL
        JMP     SHORT CGRET
CGCHAR: CMP     DL,0A1H
        JNE     CGKU
        MOV     BYTE PTR CS:[CGCODE],AL
        JMP     SHORT CGNEW
CGKU:   CMP     DL,0A3H
        JNE     CGRET
        MOV     BYTE PTR CS:[CGCODE+1],AL
CGNEW:  MOV     CS:[CGDIRTY],1
CGRET:  JMP     HANDLED
CGREAD: XOR     AL,AL
        TEST    CL,1
        JZ      CGIN
        XOR     AH,AH
CGIN:   CMP     DL,0A9H
        JNE     CGRET
        CMP     CS:[CGDIRTY],0
        JE      CGHIT
        MOV     DX,CS:[CGCODE]
        CMP     DL,21H
        JB      CGRET
        CMP     DL,7EH
        JA      CGRET
        DEC     DH
        CMP     DH,5DH
        JA      CGRET
        ; Zero-based ku and JIS cell to Shift-JIS.
        SHR     DH,1
        JC      CGEVEN
        ADD     DL,1FH
        CMP     DL,7FH
        JB      CGLEAD
        INC     DL
        JMP     SHORT CGLEAD
CGEVEN: ADD     DL,7EH
CGLEAD: ADD     DH,81H
        CMP     DH,0A0H
        JB      CGFONT
        ADD     DH,40H
CGFONT: PUSH    AX
        PUSH    BP
        PUSH    ES
        PUSH    CS
        POP     ES
        MOV     BP,OFFSET CGBITS
        PUSH    DI
        MOV     DI,BP
        MOV     CX,16
        XOR     AX,AX
        CLD
        REP     STOSW
        POP     DI
        MOV     AH,23H
        INT     83H
        POP     ES
        POP     BP
        POP     AX
        MOV     CS:[CGDIRTY],0
CGHIT:  XOR     BX,BX
        MOV     BL,CS:[CGROW]
        AND     BL,0FH
        SHL     BL,1
        TEST    CS:[CGROW],20H
        JNZ     CGLEFT
        INC     BX
CGLEFT: MOV     AL,CS:[CGBITS+BX]
        JMP     HANDLED

DISPLAY18:
        CMP     CS:[SESSION],0
        JE      RET18
        CMP     AH,40H
        JE      SHOWG
        CMP     AH,41H
        JNE     RET18
        CALL    TEXTMODE
RET18:  IRET

SHOWG:  CMP     CS:[GRAPHICS],0
        JNE     RET18
        CALL    SETDISPLAY
        IRET

TEXTMODE:
        CMP     CS:[GRAPHICS],0
        JNE     SETDISPLAY
        RET
SETDISPLAY:
        PUSH    AX
        PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    SI
        PUSH    DI
        PUSH    BP
        PUSH    DS
        PUSH    ES
        CLD
        CMP     CS:[GRAPHICS],0
        JNE     RESTORETEXT
        MOV     BX,2000H
        MOV     CX,3
        XOR     DX,DX
        XOR     AX,AX
        INT     8FH
        OR      AX,AX
        JZ      PLANAR
        JMP     DISPLAYDONE
PLANAR:
        MOV     CS:[GRAPHICS],1
        MOV     AX,300H
        MOV     CX,3
        INT     8FH
        OR      AX,AX
        JNZ     RESTORETEXT
        ; The VA uses 64 KiB planes. Display the upper 32 KiB of
        ; each (FSA and DSA count all four planes). PC-98 blue
        ; A800h and green B800h then land directly on planes 0/1.
        ; Red at B000h is outside the window. Use green for the
        ; ruler and white for the two-plane text. Clear plane 2.
        MOV     AX,802H
        MOV     CX,0FC00H
        INT     8FH
        OR      AX,AX
        JNZ     RESTORETEXT
        MOV     AX,803H
        MOV     CX,0FFFFH
        INT     8FH
        OR      AX,AX
        JNZ     RESTORETEXT
        MOV     DX,202H
        MOV     AL,2
        OUT     DX,AL
        MOV     DX,210H
        OUT     DX,AL
        MOV     DX,153H
        IN      AL,DX
        AND     AL,0E0H
        OR      AL,4
        OUT     DX,AL
        MOV     AX,0C800H
        MOV     ES,AX
        XOR     AX,AX
        XOR     DI,DI
        MOV     CX,4000H
        REP     STOSW
        MOV     CS:[CGCODE],0
        MOV     CS:[CGROW],0
        MOV     CS:[CGDIRTY],1
        MOV     SI,OFFSET CGPORTS
        CALL    CGSET
        JMP     SHORT DISPLAYDONE
RESTORETEXT:
        CLD
        PUSH    CS
        POP     DS
        CALL    FEPEDIT
        MOV     [FEPLEN],0
        MOV     [FEPPC],0
        MOV     [FEPWIDE],0
        MOV     SI,OFFSET PORTS
        CALL    CGSET
        MOV     DX,153H
        MOV     AL,CS:[OLDMAP]
        OUT     DX,AL
        MOV     AX,802H
        MOV     CX,3E0H         ;Standard VA red and magenta.
        INT     8FH
        MOV     AX,803H
        MOV     CX,3FFH
        INT     8FH
        XOR     BX,BX
        MOV     CX,3
        XOR     DX,DX
        XOR     AX,AX
        INT     8FH
        OR      AX,AX
        JNZ     DISPLAYDONE
        MOV     AX,300H
        MOV     CX,12H
        INT     8FH
        OR      AX,AX
        JNZ     DISPLAYDONE
        MOV     CS:[GRAPHICS],0
DISPLAYDONE:
        POP     ES
        POP     DS
        POP     BP
        POP     DI
        POP     SI
        POP     DX
        POP     CX
        POP     BX
        POP     AX
        RET

VA98FEP EQU 1
        INCLUDE VAFEP.INC
; Run the project front end only for temporary graphics sessions.
; The editor consumes the physical key after this call.
JKEY:   CMP     CS:[JREADY],0
        JE      JEXIT
        CMP     CS:[GRAPHICS],0
        JE      JEXIT
        CMP     SI,0FF9CH
        JA      JEXIT
        MOV     AX,SI
        ADD     AX,63H
        MOV     CL,4
        SHR     AX,CL
        MOV     CX,DS
        ADD     AX,CX
        JC      JEXIT
        CMP     AX,0A000H
        JB      JSTART
JEXIT:  RET
JSTART:
        PUSH    BX
        PUSH    DX
        PUSH    DI
        PUSH    BP
        PUSH    ES
        PUSH    DS
        PUSH    SI
        CLD
        MOV     DX,153H
        IN      AL,DX
        AND     AL,0FH
        CMP     AL,4
        JNE     JPLAIN
        MOV     AH,0AH
        INT     82H
        JNC     JPEEK
JPLAIN:
        CLC
        JMP     SHORT JRAW
JPEEK:  PUSH    CS
        POP     ES
        CALL    FEPKEY
JRAW:   POP     SI
        POP     DS
        JNC     JEND
        MOV     WORD PTR [SI+5AH],0
        CMP     CS:[FEPREAD],0
        JE      JEND
        MOV     CS:[FEPREAD],0
        XOR     BX,BX
JLEN:   CMP     BYTE PTR CS:[FEPBUF+BX],0
        JE      JTEXT
        INC     BX
        CMP     BX,FEPVISIBLE
        JB      JLEN
JTEXT:  OR      BX,BX
        JZ      JEND
        MOV     WORD PTR [SI+6],0
        MOV     [SI+0EH],BX
        MOV     [SI+10H],CS
        MOV     WORD PTR [SI+12H],OFFSET FEPBUF
        MOV     WORD PTR [SI+58H],0
        MOV     WORD PTR [SI+5CH],0
        MOV     WORD PTR [SI+5AH],200H
JEND:   POP     ES
        POP     BP
        POP     DI
        POP     DX
        POP     BX
JRET:   RET
JREADY  DB      0
JFONT   DB      32 DUP (0)
; Plane 2 is private to the wrapper. Place short readings between
; the editor status fields and move longer ones above the status row.
JSTRIP  EQU     362*80
JTOP    EQU     JSTRIP-16*80
JMODE   DB      '[H]',0
JIDLE:  CMP     [FEPWIDE],0
        JE      JCLEAR
        MOV     SI,OFFSET JMODE
        JMP     SHORT JSHOW
JCLEAR: MOV     AX,0C800H
        MOV     ES,AX
        MOV     DI,JTOP
        XOR     AX,AX
        MOV     CX,1280
        CLD
        REP     STOSW
        RET
JSHOW:  CALL    JCLEAR
        MOV     DI,JSTRIP+12
        XOR     BX,BX
JCOUNT: CMP     BYTE PTR [SI+BX],0
        JE      JNEXT
        INC     BX
        CMP     BX,48
        JBE     JCOUNT
        MOV     DI,JTOP
JNEXT:  LODSB
        OR      AL,AL
        JZ      JRET
        MOV     DL,AL
        XOR     DH,DH
        CMP     AL,80H
        JB      JFETCH
        CMP     AL,0A0H
        JB      JPAIR
        CMP     AL,0E0H
        JB      JFETCH
JPAIR:
        XCHG    DH,DL
        LODSB
        MOV     DL,AL
JFETCH: PUSH    SI
        PUSH    DI
        PUSH    ES
        PUSH    CS
        POP     ES
        MOV     BP,OFFSET JFONT
        MOV     AH,23H
        INT     83H
        POP     ES
        MOV     SI,OFFSET JFONT
        MOV     CX,16
JLINE:  MOVSB
        OR      DH,DH
        JZ      JHALF
        MOVSB
        DEC     DI
JHALF:  ADD     DI,79
        LOOP    JLINE
        POP     DI
        POP     SI
        INC     DI
        OR      DH,DH
        JZ      JNEXT
        INC     DI
        JMP     SHORT JNEXT

SESSION DB      0
GRAPHICS DB     0
VEC6F   DW      OFFSET FEP6F
SEG6F   DW      0
OWN6F   DB      0
FEPMODE DB      0
FEPWORD DW      0
WORK6F DB      100H DUP (0)

PORTS   DW      60H,60H,62H,62H
CHILD   DW      0
OLDMAP  DB      0
OLDSW   DB      0
PARAMS  DW      0               ;Inherit environment.
        DW      OFFSET TAIL
TAILSEG DW      0
        DW      OFFSET BLANKFCB
FCB1SEG DW      0
        DW      OFFSET BLANKFCB
FCB2SEG DW      0
BLANKFCB DB     0,11 DUP (' '),25 DUP (0)
TAIL    DB      0,13,126 DUP (0)
HELPMSG DB      'Usage: VA98 program.COM|EXE [arguments]',13,10
        DB      '       VA98 /R (install), /S (status), /U (remove)',13,10,'$'
ONMSG   DB      'VA98 resident active.',13,10,'$'
OFFMSG  DB      'VA98 inactive.',13,10,'$'
GONEMSG DB      'VA98 removed.',13,10,'$'
DUPMSG  DB      'VA98 already resident.',13,10,'$'
BADMSG  DB      'VA98 vectors or owner changed.',13,10,'$'
FREEMSG DB      'VA98 could not free memory.',13,10,'$'
BUSYMSG DB      'VA98 wrapper already active.',13,10,'$'
VRAMMSG DB      'VA98 is unavailable while VRAM.COM is active.',13,10,'$'
MEMMSG  DB      'VA98 requires 640 KB of conventional memory.',13,10,'$'
MAPMSG  DB      'VA98 requires the normal text memory mapping.',13,10,'$'
EXECMSG DB      'VA98 could not run the program.',13,10,'$'
        DB      512 DUP (?)
STKTOP  LABEL   BYTE
CODE    ENDS
        END     START
