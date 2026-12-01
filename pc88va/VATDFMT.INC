; SPDX-License-Identifier: MIT
; Native ID-preserving 2TD logical format. Zero and verify the whole
; medium, then initialize the FATs, root and (last) the IPL.
TDFORM: CALL    TDALLOC
        JNC     TDFA
        JMP     HREFUSE
TDFA:   CMP     [OPTSYS],0
        JE      TDFASK
        MOV     AH,19H
        INT     21H
        CMP     AL,[DRV]
        JNE     TDFSOURCE
        MOV     DX,OFFSET S_CUR
        JMP     HREFUSE
TDFSOURCE:
        ADD     AL,'A'
        MOV     CX,NSYS
        CALL    LOADSYS
        JNC     TDFASK
        JMP     HREFUSE
TDFASK: CALL    HCONFSTDIN
        JC      TDFREFUSE
        MOV     DX,OFFSET S_TDASK
        CALL    PUTS
        MOV     DL,[DRV]
        ADD     DL,'A'
        CALL    HCHAR
        MOV     DX,OFFSET S_TDYES
        CALL    PUTS
        CALL    HYES
        JC      TDFREFUSE
        MOV     AH,0DH
        INT     21H
        XOR     AL,AL
        CALL    TDCTL
        JNC     TDFSTART
        JMP     TDFFAIL
TDFREFUSE:
        JMP     HREFUSE
TDFSTART:
        ; Read both metadata tracks before issuing any write. A failure
        ; here cannot be isolated as a bad data cluster.
        MOV     AX,[TDWORK]
        MOV     [TDSEG],AX
        MOV     [TDNUM],38
        MOV     [TDLBA],0
        MOV     AL,1
        CALL    TDCTL
        JC      TDFMETAERR
        MOV     [TDLBA],38
        MOV     AL,1
        CALL    TDCTL
        JNC     TDFZERO
TDFMETAERR:
        JMP     TDFFAIL
TDFZERO:MOV     DX,OFFSET S_FMT
        CALL    PUTS
        MOV     ES,[TDWORK]
        XOR     DI,DI
        XOR     AX,AX
        MOV     CX,38*256
        REP     STOSW
        MOV     [TDLBA],0
TDFTRACK:
        MOV     [TDNUM],38
        CALL    TDWRITE
        JNC     TDFNEXT
        CALL    TDFLOCAL
        JC      TDFABORT
        MOV     CX,38
        MOV     [TDNUM],1
        MOV     [TDGOOD],0
TDFSEC: CALL    TDWRITE
        JNC     TDFGOOD
        CALL    TDFLOCAL
        JC      TDFABORT
        MOV     AX,[TDLBA]
        SUB     AX,76
        JB      TDFABORT        ;Reserved/FAT/root failure.
        CMP     AX,2270*8
        JAE     TDFTAIL         ;Tail sectors are not clusters.
        CALL    TDFBADCL
        JMP     SHORT TDFSEC1
TDFGOOD:INC     [TDGOOD]
TDFSEC1:INC     [TDLBA]
        LOOP    TDFSEC
        CMP     [TDGOOD],0      ;No good sector on the track: fail closed.
        JE      TDFABORT
        JMP     SHORT TDFMORE
TDFNEXT:ADD     [TDLBA],38
TDFMORE:CMP     [TDLBA],18240
        JB      TDFTRACK
        JMP     SHORT TDFMETA
TDFABORT:
        JMP     TDFFAIL
TDFTAIL:MOV     DX,OFFSET S_TDTAIL
        JMP     TDFERR

TDFMETA:MOV     [TDNUM],1
        MOV     [TDLBA],7       ;Publish the first FAT sector last.
TDFFAT: MOV     SI,[TDLBA]
        DEC     SI
        MOV     CL,9
        SHL     SI,CL
        ADD     SI,OFFSET TDFAT
        MOV     ES,[TDWORK]
        XOR     DI,DI
        MOV     CX,256
        REP     MOVSW
        ADD     [TDLBA],7
        CALL    TDWRITE
        JC      TDFABORT
        SUB     [TDLBA],7
        CALL    TDWRITE
        JC      TDFABORT
        DEC     [TDLBA]
        JNZ     TDFFAT
        CMP     [HASLBL],0
        JE      TDFSYS
        MOV     ES,[TDWORK]
        XOR     DI,DI
        XOR     AX,AX
        MOV     CX,256
        REP     STOSW
        CALL    ROOTLABEL
        MOV     [TDLBA],15
        CALL    TDWRITE
        JC      TDFFAIL
TDFSYS: CMP     [OPTSYS],0
        JE      TDFBOOT
        MOV     AH,0DH
        INT     21H
        CALL    TDSAVESYS
        JC      TDFERR
TDFBOOT:CALL    TDPUBLISH
        JC      TDFFAIL
        MOV     AL,3
        CALL    TDCTL
        MOV     AH,0DH
        INT     21H
        MOV     DX,OFFSET S_DONE
        CALL    PUTS
        MOV     AX,2270
        SUB     AX,[TDBADS]
        CALL    TDFSIZE
        MOV     DX,OFFSET S_TOT
        CALL    PUTS
        CMP     [OPTSYS],0
        JE      TDFDONE
        MOV     DL,[DRV]
        INC     DL
        MOV     AH,36H
        INT     21H
        CMP     AX,0FFFFH
        JE      TDFDONE
        MOV     AX,BX
        CALL    TDFSIZE
        MOV     DX,OFFSET S_AVL
        CALL    PUTS
TDFDONE:MOV     AX,4C00H
        INT     21H

TDFSIZE:MOV     BX,4096
        MUL     BX
        JMP     PUTDEC
TDFFAIL:MOV     DX,OFFSET S_TDERR
TDFERR: MOV     AL,3
        CALL    TDCTL
        PUSH    DX
        MOV     AH,0DH
        INT     21H
        POP     DX
        JMP     HREFUSE

; Only local ID/CRC failures can trigger sector isolation; never treat
; a changed disk, unavailable unit, write protection or timeout as bad FAT.
TDFLOCAL:
        CMP     AL,0F0H         ;Read-back mismatch.
        JE      TDFLOCOK
        CMP     AL,6            ;Int B9h CRC, no data, or address mark.
        JB      TDFLOCBAD
        CMP     AL,0CH
        JBE     TDFLOCOK
TDFLOCBAD:STC
        RET
TDFLOCOK:CLC
        RET

; AX = data-relative sector. Mark once, preserving the adjacent nibble.
TDFBADCL:
        PUSH    CX
        MOV     CL,3
        SHR     AX,CL
        ADD     AX,2
        MOV     BX,AX
        SHR     BX,1
        ADD     BX,AX
        MOV     DX,WORD PTR [TDFAT+BX]
        TEST    AL,1
        JNZ     TDFODD
        MOV     AX,0FFFH
        MOV     CX,0FF7H
        JMP     SHORT TDFSET
TDFODD: MOV     AX,0FFF0H
        MOV     CX,0FF70H
TDFSET: AND     DX,AX
        CMP     DX,CX
        JE      TDFSET1
        INC     [TDBADS]
        NOT     AX
        AND     WORD PTR [TDFAT+BX],AX
        OR      WORD PTR [TDFAT+BX],CX
TDFSET1:POP     CX
        RET
S_TDASK DB      'Erase the native 2TD in drive $'
S_TDYES DB      ':? Type Y and press Enter: $'
S_TDTAIL DB     '2TD format failed in the unallocated tail sectors.',13,10,'$'
TDGOOD  DB      0
TDBADS  DW      0
TDFAT   DB      0E9H,0FFH,0FFH,3581 DUP (0)
