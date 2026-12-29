        TITLE   VA98 for the NEC PC-88VA
; SPDX-License-Identifier: MIT
; Supply the PC-98 640 KB memory switch value for one DOS EXEC.

CODE    SEGMENT BYTE PUBLIC 'CODE'
        ASSUME  CS:CODE,DS:CODE
        ORG     100H
START:  CLD
        XOR     CX,CX
        MOV     CL,BYTE PTR DS:[80H]
        MOV     SI,81H
        JCXZ    USAGE
LEAD:   LODSB
        CMP     AL,' '
        JE      BLANK
        CMP     AL,9
        JNE     FOUND
BLANK:  LOOP    LEAD
        JMP     SHORT USAGE
FOUND:  DEC     SI
        MOV     [CHILD],SI
SCAN:   LODSB
        CMP     AL,' '
        JE      TRAIL
        CMP     AL,9
        JE      TRAIL
        LOOP    SCAN
        MOV     BYTE PTR [SI],0
        JMP     SHORT PARSED
TRAIL:  MOV     BYTE PTR [SI-1],0
        DEC     CX
        JZ      PARSED
        LODSB
        CMP     AL,' '
        JE      TRAIL
        CMP     AL,9
        JE      TRAIL
USAGE:  MOV     AL,1
        JMP     SHORT HELP
PARSED: MOV     SI,[CHILD]
        CMP     BYTE PTR [SI],'/'
        JNE     CHECKMEM
        CMP     WORD PTR [SI+1],'?'
        JNE     USAGE
        XOR     AL,AL
HELP:   MOV     DX,OFFSET HELPMSG
        JMP     REPORT

; VAIO probes installed conventional RAM at boot. Follow the DOS MCB
; chain to its end, since free space alone cannot tell us that size.
CHECKMEM:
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
SHRINK: MOV     SP,OFFSET STKTOP
        PUSH    CS
        POP     ES
        MOV     BX,OFFSET STKTOP+15
        MOV     CL,4
        SHR     BX,CL
        MOV     AH,4AH
        INT     21H
        JC      EXECERR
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
        JMP     SHORT FAILURE

SETSW:  MOV     AX,0A000H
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
        MOV     DX,153H
        MOV     AL,[OLDMAP]
        OUT     DX,AL
        MOV     AX,0A000H
        MOV     ES,AX
        MOV     AL,[OLDSW]
        MOV     ES:[3FEAH],AL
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

CHILD   DW      0
OLDMAP  DB      0
OLDSW   DB      0
PARAMS  DW      0               ;Inherit environment.
        DW      OFFSET EMPTY
TAILSEG DW      0
        DW      OFFSET BLANKFCB
FCB1SEG DW      0
        DW      OFFSET BLANKFCB
FCB2SEG DW      0
BLANKFCB DB     0,11 DUP (' ')
EMPTY   DB      0,13,126 DUP (0)
HELPMSG DB      'Usage: VA98 program.COM (one filename, no arguments)',13,10,'$'
MEMMSG  DB      'VA98 requires 640 KB of conventional memory.',13,10,'$'
MAPMSG  DB      'VA98 requires the normal text memory mapping.',13,10,'$'
EXECMSG DB      'VA98 could not run the program.',13,10,'$'
        DB      512 DUP (?)
STKTOP  LABEL   BYTE
CODE    ENDS
        END     START
