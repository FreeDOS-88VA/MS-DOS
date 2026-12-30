        TITLE VRAM - PC-88VA conventional memory extension
; SPDX-License-Identifier: MIT
CODE    SEGMENT WORD PUBLIC 'CODE'
        ASSUME CS:CODE,DS:CODE
        ORG 100H
ENTRY:  JMP START
; INT 8Fh graphics operations would overwrite the arena. This is a
; dedicated text-only boot until reset, so reject all graphics requests.
NOGRAPH:MOV AX,0FFFFH
        IRET
; The VA2 ROM can switch out GVRAM in vertical retrace, even
; between DOS calls. A stack starting at 9000h can cross A0000h.
; Save the high SS:SP with IF clear. Nested interrupts already have
; a low stack and tail-chain without touching the saved pair.
OLDSS   DW 0
OLDSP   DW 0
ARGAX   DW 0
        IRP N,<08,09,0A,83>
OLD&N   DD 0
TRAP&N: PUSHF
        PUSH AX
        MOV AX,SS
        CMP AX,9000H
        JAE HIGH&N
        POP AX
        POPF
        JMP DWORD PTR CS:[OLD&N]
HIGH&N: POP AX
        POPF
        MOV CS:[OLDSS],SS
        MOV CS:[OLDSP],SP
        MOV CS:[ARGAX],AX
        MOV AX,CS
        MOV SS,AX
        MOV SP,OFFSET RESEND
        MOV AX,CS:[ARGAX]
        PUSHF
        CALL DWORD PTR CS:[OLD&N]
        CLI
        MOV SS,CS:[OLDSS]
        MOV SP,CS:[OLDSP]
        IF N&H EQ 83H
        ; Only text BIOS calls return carry. Hardware IRQs must
        ; preserve the interrupted program's flags exactly.
        PUSH BP
        MOV BP,SP
        JC CARRY83
        AND WORD PTR [BP+6],0FFFEH
        JMP SHORT END83
CARRY83:OR WORD PTR [BP+6],1
END83:  POP BP
        ENDIF
        IRET
        ENDM
        EVEN
        DW 512 DUP (0)
RESEND  LABEL BYTE
FLAGPTR DD 0
START:  CLD
        MOV AX,5641H
        MOV CL,0F2H
        INT 0DCH
        CMP AX,5643H
        JNE CHECKABI
        JMP ALREADY
CHECKABI:
        CMP AX,5642H
        JNE BADABI
        MOV AX,CS
        CMP AX,9000H
        JB CHECKVA98
BADABI: JMP BAD
CHECKVA98:
        MOV WORD PTR [FLAGPTR],BX
        MOV WORD PTR [FLAGPTR+2],DX
        ; VA98's INT 18h hook owns a different use of this window.
        MOV AX,3518H
        INT 21H
        CMP BYTE PTR ES:[BX],0EBH
        JNE FREEENV
        CMP WORD PTR ES:[BX+2],4156H
        JNE FREEENV
        CMP WORD PTR ES:[BX+4],3839H
        JNE FREEENV
        CMP WORD PTR ES:[BX+6],4351H
        JNE FREEENV
        MOV DX,OFFSET VA98MSG
        JMP REPORT
FREEENV:
        MOV AX,DS:[2CH]
        OR AX,AX
        JZ ARENA
        MOV ES,AX
        MOV AH,49H
        INT 21H
        JC BAD
        MOV WORD PTR DS:[2CH],0
ARENA:  MOV AH,52H
        INT 21H
        MOV AX,ES:[BX-2]
NEXT:   CMP AX,0A000H
        JAE BAD
        MOV ES,AX
        MOV BX,AX
        ADD AX,ES:[3]
        JC BAD
        INC AX
        CMP AX,BX
        JBE BAD
        CMP BYTE PTR ES:[0],'M'
        JE NEXT
        CMP BYTE PTR ES:[0],'Z'
        JNE BAD
        CMP AX,0A000H
        JNE BAD
        MOV DX,153H
        IN AL,DX
        MOV AH,AL
        AND AL,1FH
        CMP AL,1
        JE EXTEND
BAD:    MOV DX,OFFSET ERRORMSG
REPORT: MOV AH,9
        INT 21H
        MOV AX,4C01H
        INT 21H
ALREADY:MOV SI,OFFSET ACTIVE
        MOV DX,8000H
        MOV AH,02H
        INT 83H
        MOV AX,4C00H
        INT 21H
; BX is the final MCB. Test all planes together before publishing
; anything. Do not run DOS with a half-linked arena or a live hook.
EXTEND: PUSH BX
        PUSH AX
        CLI
        MOV AL,AH
        XOR AL,5
        OUT DX,AL
        STI
        MOV BP,05555H
PASS1:  MOV BX,0A000H
FILL:   MOV ES,BX
        MOV AX,BX
        XOR AX,BP
        XOR DI,DI
        MOV CX,8000H
        REP STOSW
        ADD BX,1000H
        CMP BX,0E000H
        JB FILL
        MOV BX,0A000H
VERIFY: MOV ES,BX
        MOV AX,BX
        XOR AX,BP
        XOR DI,DI
        MOV CX,8000H
        REPE SCASW
        JE VERIFIED
        JMP FAILED
VERIFIED:
        ADD BX,1000H
        CMP BX,0E000H
        JB VERIFY
        NOT BP
        CMP BP,0AAAAH
        JE PASS1
        POP AX
        POP BX
        ; A COM can own the final MCB. Append a free block without
        ; resizing that owner. DOS coalesces it on the next allocation.
        CLI
        MOV AX,0A000H
        MOV ES,AX
        XOR DI,DI
        XOR AX,AX
        MOV CX,8
        REP STOSW
        MOV BYTE PTR ES:[0],'Z'
        MOV WORD PTR ES:[3],3FFFH
        MOV ES,BX
        MOV BYTE PTR ES:[0],'M'
        LES DI,[FLAGPTR]
        MOV BYTE PTR ES:[DI],1
        MOV ES,AX
        IRP N,<08,09,0A,83>
        MOV AX,ES:[N&H*4]
        MOV WORD PTR [OLD&N],AX
        MOV AX,ES:[N&H*4+2]
        MOV WORD PTR [OLD&N+2],AX
        MOV WORD PTR ES:[N&H*4],OFFSET TRAP&N
        MOV WORD PTR ES:[N&H*4+2],CS
        ENDM
        MOV WORD PTR ES:[8FH*4],OFFSET NOGRAPH
        MOV WORD PTR ES:[8FH*4+2],CS
        STI
        ; Use the BIOS directly here. DOS console output could take
        ; Ctrl-Break and free our PSP before function 31h.
        MOV SI,OFFSET ACTIVE
        MOV DX,8000H
        MOV AH,02H
        INT 83H
        MOV DX,OFFSET RESEND+15
        MOV CL,4
        SHR DX,CL
        MOV AX,3100H
        INT 21H
FAILED: POP AX
        POP BX
        MOV AL,AH
        OUT DX,AL
        JMP BAD
ERRORMSG DB 'VRAM needs PC-88VA, 640 KB and text mode.',13,10,'$'
VA98MSG DB 'Unload VA98 with VA98 /U before running VRAM.',13,10,'$'
ACTIVE DB 'VRAM active: 640 + 256 = 896 KB.',13,10,0
CODE ENDS
        END ENTRY
