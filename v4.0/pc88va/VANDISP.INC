; Resident VAIO display adapter. Near calls implement only the INT 83h
; subset used by CON/JFP. In stock mode the ROM gets the original inputs.
; Native calls preserve registers except DX for 26h/27h and CX for 1Ah.
VDISPLAY:
        PUSHF
        CMP     CS:[VRAMON],0
        JNE     NDisplay
        POPF
        INT     83H
        RET
NDisplay:
        POPF
        PUSH    AX
        PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    SI
        PUSH    DI
        PUSH    BP
        PUSH    DS
        PUSH    ES
        XOR     BX,BX
        MOV     BL,AH
        CMP     BL,2FH
        JA      NdUnsupported
        SHL     BX,1
        CALL    WORD PTR CS:[NdTable+BX]
        JMP     SHORT NdReturn
NdUnsupported:
        STC
NdReturn:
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

NdTable DW NdChu,NdLiteral,NdStr,NdOK,NdOK,NdAttr,NdOK,NdOK
        DW NdLocate,NdMove,NdMove,NdMove,NdMove,NdIndex,NdReverse,NdOK
        DW NdOK,NdOK,NdOK,NdLines,NdOK,NdLines,NdOK,NdErase
        DW NdErase,NdOK,NdAddr,NdSelect,NdOK,NdSplit,NdOK,NdOK
        DW NdOK,NdOK,NdOK,NdOK,NdMode,NdCursor,NdAsk,NdGetAttr
        DW NdOK,NdOK,NdOK,NdOK,NdOK,NdOK,NdOK,NdSoft

NdSystem DB 0                  ;Selected split (DOS coordinates are col:row).
NdSysPos DB 0                  ;System split has one independently saved cursor.
NdOtherAttr DB 70H             ;Attribute of the unselected split.
NdCurCmd DB 1,15H,0F8H

; INT DC AX=5641h CL=F8h, native text client (GW-BASIC).
; BX=0 takes the visible system row, DX=client DOS PSP; returns BX=row
; offset, CH=main height, DX=zero-based main col:row. BX=1 releases it
; and repaints DOS.
; BX=2/3 moves the main cursor to DX and hides/shows it. Only the
; acquiring caller's code segment can move the cursor or release the row.
; AX=564Ah on success, unchanged on refusal. No general display dispatch.
NdOwner DW 0
NdPSP   DW 0                  ;Lifetime only; not the F8 caller identity.
NdCursorPending DB 0          ;Restore on the next DOS CON request.
NdClient:
        CMP     CS:[VRAMON],0
        JE      NdClientRet
        PUSH    BP
        MOV     BP,SP
        MOV     BP,[BP+4]       ;Interrupted CS, not a caller-supplied argument.
        OR      BP,BP
        JZ      NdClientPop
        CMP     BP,9000H
        JAE     NdClientPop
        MOV     AX,SS
        CMP     AX,9000H
        JAE     NdClientReject
        OR      BX,BX
        JZ      NdClientTake
        CMP     BP,CS:[NdOwner]
        JNE     NdClientReject
        CMP     BX,3
        JBE     NdClientSet
NdClientReject:
        MOV     AX,5641H
NdClientPop:
        POP     BP
NdClientRet:
        IRET
NdClientTake:
        OR      DX,DX
        JZ      NdClientReject
        CMP     DX,9000H
        JAE     NdClientReject
        CMP     CS:[NdOwner],0
        JNE     NdClientReject
        CMP     CS:[LABELON],10
        JNE     NdClientReject
        CMP     CS:[FEPDRAWN],0
        JNE     NdClientReject
        CMP     CS:[NdSystem],0
        JNE     NdClientReject
        MOV     AL,CS:[VntRows]
        CMP     AL,19
        JE      NdClientLease
        CMP     AL,24
        JNE     NdClientReject
NdClientLease:
        ; DOS 4 dispatches AH=62h directly, with IRQs off and no DOS
        ; state/stack changes. Bind the foreground lease to CurrentPDB.
        PUSH    BX
        MOV     AH,62H
        INT     21H
        CMP     BX,DX
        POP     BX
        JNE     NdClientReject
        MOV     CS:[NdPSP],DX
        MOV     CS:[NdOwner],BP
        PUSH    DS
        PUSH    CS
        POP     DS
        CALL    VADFLUSH
        POP     DS
        MOV     BX,VNT_LABEL
        MOV     CH,CS:[VntRows]
        MOV     DX,CS:[VntPos]
        XCHG    DH,DL
        JMP     SHORT NdClientOK
NdClientSet:
        PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    SI
        PUSH    DI
        PUSH    DS
        PUSH    ES
        PUSH    CS
        POP     DS
        CLD
        CALL    VADFLUSH
        CMP     BX,1
        JE      NdClientRelease
        XCHG    DH,DL
        CMP     DH,[VntRows]
        JAE     NdClientBadPos
        CMP     DL,VNT_COLS
        JAE     NdClientBadPos
        MOV     [VntPos],DX
        MOV     [OUTWRAP],0
        MOV     AX,BX
        SUB     AL,2
        CALL    VntShow
        JMP     SHORT NdClientDone
NdClientRelease:
        CALL    NdDropLease
        CALL    JFPRIDLE
        CALL    NdRestoreCursor ;Apply DOS visibility/style at the main position.
NdClientDone:
        MOV     AX,564AH
        JMP     SHORT NdClientRestore
NdClientBadPos:
        MOV     AX,5641H
NdClientRestore:
        POP     ES
        POP     DS
        POP     DI
        POP     SI
        POP     DX
        POP     CX
        POP     BX
        JMP     NdClientPop
NdClientOK:
        MOV     AX,564AH
        JMP     NdClientPop

; INT DC AX=5641h CL=F9h: DOS termination, DS=terminating PSP.
; Preserve all registers and flags. Defer cursor/label work to DOS CON;
; never draw or reenter DOS from this notification.
NdProcessExit:
        CMP     CS:[NdOwner],0
        JE      NdExitDone
        PUSH    AX
        MOV     AX,DS
        CMP     AX,CS:[NdPSP]
        JNE     NdExitPop
        CALL    NdDropLease
        MOV     CS:[NdCursorPending],1
NdExitPop:
        POP     AX
NdExitDone:
        IRET
NdDropLease:
        MOV     CS:[NdOwner],0
        MOV     CS:[NdPSP],0
        MOV     CS:[JFPDIRTY],1
        RET

NdOK:   CLC
        RET
NdFail: STC
        RET
NdMode: MOV     AL,CS:[TEXTROWS]
        JMP     VntMode
NdSplit:
        MOV     AL,ES:[BP+4]
        CALL    VntLayout
        XOR     AL,AL          ;All of VAIO's Spltscn calls select the main split.
NdSelect:
        CMP     AL,CS:[NdSystem]
        JE      NdOK
        OR      AL,AL
        JZ      NdSelectSet
        CMP     CS:[NdOwner],0
        JNE     NdFail
NdSelectSet:
        MOV     CS:[NdSystem],AL
        MOV     AL,CS:[NdOtherAttr]
        XCHG    AL,CS:[VntColor]
        MOV     CS:[NdOtherAttr],AL
        CLC
        RET
NdSoft: OR      AL,AL
        JZ      NdOK
        MOV     CS:[JFPDIRTY],1
        CALL    JFPRIDLE
        CLC
        RET
NdRestoreCursor:
        MOV     CS:[NdCursorPending],0
        MOV     AL,CS:[TEXTCURSOR]
NdCursor:
        PUSH    AX
        CALL    VntShow
        POP     AX
        MOV     AH,0F8H
        OR      AL,AL
        JZ      NdCurSet
        MOV     AH,0FAH
        TEST    AL,1
        JZ      NdCurSet
        INC     AH
NdCurSet:
        MOV     CS:[NdCurCmd+2],AH
        MOV     SI,OFFSET NdCurCmd
        JMP     VntCommand
NdAttr: MOV     AL,DL
        JMP     VntAttr
NdGetAttr:
        XOR     DX,DX
        MOV     DL,CS:[VntColor]
        JMP     SHORT NdSetDX
NdAsk:  CALL    NdPos
        XCHG    DH,DL
        CMP     DL,0FFH
        JNE     NdSetDX
        XOR     DL,DL
NdSetDX:MOV     BP,SP
        MOV     [BP+12],DX      ;Saved DX in the dispatcher frame.
        CLC
        RET
NdAddr: XCHG    DH,DL
        CMP     CS:[NdSystem],0
        JE      NdMainAddr
        MOV     DH,0FFH
NdMainAddr:
        CALL    VntOffset
        JC      NdAddrDone
        MOV     BP,SP
        MOV     [BP+14],DI      ;Saved CX.
NdAddrDone:
        RET

NdPos:  MOV     DX,CS:[VntPos]
        CMP     CS:[NdSystem],0
        JE      NdPosDone
        MOV     DH,0FFH
        MOV     DL,CS:[NdSysPos]
NdPosDone:
        RET
NdLocate:
        XCHG    DH,DL
        CMP     CS:[NdSystem],0
        JE      NdClamp
        MOV     DH,0FFH
NdClamp:CMP     DL,79
        JBE     NdClampRow
        MOV     DL,79
NdClampRow:
        CMP     DH,0FFH
        JE      NdStoreSys
        CMP     DH,CS:[VntRows]
        JB      NdStorePos
        MOV     DH,CS:[VntRows]
        DEC     DH
NdStorePos:
        JMP     VntLocate
NdStoreSys:
        MOV     CS:[NdSysPos],DL
        CLC
        RET

NdMove: CALL    NdPos
        CMP     AH,0BH
        JB      NdMoveY
        JE      NdRight
        SUB     DL,CL
        JNC     NdClamp
        XOR     DL,DL
        JMP     SHORT NdClamp
NdRight:ADD     DL,CL
        JMP     SHORT NdClamp
NdMoveY:CMP     DH,0FFH
        JE      NdIdxDone
        CMP     AH,09H
        JNE     NdDown
        SUB     DH,CL
        JNC     NdClamp
        XOR     DH,DH
        JMP     SHORT NdClamp
NdDown: ADD     DH,CL
        JMP     SHORT NdClamp

NdIndex:CALL    NdPos
        CMP     DH,0FFH
        JE      NdIdxDone
        PUSH    DX
        INC     DH
        CMP     DH,CS:[VntRows]
        JB      NdIdxMove
        CALL    VntScroll
        POP     DX
NdIdxDone:
        CLC
        RET
NdIdxMove:
        POP     AX
        JMP     NdStorePos
NdReverse:
        CALL    NdPos
        CMP     DH,0FFH
        JE      NdIdxDone
        OR      DH,DH
        JZ      NdRevScroll
        DEC     DH
        JMP     NdStorePos
NdRevScroll:
        MOV     AX,1300H
        MOV     CL,1
        JMP     SHORT NdLinesAt

; Insert/delete rows from the cursor to the bottom. Copy one disjoint
; row at a time, starting at the end that won't overwrite unread data.
NdLines:CALL    NdPos
NdLinesAt:
        CMP     DH,0FFH
        JE      NdIdxDone
        MOV     AL,CS:[VntRows]
        SUB     AL,DH
        CMP     CL,AL
        JBE     NdLnCount
        MOV     CL,AL
NdLnCount:
        OR      CL,CL
        JZ      NdIdxDone
        XOR     CH,CH
        PUSH    CX              ;Number of rows to blank.
        SUB     AL,CL
        XOR     DL,DL
        PUSH    AX              ;AH operation, AL number of rows to copy.
        CALL    VntOffset
        POP     AX
        PUSH    DI              ;Start of the affected area.
        XOR     BX,BX
        MOV     BL,AL
        MOV     AL,CL
        MOV     CL,VNT_PITCH
        PUSH    AX              ;Operation survives MUL.
        MUL     CL
        MOV     SI,DI
        POP     CX
        CMP     CH,13H
        JE      NdLnInsert
        ADD     SI,AX
        MOV     DX,VNT_PITCH
        JMP     SHORT NdLnLoop
NdLnInsert:
        ADD     DI,AX
        MOV     DX,-VNT_PITCH
        OR      BX,BX
        JZ      NdLnLoop
        MOV     AX,BX
        DEC     AX
        MOV     CL,VNT_PITCH
        MUL     CL
        ADD     SI,AX
        ADD     DI,AX
        MOV     DX,-VNT_PITCH
NdLnLoop:
        OR      BX,BX
        JZ      NdLnBlank
        PUSH    BX
        PUSH    DX
        PUSH    SI
        PUSH    DI
        MOV     CX,VNT_COLS
        CALL    VntCopy
        POP     DI
        POP     SI
        PUSH    SI
        PUSH    DI
        ADD     SI,VNT_ATTRPLANE
        ADD     DI,VNT_ATTRPLANE
        MOV     CX,VNT_COLS
        CALL    VntCopy
        POP     DI
        POP     SI
        POP     DX
        ADD     DI,DX
        ADD     SI,DX
        POP     BX
        DEC     BX
        JMP     SHORT NdLnLoop
NdLnBlank:
        POP     AX              ;Insert blanks at start; delete at copy end.
        CMP     DX,0
        JG      NdLnTail
        MOV     DI,AX
NdLnTail:
        POP     AX
        MOV     CL,VNT_COLS
        MUL     CL
        MOV     CX,AX
        JMP     VntBlank

; Screen/line erase modes: 0 suffix, 1 prefix, 2 whole.
NdErase:PUSH    AX
        CALL    NdPos
        CALL    VntOffset
        POP     AX
        JC      NdEraseDone
        MOV     SI,DI           ;Cursor offset.
        PUSH    AX
        XOR     DL,DL
        CALL    VntOffset       ;Start of cursor row.
        POP     AX
        MOV     BX,DI
        ADD     BX,VNT_PITCH    ;End of cursor row, exclusive.
        CMP     AH,17H
        JNE     NdEraseMode
        CMP     DH,0FFH
        JE      NdEraseMode
        PUSH    AX
        MOV     DI,CS:[VntOrigin]
        MOV     AL,CS:[VntRows]
        MOV     CL,VNT_PITCH
        MUL     CL
        MOV     BX,DI
        ADD     BX,AX
        POP     AX
NdEraseMode:
        CMP     AL,1
        JE      NdErasePre
        JA      NdEraseRange
        MOV     DI,SI
        JMP     SHORT NdEraseRange
NdErasePre:
        LEA     BX,[SI+2]
NdEraseRange:
        SUB     BX,DI
        SHR     BX,1
        MOV     CX,BX
        CALL    VntBlank
        CLC
NdEraseDone:
        RET

NdLiteral:
        XOR     DH,DH
        JMP     SHORT NdGlyph
NdChu:  OR      DH,DH
        JNZ     NdGlyph
        MOV     AL,DL
        JMP     SHORT NdByte
NdGlyph:MOV     AX,DX           ;ANK in AL or lead:trail in AH:AL.
        CALL    NdPos
        PUSH    DX
        OR      AH,AH
        JZ      NdAnk
        CALL    VntPair
        POP     DX
        JC      NdGlyphDone
        INC     DL
        JMP     SHORT NdAdv
NdAnk:  CALL    VntCell
        POP     DX
        JC      NdGlyphDone
NdAdv:  INC     DL              ;The CON parser handles deferred wrap.
        JMP     NdClamp
NdGlyphDone:
        RET

NdByte: CMP     AL,0DH
        JE      NdCR
        CMP     AL,0AH
        JE      NdByteLF
        CMP     AL,08H
        JE      NdBS
        CMP     AL,09H
        JE      NdTab
        CMP     AL,07H
        JE      NdBell
        XOR     DH,DH
        MOV     DL,AL
        JMP     NdGlyph
NdCR:   CALL    NdPos
        XOR     DL,DL
        JMP     NdClamp
NdByteLF:JMP    NdIndex
NdBS:   MOV     AH,0CH
        MOV     CL,1
        JMP     NdMove
NdTab:  CALL    NdPos
        ADD     DL,8
        AND     DL,0F8H
        JMP     NdClamp
NdBell: ; Channel 1 is the VA's dedicated buzzer timer. Mode 0 one-shot.
        MOV     DX,01A6H
        MOV     AL,70H
        OUT     DX,AL
        MOV     DL,0A2H
        XOR     AL,AL
        OUT     DX,AL
        MOV     AL,40H
        OUT     DX,AL
        CLC
        RET

; NUL-terminated ROM-style string, bounded for the local label callers.
NdStr:  MOV     AL,CS:[VntColor]
        PUSH    AX
        TEST    DH,80H
        JNZ     NdStrStart
        CALL    NdAttr
NdStrStart:
        MOV     CX,160
NdStrNext:
        MOV     AL,[SI]
        INC     SI
        OR      AL,AL
        JZ      NdStrDone
        CMP     AL,81H
        JB      NdStrByte
        CMP     AL,9FH
        JBE     NdStrPair
        CMP     AL,0E0H
        JB      NdStrByte
        CMP     AL,0EFH
        JA      NdStrByte
NdStrPair:
        CMP     CX,2
        JB      NdStrDone
        MOV     DL,[SI]
        OR      DL,DL
        JZ      NdStrDone
        INC     SI
        DEC     CX
        MOV     DH,AL
        PUSH    SI
        PUSH    CX
        CALL    NdGlyph
        JMP     SHORT NdStrPop
NdStrByte:
        PUSH    SI
        PUSH    CX
        CALL    NdByte
NdStrPop:
        POP     CX
        POP     SI
        LOOP    NdStrNext
NdStrDone:
        POP     AX
        JMP     VntAttr

        INCLUDE VANTEXT.INC
