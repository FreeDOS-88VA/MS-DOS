; Boot-only 2TD enumeration. SENSE checks the ROM's configured unit;
; status ports distinguish populated controllers from open bus in vaeg.
; Recognize only the BD0[,BD1] topology (two separate controllers).
TDDISCOVER:
        MOV     DX,1E0H
        IN      AL,DX
        OR      AL,AL
        JNZ     TDDONE

        ; VA2/VA3 text aperture probe, as in VAMENU's MODEL routine
        ; (BNN Technical Manual 3.3 and 4.2.1). Restore mapping and RAM.
        PUSH    ES
        PUSHF
        CLI
        MOV     DX,153H
        IN      AL,DX
        MOV     CL,AL
        AND     AL,0F0H
        OR      AL,1
        OUT     DX,AL
        MOV     AX,0D000H
        MOV     ES,AX
        MOV     BX,0FFFEH
        MOV     DI,ES:[BX]
        MOV     WORD PTR ES:[BX],0A55AH
        MOV     AX,ES:[BX]
        MOV     WORD PTR ES:[BX],05AA5H
        MOV     BX,ES:[BX]
        MOV     WORD PTR ES:[0FFFEH],DI
        MOV     CH,AL
        MOV     AL,CL
        OUT     DX,AL
        MOV     AL,CH
        POPF
        POP     ES
        CMP     AX,0A55AH
        JNE     TDDONE
        CMP     BX,05AA5H
        JNE     TDDONE

        XOR     BX,BX
TDPROBE:MOV     AX,0600H
        CALL    TDROM
        JNC     TDPRESENT
        CMP     AH,4            ;Attached, but empty.
        JNE     TDDONE
TDPRESENT:
        INC     [TDUNITS]
        OR      BH,BH
        JNZ     TDDONE
        MOV     DX,1F0H
        IN      AL,DX
        OR      AL,AL
        JNZ     TDDONE
        INC     BH
        JMP     SHORT TDPROBE
TDDONE: RET

TDLINK: MOV     AL,[TDUNITS]
        OR      AL,AL
        JZ      TDLRET
        MOV     [TDDEVN],AL
        MOV     BX,OFFSET TDDEV
        CMP     [TDBOOT],0
        JE      TDLSPLICE
        MOV     [TDDEVN],1
        MOV     WORD PTR [TIMDEV],OFFSET TDDEV
        MOV     WORD PTR [TDDEV],OFFSET DSKDEV
        MOV     WORD PTR [TDDEV+2],CS
        CMP     AL,2
        JB      TDLRET
        MOV     BX,OFFSET TDDEV1
TDLSPLICE:
        MOV     AX,WORD PTR [DSKDEV]
        MOV     [BX],AX
        MOV     AX,WORD PTR [DSKDEV+2]
        MOV     [BX+2],AX
        MOV     WORD PTR [DSKDEV],BX
        MOV     WORD PTR [DSKDEV+2],CS
TDLRET: RET

TDBOOT  DB      0
