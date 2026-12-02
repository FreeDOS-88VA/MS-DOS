; SPDX-License-Identifier: MIT
; AL = zero-based DOS drive. Return AL = INT 80h unit or CF if not
; a VA 5.25-inch drive. No medium access, including on an empty unit.
FLOPID: PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    SI
        XOR     BX,BX
        MOV     BL,AL
        INC     BL
        MOV     [FDID],0
        MOV     DX,OFFSET FDID
        MOV     CX,08F5H
        MOV     AX,440DH
        INT     21H
        JC      FDIDEND
        MOV     AX,[FDID]
        AND     AL,0FEH
        CMP     AX,0D680H
        JNE     FDIDBAD
        MOV     AL,BYTE PTR [FDID]
        AND     AL,1
        JMP     SHORT FDIDEND
FDIDBAD:STC
FDIDEND:POP     SI
        POP     DX
        POP     CX
        POP     BX
        RET
FDID    DW      0
