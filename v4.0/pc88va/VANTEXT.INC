; Native PC-88VA V3 text substrate (MASM 5.10, 8086).
; References: VA Technical Manual (BNN) 4.1-4.4 and IDP status;
; MINIX 1.7.5/pc88va/tsp/direct.c and m5/window.s.
;
; Include in a writable code segment. Near, synchronous, single owner;
; serialize calls and exclude any other TVRAM/TSP writers (including ROM
; display services). Code/state must be outside A0000h-DFFFFh. Enter with
; bank 1 NOT mapped, TF clear and no NMI that requires the aperture/stack.
; SS/DS and caller buffers may be in the normal aperture: no stack, caller
; memory or interrupt servicing is used while bank 1 is selected.
; Unless specified, AX BX CX DX SI DI and arithmetic flags are scratch;
; BP and segment registers are preserved, as are caller IF and DF.
; No routine calls DOS or BIOS. No firmware state is saved or restored.

VNT_COLS       EQU 80
VNT_ROWS       EQU 25
VNT_PITCH      EQU VNT_COLS*2
VNT_BACKROWS   EQU 200
VNT_LASTRSA    EQU (VNT_BACKROWS-VNT_ROWS)*VNT_PITCH
VNT_LABEL      EQU VNT_BACKROWS*VNT_PITCH
VNT_ATTRPLANE  EQU 8000H
VNT_SPR        EQU 7E00H
VNT_SCR        EQU 7F00H
VNT_RSA        EQU VNT_SCR+10H
VNT_CURSOR     EQU VNT_SPR+31*8
VNT_PATTERN    EQU VNT_LABEL+VNT_PITCH ;32 bytes in the gap, not the ROM pattern
VNT_CHUNK      EQU 32

; Init owns its tables and cursor pattern. Main text and independent label
; storage are disjoint; the label row (FFh) is initially not scanned.
; The two text planes stop at 7DA0h/FDA0h (exclusive). No graphics writes.
; All offsets above are CPU bytes (sprite pattern address is a TSP word).

VNT_MAP MACRO
        PUSHF
        CLI
        CLD
        MOV     DX,0153H
        IN      AL,DX
        MOV     BP,AX
        AND     AL,0F0H
        OR      AL,1
        OUT     DX,AL
ENDM

VNT_UNMAP MACRO
        MOV     AX,BP
        OUT     DX,AL
        POPF
ENDM

; VntInit: acquire a native 80x25 display from V3 DOS. Inherit the DOS
; scan clock and palette; disable graphics composition, not graphics RAM.
; CF on IDP error/timeout (may leave display stopped or partly configured).
; Do not use the primitives unless init succeeded.
VntInit:
        XOR     DI,DI
        ; Fall through.
; VntInitAt: same, DI is an aligned row offset, with at least 50 rows
; before VNT_LABEL. VAIO leaves the stock ROM's text buffers untouched:
; its keyboard ROM can still redraw the old soft-key row on modifiers.
VntInitAt:
        MOV     CS:[VntHead],DI
        MOV     SI,OFFSET VntOff
        CALL    VntCommand
        JNC     VntInitPorts
        RET
VntInitPorts:
        MOV     DX,0148H
        MOV     AL,3            ;V3 word access, 16-dot ANK, text enabled
        OUT     DX,AL
        MOV     DX,0106H
        MOV     AX,0089H        ;Sprite over text; graphics sources hidden
        OUT     DX,AX
        MOV     DL,08H
        XOR     AX,AX
        OUT     DX,AX

        MOV     CS:[VntPos],AX
        MOV     AX,CS:[VntHead]
        MOV     CS:[VntOrigin],AX
        MOV     CS:[VntVisible],1
        MOV     CS:[VntColor],70H
        MOV     CS:[VntRows],25
        MOV     CS:[VntRaster],16
        XOR     AX,AX
        MOV     DI,VNT_SPR
        MOV     CX,256          ;Disable other sprites, clear all split fields
        CALL    VntFill

        MOV     SI,OFFSET VntTable
VntInitWord:
        MOV     DI,CS:[SI]
        MOV     AX,CS:[SI+2]
        ADD     SI,4
        MOV     CX,1
        CALL    VntFill
        CMP     SI,OFFSET VntTableEnd
        JB      VntInitWord

        MOV     DI,VNT_RSA
        MOV     AX,CS:[VntOrigin]
        MOV     CX,1
        CALL    VntFill
        MOV     DI,CS:[VntOrigin]
        MOV     CX,VNT_COLS*VNT_ROWS
        CALL    VntBlank
        CALL    VntClearLabel
        CALL    VntDrawCursor

        MOV     SI,OFFSET VntSetup
VntInitCmd:
        CALL    VntCommand
        JC      VntInitDone
        CMP     SI,OFFSET VntSetupEnd
        JB      VntInitCmd
        CLC
VntInitDone:
        RET

; VntMode: AL = 20 or 25 physical rows. Set rasters; follow with
; VntLayout (AL = visible main rows, either full height or one less).
VntMode:
        MOV     SI,OFFSET VntDef25
        CMP     AL,25
        JE      VntModeSet
        MOV     SI,OFFSET VntDef20
VntModeSet:
        PUSH    SI
        CALL    VntCommand
        POP     SI
        JC      VntModeDone
        MOV     AL,CS:[SI+5]
        INC     AL
        MOV     CS:[VntRaster],AL
        CLC
VntModeDone:
        RET

VntLayout:
        MOV     CS:[VntRows],AL
        MUL     CS:[VntRaster]
        MOV     DI,VNT_SCR+14H
        MOV     CX,1
        CALL    VntFill
        XOR     AX,AX
        MOV     AL,CS:[VntRaster]
        MOV     DI,VNT_SCR+34H
        MOV     CX,1
        CALL    VntFill
        MOV     DX,CS:[VntPos]
        CMP     DH,CS:[VntRows]
        JB      VntLayoutPos
        MOV     DH,CS:[VntRows]
        DEC     DH
VntLayoutPos:
        JMP     VntLocate

; VntGetPos / VntLocate: DX = zero-based row in DH and column in DL.
; Locate updates sprite and state; CF if out of bounds. No implicit wrap.
VntGetPos:
        MOV     DX,CS:[VntPos]
        RET

VntLocate:
        CMP     DH,CS:[VntRows]
        JAE     VntBadCoord
        CMP     DL,VNT_COLS
        JAE     VntBadCoord
        MOV     CS:[VntPos],DX
        CALL    VntDrawCursor
        CLC
        RET
VntBadCoord:
        STC
        RET

; VntShow: AL=0 hides the cursor, nonzero shows it without moving it.
VntShow:
        MOV     CS:[VntVisible],AL
VntDrawCursor:
        MOV     DX,CS:[VntPos]
        MOV     AL,DH
        MUL     CS:[VntRaster]
        SHR     AX,1            ;Y in double-height sprite units
        CMP     CS:[VntRaster],16
        JE      VntDrawY
        ADD     AX,2            ;Underline in the last two rasters.
VntDrawY:MOV    BX,AX
        MOV     CL,3
        CMP     CS:[VntVisible],0
        JE      VntCursorHidden
        OR      BX,0200H        ;Sprite enable (SW).
VntCursorHidden:
        OR      BX,0400H        ;Eight scan units, double height.
        MOV     AL,DL
        XOR     AH,AH
        SHL     AX,CL           ;X in pixels
        OR      AX,0400H        ;Monochrome
        MOV     SI,AX
        PUSH    ES
        PUSH    BP
        MOV     AX,0A000H
        MOV     ES,AX
        VNT_MAP
        MOV     ES:[VNT_CURSOR],BX
        MOV     ES:[VNT_CURSOR+2],SI
        VNT_UNMAP
        POP     BP
        POP     ES
        RET

; VntAttr: AL = mode 1 attribute (palette index in high nibble; low
; bits are native effects, e.g. bit 2 reverse, bit 1 blink). Zero high
; byte is written to the attribute word. Applies to subsequent writes/erase.
VntAttr:
        MOV     CS:[VntColor],AL
        RET

; VntCell: AX = native cell word (AH=0 for ANK), DX = row/column.
; Row FFh addresses the independent label row. Does not move the cursor.
; CF on bad coordinates. VntPair accepts AX = Shift-JIS lead:trail in
; AH:AL, standard ranges 81h..9Fh, E0h..EFh (not CP932 extensions).
; It rejects malformed byte ranges and any pair crossing the row edge;
; it does not check for unassigned JIS glyphs.
VntPair:
        CMP     DL,VNT_COLS-1
        JAE     VntBadPair
        CMP     AH,81H
        JB      VntBadPair
        CMP     AH,9FH
        JBE     VntPairLow
        CMP     AH,0E0H
        JB      VntBadPair
        CMP     AH,0EFH
        JA      VntBadPair
        SUB     AH,0C1H
        JMP     SHORT VntPairLead
VntPairLow:
        SUB     AH,81H
VntPairLead:
        CMP     AL,40H
        JB      VntBadPair
        CMP     AL,0FCH
        JA      VntBadPair
        CMP     AL,7FH
        JE      VntBadPair
        SHL     AH,1
        INC     AH              ;JIS row minus 20h
        CMP     AL,9FH
        JB      VntPairOdd
        INC     AH
        SUB     AL,7EH          ;JIS column in AL
        JMP     SHORT VntPairEncode
VntPairOdd:
        CMP     AL,7FH
        JB      VntPairSub
        DEC     AL
VntPairSub:
        SUB     AL,1FH
VntPairEncode:
        XCHG    AL,AH
        MOV     CX,2
        JMP     SHORT VntWrite
VntBadPair:
        STC
        RET

VntCell:
        MOV     CX,1
VntWrite:
        MOV     SI,AX
        CALL    VntOffset
        JNC     VntWriteCell
        RET
VntWriteCell:
        MOV     CH,DL           ;Keep the column while DX is the map port.
        XOR     BX,BX
        MOV     BL,CS:[VntColor]
        PUSH    BP
        PUSH    ES
        MOV     AX,0A000H
        MOV     ES,AX
        VNT_MAP
        ; Replacing only one half of a matched pair blanks its mate.
        OR      CH,CH
        JZ      VntWriteRight
        MOV     AX,ES:[DI]
        TEST    AH,80H
        JZ      VntWriteRight
        AND     AH,7FH
        CMP     AX,ES:[DI-2]
        JNE     VntWriteRight
        MOV     WORD PTR ES:[DI-2],' '
        MOV     ES:[DI-2+VNT_ATTRPLANE],BX
VntWriteRight:
        ADD     CH,CL
        CMP     CH,VNT_COLS
        JAE     VntWriteCells
        CMP     CL,2
        JE      VntWritePairRight
        MOV     AX,ES:[DI]
        TEST    AH,AH
        JLE     VntWriteCells
        OR      AH,80H
        CMP     AX,ES:[DI+2]
        JNE     VntWriteCells
        MOV     WORD PTR ES:[DI+2],' '
        MOV     ES:[DI+2+VNT_ATTRPLANE],BX
        JMP     SHORT VntWriteCells
VntWritePairRight:
        MOV     AX,ES:[DI+2]
        TEST    AH,AH
        JLE     VntWriteCells
        OR      AH,80H
        CMP     AX,ES:[DI+4]
        JNE     VntWriteCells
        MOV     WORD PTR ES:[DI+4],' '
        MOV     ES:[DI+4+VNT_ATTRPLANE],BX
VntWriteCells:
        MOV     ES:[DI],SI
        MOV     ES:[DI+VNT_ATTRPLANE],BX
        CMP     CL,2
        JNE     VntWriteUnmap
        OR      SI,8000H
        MOV     ES:[DI+2],SI
        MOV     ES:[DI+VNT_ATTRPLANE+2],BX
VntWriteUnmap:
        VNT_UNMAP
        POP     ES
        POP     BP
        CLC
VntWriteDone:
        RET

; VntErase: DX = start row/column, CX = cells within that row (0 is OK).
; VntClear: clear visible main region, home cursor, keep RSA and label.
; VntClearLabel: clear only label storage. All use the current attribute.
VntErase:
        CALL    VntOffset
        JC      VntBadErase
        XOR     BX,BX
        MOV     BL,DL
        NEG     BX
        ADD     BX,VNT_COLS
        CMP     CX,BX
        JA      VntBadErase
        CALL    VntBlank
        CLC
        RET
VntBadErase:
        STC
        RET

VntClear:
        MOV     DI,CS:[VntOrigin]
        MOV     AL,CS:[VntRows]
        MOV     CL,VNT_COLS
        MUL     CL
        MOV     CX,AX
        CALL    VntBlank
        XOR     DX,DX
        JMP     VntLocate

VntClearLabel:
        MOV     DI,VNT_LABEL
        MOV     CX,VNT_COLS
        JMP     VntBlank

; VntScroll: advance one line, blank the new bottom in current attribute.
; When out of tail room, compact retained rows in BOTH planes to the head.
; Source and destination do not overlap and RSA is published last, so the
; display never scans the partially copied destination. Cursor stays put.
VntScroll:
        MOV     AX,CS:[VntOrigin]
        CMP     AX,VNT_LASTRSA
        JB      VntScrollAdvance
        MOV     SI,VNT_LASTRSA+VNT_PITCH
        MOV     DI,CS:[VntHead]
        CALL    VntRetained
        CALL    VntCopy
        MOV     SI,VNT_ATTRPLANE+VNT_LASTRSA+VNT_PITCH
        MOV     DI,CS:[VntHead]
        ADD     DI,VNT_ATTRPLANE
        CALL    VntRetained
        CALL    VntCopy
        MOV     AX,CS:[VntHead]
        JMP     SHORT VntScrollBlank
VntScrollAdvance:
        ADD     AX,VNT_PITCH
VntScrollBlank:
        PUSH    AX
        MOV     DI,AX
        CALL    VntRetained
        SHL     CX,1
        ADD     DI,CX
        MOV     CX,VNT_COLS
        CALL    VntBlank
        POP     AX
        MOV     CS:[VntOrigin],AX
        MOV     DI,VNT_RSA
        MOV     CX,1
        JMP     VntFill

VntRetained:
        MOV     AL,CS:[VntRows]
        DEC     AL
        MOV     CL,VNT_COLS
        MUL     CL
        MOV     CX,AX
        RET

; Internals. DX -> DI, validate BEFORE computing any TVRAM address.
; SI (cell data) and CX (count) untouched.
VntOffset:
        CMP     DL,VNT_COLS
        JAE     VntBadOffset
        CMP     DH,0FFH
        JE      VntOffsetLabel
        CMP     DH,CS:[VntRows]
        JAE     VntBadOffset
        MOV     AL,DH
        MOV     BL,VNT_PITCH
        MUL     BL
        ADD     AX,CS:[VntOrigin]
        JMP     SHORT VntOffsetCol
VntOffsetLabel:
        MOV     AX,VNT_LABEL
VntOffsetCol:
        XOR     BH,BH
        MOV     BL,DL
        SHL     BX,1
        ADD     AX,BX
        MOV     DI,AX
        CLC
        RET
VntBadOffset:
        STC
        RET

; DI = code-plane offset, CX = cell count. Caller proved full range.
VntBlank:
        PUSH    DI
        PUSH    CX
        MOV     AX,' '
        CALL    VntFill
        POP     CX
        POP     DI
        ADD     DI,VNT_ATTRPLANE
        XOR     AX,AX
        MOV     AL,CS:[VntColor]
        ; Fall into VntFill.

; DI CPU byte offset, CX words, AX fill. SI preserved for init table.
VntFill:
        PUSH    SI
        PUSH    BP
        PUSH    ES
        MOV     BX,AX
        MOV     AX,0A000H
        MOV     ES,AX
        MOV     SI,CX
VntFillChunk:
        OR      SI,SI
        JZ      VntFillDone
        MOV     CX,VNT_CHUNK
        CMP     CX,SI
        JBE     VntFillCount
        MOV     CX,SI
VntFillCount:
        SUB     SI,CX
        VNT_MAP
        MOV     AX,BX
        REP     STOSW
        VNT_UNMAP
        JMP     SHORT VntFillChunk
VntFillDone:
        POP     ES
        POP     BP
        POP     SI
        RET

; TVRAM -> TVRAM, forward nonoverlapping ranges. SI/DI offsets, CX words.
; ES source override avoids changing DS even between IRQ windows.
VntCopy:
        PUSH    ES
        PUSH    BP
        MOV     AX,0A000H
        MOV     ES,AX
        MOV     BX,CX
VntCopyChunk:
        OR      BX,BX
        JZ      VntCopyDone
        MOV     CX,VNT_CHUNK
        CMP     CX,BX
        JBE     VntCopyCount
        MOV     CX,BX
VntCopyCount:
        SUB     BX,CX
        VNT_MAP
        REP     MOVS WORD PTR ES:[DI],WORD PTR ES:[SI]
        VNT_UNMAP
        JMP     SHORT VntCopyChunk
VntCopyDone:
        POP     BP
        POP     ES
        RET

; CS:SI = count, command, parameters. BUSY remains set until last byte;
; wait only for input buffer free between parameters. Every wait bounded.
VntCommand:
        XOR     BH,BH
        MOV     BL,CS:[SI]
        INC     SI
        MOV     AH,5            ;BUSY | IBF
        CALL    VntWait
        JC      VntCommandDone
        MOV     AL,CS:[SI]
        INC     SI
        OUT     DX,AL
VntParam:
        OR      BX,BX
        JZ      VntCommandEnd
        MOV     AH,1            ;IBF
        CALL    VntWait
        JC      VntCommandDone
        MOV     AL,CS:[SI]
        INC     SI
        MOV     DL,46H
        OUT     DX,AL
        DEC     BX
        JMP     SHORT VntParam
VntCommandEnd:
        MOV     AH,5
        ; Fall into VntWait.
VntWait:
        MOV     DX,0142H
        MOV     CX,4096
VntPoll:
        IN      AL,DX
        TEST    AL,10H          ;IDP error
        JNZ     VntTimeout
        TEST    AL,AH
        JZ      VntCommandDone ;TEST cleared CF
        LOOP    VntPoll
VntTimeout:
        STC
VntCommandDone:
        RET

VntOff  DB      0,13H           ;DSPOFF
VntSetup:
        DB      14,10H,1,87,16,0,159,0,16,15,25,0,144,64,7,8 ;SYNC, 640x400
VntDef25 DB     6,14H,0,128,32,15,15,32 ;DSPDEF, attribute delta 8000h
        DB      1,16H,0         ;ACTSCR split 0
        DB      1,15H,0F8H      ;CURDEF sprite 31; descriptor controls SW
        DB      3,82H,7EH,0,2   ;SPRON at 7E00h, double height
        DB      3,12H,7FH,0,0   ;DSPON at 7F00h
VntSetupEnd:
VntDef20 DB     6,14H,0,128,32,19,19,32

VntTable:
        DW      VNT_SCR+04H,VNT_BACKROWS
        DW      VNT_SCR+08H,VNT_PITCH
        DW      VNT_SCR+0AH,7001H ;Attribute mode 1, black background
        DW      VNT_SCR+14H,400
        DW      VNT_SCR+16H,640
        DW      VNT_SCR+24H,1
        DW      VNT_SCR+28H,VNT_PITCH
        DW      VNT_SCR+2AH,7001H
        DW      VNT_SCR+30H,VNT_LABEL
        DW      VNT_SCR+34H,16
        DW      VNT_SCR+36H,640
        DW      VNT_CURSOR+4,VNT_PATTERN/2
        DW      VNT_CURSOR+6,00F0H ;Monochrome, white, transparent zero bits
        DW      VNT_PATTERN+0,0,VNT_PATTERN+2,0
        DW      VNT_PATTERN+4,0,VNT_PATTERN+6,0
        DW      VNT_PATTERN+8,0,VNT_PATTERN+10,0
        DW      VNT_PATTERN+12,0,VNT_PATTERN+14,0
        DW      VNT_PATTERN+16,0,VNT_PATTERN+18,0
        DW      VNT_PATTERN+20,0,VNT_PATTERN+22,0
        DW      VNT_PATTERN+24,0,VNT_PATTERN+26,0
        DW      VNT_PATTERN+28,00FFH,VNT_PATTERN+30,0 ;8x2 underline
VntTableEnd:
VntHead         DW 0           ;First backing row (byte offset).
VntOrigin       DW 0           ;Byte offset mirrored by split 0 RSA
VntPos          DW 0           ;Cursor row:col, independent of RSA
VntColor        DB 70H
VntVisible      DB 1
VntRows         DB 25
VntRaster       DB 16
