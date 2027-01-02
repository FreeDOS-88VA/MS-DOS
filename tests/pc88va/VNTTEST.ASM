; Disposable emulator-only M23 probe. Does not return to firmware/DOS.
TEXT SEGMENT BYTE PUBLIC 'CODE'
        ASSUME CS:TEXT,DS:TEXT
        ORG     100H
Start:
        JMP     Probe
        INCLUDE VANTEXT.INC

Require MACRO ok
        LOCAL Passed
        ok      Passed
        JMP     Failed
Passed:
ENDM

Probe:
        CLD
        ; Only use GVRAM if DOS gives this COM the full range A000-DFFF.
        MOV     AX,CS
        CMP     AX,9000H
        Require JB
        CMP     WORD PTR DS:[2],0E000H
        Require JE
        MOV     DX,0153H
        IN      AL,DX
        MOV     SavedBank,AL
        AND     AL,0FH
        CMP     AL,4
        Require JE
        MOV     AX,0A000H
FillPlane:
        MOV     ES,AX
        XOR     DI,DI
        MOV     CX,8000H
        REP     STOSW
        ADD     AX,1000H
        CMP     AX,0E000H
        JB      FillPlane

        XOR     AX,AX
        MOV     ES,AX
        PUSHF
        CLI
        MOV     WORD PTR ES:[83H*4],OFFSET Poison83
        MOV     WORD PTR ES:[83H*4+2],CS
        POPF
        INT     83H             ;Positive control: the poison vector works.
        CMP     PoisonCalls,1
        Require JE
        MOV     PoisonCalls,0
        MOV     AL,20H
        CALL    TraceTag

        CALL    VntInit
        Require JNC
        MOV     AL,54H
        CALL    VntAttr
        MOV     DX,0FF00H
        MOV     AX,'L'
        CALL    VntCell
        Require JNC
        MOV     DX,0FF01H
        MOV     AX,82A0H        ;あ
        CALL    VntPair
        Require JNC

        ; Reject invalid positions, out-of-row erase and bad Shift-JIS.
        MOV     DX,1900H
        CALL    VntLocate
        Require JC
        MOV     DX,184FH
        MOV     AX,82A0H
        CALL    VntPair
        Require JC
        MOV     DX,1800H
        MOV     AX,827FH
        CALL    VntPair
        Require JC
        MOV     DX,184FH
        MOV     CX,2
        CALL    VntErase
        Require JC

        ; Erase a label cell: the final dump must show a default-color space.
        MOV     DX,0FF17H
        MOV     AX,'X'
        CALL    VntCell
        Require JNC
        MOV     AL,70H
        CALL    VntAttr
        MOV     DX,0FF17H
        MOV     CX,1
        CALL    VntErase
        Require JNC
        PUSHF
        POP     BX
        AND     BX,0600H
        CMP     BX,0200H
        Require JE

        ; Main clear homes the cursor and leaves the label intact.
        MOV     DX,173BH
        CALL    VntLocate
        Require JNC
        CALL    VntClear
        CALL    VntGetPos
        OR      DX,DX
        Require JZ

        ; Bank window preserves disabled IF, set DF, ES and the full 153h.
        MOV     AL,54H
        CALL    VntAttr
        CLI
        STD
        MOV     DX,0FF03H
        MOV     AX,'F'
        CALL    VntCell
        PUSHF
        POP     BX
        CLD
        STI
        AND     BX,0601H
        CMP     BX,0400H
        Require JE
        MOV     AX,ES
        OR      AX,AX
        Require JZ
        CALL    CheckBank
        Require JNC

NextLine:
        MOV     AX,LineNo
        AND     AL,7
        INC     AL
        MOV     CL,4
        SHL     AL,CL
        CALL    VntAttr
        MOV     DX,1800H
        MOV     AX,'L'
        CALL    VntCell
        Require JNC
        MOV     DX,1801H
        MOV     AX,LineNo
        MOV     CL,8
        SHR     AX,CL
        CALL    HexCell
        MOV     DX,1802H
        MOV     AX,LineNo
        MOV     CL,4
        SHR     AX,CL
        CALL    HexCell
        MOV     DX,1803H
        MOV     AX,LineNo
        CALL    HexCell
        MOV     DX,1804H
        MOV     AX,82A0H        ;あ: even JIS row
        CALL    VntPair
        Require JNC
        MOV     DX,1806H
        MOV     AX,889FH        ;亜
        CALL    VntPair
        Require JNC
        MOV     DX,1808H
        MOV     AX,0E040H       ;漾: high lead, odd JIS row
        CALL    VntPair
        Require JNC
        MOV     DX,184FH
        MOV     AX,'R'
        CALL    VntCell
        Require JNC
        CALL    VntScroll
        INC     LineNo
        CMP     LineNo,357      ;Two compactions; some compacted rows still visible.
        JAE     LinesDone
        JMP     NextLine

LinesDone:
        MOV     DX,180BH
        CALL    VntLocate
        JC      Failed
        XOR     AL,AL
        CALL    VntShow
        MOV     AL,1
        CALL    VntShow
        CALL    VntGetPos
        CMP     DX,180BH
        JNE     Failed
        CALL    CheckBank
        JC      Failed
        CMP     PoisonCalls,0
        JNE     Failed
        MOV     AX,0A000H
ScanPlane:
        MOV     ES,AX
        XOR     DI,DI
        MOV     CX,8000H
        REPE    SCASW
        JNE     Failed
        ADD     AX,1000H
        CMP     AX,0E000H
        JB      ScanPlane

        ; Completion is recorded out of the scrolling area, after all checks.
        MOV     AL,64H
        CALL    VntAttr
        MOV     DX,0FF4FH
        MOV     AX,'!'
        CALL    VntCell
        JC      Failed
        CLI
        CMP     PoisonCalls,0
        JNE     Failed
        MOV     AL,0A0H
        CALL    TraceTag
Failed:
        CLI
StopProbe:
        JMP     SHORT StopProbe ;Keep debug frame capture running with IF=0.

HexCell:
        AND     AX,0FH
        ADD     AL,'0'
        CMP     AL,'9'
        JBE     HexStore
        ADD     AL,'A'-'9'-1
HexStore:
        CALL    VntCell
        JC      Failed
        RET

CheckBank:
        MOV     DX,0153H
        IN      AL,DX
        CMP     AL,SavedBank
        JE      BankOK
        STC
BankOK: RET

TraceTag:
        MOV     DX,0153H
        OR      AL,SavedBank
        OUT     DX,AL
        RET

Poison83:
        INC     CS:[PoisonCalls]
        IRET

SavedBank       DB      0
PoisonCalls     DW      0
LineNo          DW      0
TEXT ENDS
        END Start
