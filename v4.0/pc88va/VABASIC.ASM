        TITLE   BASIC for the NEC PC-88VA
; SPDX-License-Identifier: MIT
; Run the machine's V3 BASIC via the system BIOS jump table. A parent
; keeps the DOS and graphics adapters alive until the child has exited.
; The child gets an ordinary PSP (including the original /87 tail) and
; can use the rest of its allocation for the interpreter.
CODE    SEGMENT WORD PUBLIC 'CODE'
        ASSUME  CS:CODE,DS:CODE
        ORG     100H
START:  CLD
        MOV     AX,5641H
        MOV     CL,0F2H
        INT     0DCH
        CMP     AX,5643H
        JNE     AREAOK
        MOV     DX,OFFSET VRAMMSG
        JMP     REPORT
AREAOK:
; A reduced BIOSAREA can put live DOS buffers in the ROM workspace.
        MOV     AX,5641H
        MOV     CL,0F1H
        INT     0DCH
        CMP     AX,4156H
        JNE     UNSAFE
        CMP     BX,1340H
        JAE     CHECKPARENT
UNSAFE: MOV     DX,OFFSET AREAMSG
        JMP     REPORT
CHECKPARENT:
; The second copy recognizes the waiting parent by its PSP, code and
; launch marker. Install only after EXEC has finished reading the disk:
; an aborted EXEC must never leave vectors pointing into a freed process.
        MOV     DX,DS:[16H]
        MOV     ES,DX
        CMP     WORD PTR ES:[MAGIC],4241H
        JNE     PARENT
        MOV     SI,OFFSET START
        MOV     DI,SI
        MOV     CX,MAGIC-START
        REPE    CMPSB
        JNE     PARENT
        CLI
        MOV     WORD PTR ES:[MAGIC],1
        XOR     AX,AX
        MOV     ES,AX
        MOV     WORD PTR ES:[87H*4],OFFSET GRAPH
        MOV     ES:[87H*4+2],DX
        MOV     WORD PTR ES:[21H*4],OFFSET DOSCALL
        MOV     ES:[21H*4+2],DX
        PUSH    DS
        POP     ES
        JMP     DWORD PTR CS:[BASIC_ENTRY]

; External system jump table, slot 10. The BIOS selects the correct ROM
; bank for the machine. Do not depend on an interpreter-internal entry.
BASIC_ENTRY DW  10*3,0F000H
MAGIC   DW      0
PARENT: MOV     AX,3587H
        INT     21H
        MOV     WORD PTR [OLD87],BX
        MOV     WORD PTR [OLD87+2],ES
        MOV     AX,3521H
        INT     21H
        MOV     WORD PTR [OLD21],BX
        MOV     WORD PTR [OLD21+2],ES
        MOV     SP,OFFSET STACKTOP
        MOV     BX,OFFSET STACKTOP+15
        MOV     CL,4
        SHR     BX,CL
        PUSH    CS
        POP     ES
        MOV     AH,4AH
        INT     21H
        JNC     SHORT ENVOK
        JMP     FAILED
ENVOK:
; DOS 4 stores the full executable path after the environment terminator
; and the word giving the number of extra strings.
        MOV     ES,DS:[2CH]
        XOR     DI,DI
        XOR     AX,AX
        MOV     CX,7FFFH
        JMP     SHORT NEXTVAR
BADENV: JMP     FAILED
NEXTVAR:REPNE   SCASB
        JCXZ    BADENV
        CMP     BYTE PTR ES:[DI],0
        JNE     NEXTVAR
        ADD     DI,3
        MOV     [PROGRAM],DI
        MOV     [PARAMS+4],DS
        MOV     [PARAMS+8],DS
        MOV     [PARAMS+12],DS
        MOV     [HEADSEG],DS
        MOV     AH,19H
        INT     21H
        MOV     DL,AL
        MOV     AH,0EH
        INT     21H
        DEC     AL
        MOV     [LASTDRV],AL
        MOV     [MAGIC],4241H
        MOV     DX,[PROGRAM]
        MOV     DS,DS:[2CH]
        PUSH    CS
        POP     ES
        MOV     BX,OFFSET PARAMS
        MOV     AX,4B00H
        INT     21H
        CLI
        PUSH    CS
        POP     DS
        PUSHF
        CMP     [MAGIC],1
        JNE     UNHOOKED
        XOR     AX,AX
        MOV     ES,AX
        MOV     SI,OFFSET OLD21
        MOV     DI,21H*4
        CLD
        MOVSW
        MOVSW
        MOV     DI,87H*4
        MOVSW
        MOVSW
UNHOOKED: POPF
        STI
        JNC     SHORT EXECOK
        JMP     FAILED
EXECOK:
        MOV     AH,4DH
        INT     21H
        MOV     AH,4CH
        INT     21H
FAILED: MOV     DX,OFFSET ERRORMSG
REPORT: MOV     AH,9
        INT     21H
        MOV     AX,4C01H
        INT     21H

; PC-Engine drive enumeration. BASIC reads the last zero-based drive
; index from a linked list. No PC-Engine device drivers are installed.
DOSCALL:PUSHF
        CMP     AH,86H
        JE      DRIVES
        POPF
        JMP     DWORD PTR CS:[OLD21]
DRIVES: POPF
        PUSH    CS
        POP     DS
        MOV     BX,OFFSET HEADPTR
        IRET
HEADPTR DW      OFFSET RECORD1
HEADSEG DW      0
RECORD1 DW      -1,-1,0,0
LASTDRV DB      1

; Only the normal 640x400 four-plane PSET operation is implemented.
; The initialization calls must not enter the absent graphics driver.
GRAPH:  CMP     AH,16H
        JNE     DONE
        CMP     DX,640
        JAE     DONE
        CMP     BX,400
        JAE     DONE
        PUSH    BX
        PUSH    CX
        PUSH    DX
        PUSH    DI
        PUSH    SI
        PUSH    ES
        MOV     SI,DX
        MOV     DX,153H
        IN      AL,DX
        PUSH    AX
        AND     AL,0E0H
        OR      AL,4
        OUT     DX,AL
        MOV     AX,80
        MUL     BX
        MOV     DI,SI
        SHR     DI,1
        SHR     DI,1
        SHR     DI,1
        ADD     DI,AX
        MOV     BX,CX
        MOV     CX,SI
        AND     CL,7
        MOV     AL,80H
        SHR     AL,CL
        MOV     AH,AL
        NOT     AH
        MOV     DX,0A000H
PLANE:  MOV     ES,DX
        AND     ES:[DI],AH
        SHR     BX,1
        JNC     NEXTPL
        OR      ES:[DI],AL
NEXTPL: ADD     DX,1000H
        CMP     DX,0E000H
        JNE     PLANE
        POP     AX
        MOV     DX,153H
        OUT     DX,AL
        POP     ES
        POP     SI
        POP     DI
        POP     DX
        POP     CX
        POP     BX
DONE:   XOR     AX,AX
        IRET

OLD21   DD      0
OLD87   DD      0
PROGRAM DW      0
PARAMS  DW      0,80H,0,5CH,0,6CH,0
VRAMMSG DB 'BASIC needs a reboot without VRAM.COM.',13,10,'$'
AREAMSG DB     'BASIC requires VA DOS with BIOSAREA=1340',13,10,'$'
ERRORMSG DB     'Cannot start BASIC',13,10,'$'
        EVEN
        DB      512 DUP (?)
STACKTOP LABEL  WORD
CODE    ENDS
        END     START
