; PC-88VA interactive prompt only. SI is the insertion point and DI
; the end of the draft, both on character boundaries. Use the cooked
; buffer for scratch until REGCOM copies the completed raw line over it.
VCFirst	EQU	OFFSET TRANGROUP:UCOMBUF+2
VCColumn EQU	COMBUF+2
VCRow	EQU	COMBUF+3
VCWidth	EQU	WORD PTR COMBUF+4
VCWrite	EQU	COMBUF+6
VCOver	EQU	COMBUF+7
VCLogical EQU	COMBUF+8
VCBias	EQU	COMBUF+9

VACursor:
	AND	[UCOMBUF+1],7FH
	MOV	AL,[UCOMBUF+1]
	XOR	AH,AH
	ADD	AX,VCFirst
	MOV	DI,AX
	MOV	AL,[DI]
	AND	AL,7FH
	MOV	[VCLogical],AL
	MOV	WORD PTR [VCWrite],0	; measure only, insert mode
	MOV	SI,DI
	CALL	VCSpan
	MOV	[VCWidth],BX
	CALL	VCOrigin
	TEST	BYTE PTR [DI],80H
	JNZ	VCLeft
VCHome:
	MOV	SI,VCFirst
	JMP	SHORT VCMove
VCEnd:
	MOV	SI,DI
	JMP	SHORT VCMove
VCLeft:
	CALL	VCPrevious
	JMP	SHORT VCMove
VCRight:
	CALL	VCNext
VCMove:
	CALL	VCPosition
VCRead:
	CALL	VCKey
	CMP	AL,1
	JE	VCHome
	CMP	AL,2
	JE	VCLeft
	CMP	AL,5
	JE	VCEnd
	CMP	AL,6
	JE	VCRight
	CMP	AL,4
	JE	VCDelete
	CMP	AL,8
	JE	VCBack
	CMP	AL,7FH
	JE	VCBack
	CMP	AL,18H
	JE	VACancel
	CMP	AL,0DH
	JE	VCSubmit
	OR	AL,AL
	JNZ	VCNonzero
	CALL	VCKey
	JMP	SHORT VCRead
VCNonzero:
	CMP	AL,1BH
	JNE	VCText
	CALL	VCKey
	CMP	AL,'D'			; DEL
	JE	VCDelete
	CMP	AL,'Q'			; F9
	JE	VCReplace
	CMP	AL,'P'			; INS, F8
	JNE	VCRead
	NOT	[VCOver]
	JMP	SHORT VCRead
VCReplace:
	MOV	[VCOver],0FFH
	JMP	SHORT VCRead

VACancel:
	CALL	VCFinish
	CALL	VCCancelMark
	XOR	CX,CX
	MOV	CL,[VCColumn]
	CALL	VCSpaces
	STC
	RET
VCSubmit:
	CALL	VCFinish
	MOV	BYTE PTR [DI],0DH
	MOV	AX,DI
	SUB	AX,VCFirst
	MOV	[UCOMBUF+1],AL
	MOV	AL,0DH
	CALL	VCOut
	CLC
	RET
VCFinish:
	MOV	SI,DI
	JMP	VCPosition

VCIgnore:
	JMP	VCRead
VCBack:
	CMP	SI,VCFirst
	JE	VCIgnore
	CALL	VCPrevious
VCDelete:
	XOR	CX,CX
	JMP	SHORT VCReplaceChar
VCText:
	CMP	AL,9
	JE	VCInsert
	CMP	AL,' '
	JB	VCIgnore
VCInsert:
	MOV	CX,1
	INVOKE	TESTKANJ
	JZ	VCReady
	PUSH	AX
	CALL	VCKey			; consume even when full
	MOV	AH,AL
	POP	BX
	MOV	AL,BL
	CMP	AH,40H
	JB	VCReject
	CMP	AH,7FH
	JE	VCReject
	CMP	AH,0FCH
	JA	VCReject
	INC	CX
VCReady:
	CMP	[VCOver],0
	JNE	VCReplaceChar
	MOV	BX,SI
	JMP	SHORT VCSplice
VCReplaceChar:
	MOV	BX,SI
	PUSH	AX
	CALL	VCNext
	POP	AX
	XCHG	BX,SI
; Replace [SI,BX) with CX bytes from AX. Check capacity before
; touching the original character even when the new width differs.
VCSplice:
	MOV	DX,DI
	SUB	DX,BX
	ADD	DX,SI
	ADD	DX,CX
	CMP	DX,VCFirst+COMBUFLEN-1
	JBE	VCFits
VCReject:
	MOV	AL,7
	CALL	VCOut
	JMP	VCRead
VCFits:
	PUSH	CX
	PUSH	SI
	MOV	CX,DI
	SUB	CX,BX
	CMP	DX,DI
	JA	VCGrow
	MOV	SI,BX
	MOV	DI,DX
	SUB	DI,CX
	JMP	SHORT VCCopy
VCGrow:
	MOV	SI,DI
	DEC	SI
	MOV	DI,DX
	DEC	DI
	STD
VCCopy:
	REP	MOVSB
	CLD
	POP	DI
	POP	CX
	JCXZ	VCDrawn
	STOSB
	DEC	CX
	JZ	VCDrawn
	MOV	AL,AH
	STOSB
VCDrawn:
	MOV	SI,DI
	MOV	DI,DX

; Repaint from the prompt, then erase any stale suffix. The last
; cell printed determines the actual row after scrolling.
	PUSH	SI
	XOR	BX,BX
	MOV	BL,[VCColumn]
	CALL	VCLocate
	MOV	SI,DI
	INC	[VCWrite]
	CALL	VCSpan
	DEC	[VCWrite]
	XCHG	BX,[VCWidth]
	MOV	CX,BX
	SUB	CX,[VCWidth]
	JA	VCClear
	MOV	BX,[VCWidth]
	JMP	SHORT VCScrolled
VCClear:
	CALL	VCSpaces
VCScrolled:
	CALL	VCOrigin
	POP	SI
	JMP	VCMove

; A trail byte can itself look like a lead. Walk from the beginning.
VCPrevious:
	MOV	BX,SI
	MOV	SI,VCFirst
VCScan:
	MOV	DX,SI
	CALL	VCNext
	CMP	SI,BX
	JB	VCScan
	MOV	SI,DX
	RET
VCNext:
	CMP	SI,DI
	JAE	VCStop
	LODSB
	INVOKE	TESTKANJ
	JZ	VCStop
	INC	SI
VCStop:
	RET

; BX is the absolute cell offset from column zero of the first row.
; Measure through SI, optionally printing. Expand tabs explicitly since
; escape sequences also advance the DOS logical column.
VCSpan:
	PUSH	SI
	PUSH	DI
	MOV	DI,SI
	MOV	SI,VCFirst
	XOR	BX,BX
	MOV	BL,[VCColumn]
	MOV	AL,[VCLogical]		; tab stops use DOS CARPOS, which
	SUB	AL,BL			; can differ from the screen column
	MOV	[VCBias],AL
VCWalk:
	CMP	SI,DI
	JAE	VCMeasured
	LODSB
	INVOKE	TESTKANJ
	JZ	VCSingle
	PUSH	AX
	CALL	VCPrewrap
	POP	AX
	CALL	VCCell
	LODSB
	JMP	SHORT VCLast
VCSingle:
	CMP	AL,9
	JNE	VCCaret
VCTab:
	MOV	AL,' '
	CALL	VCCell
	MOV	AL,BL
	ADD	AL,[VCBias]
	TEST	AL,7
	JNZ	VCTab
	JMP	SHORT VCWalk
VCCaret:
	CMP	AL,20H
	JAE	VCLast
	CMP	AL,14H
	JE	VCGraphic
	CMP	AL,15H
	JNE	VCPair
VCGraphic:
	DEC	[VCBias]		; BUFOUT echoes ^T and ^U without
	JMP	SHORT VCLast		; advancing the DOS tab position
VCPair:
	PUSH	AX
	MOV	AL,'^'
	CALL	VCCell
	POP	AX
	OR	AL,40H
VCLast:
	CALL	VCCell
	JMP	SHORT VCWalk
VCMeasured:
	POP	DI
	POP	SI
	RET
VCPrewrap:
	MOV	AX,BX
	MOV	DL,80
	DIV	DL
	CMP	AH,79
	JNE	VCStop
	INC	BX			; CON emits the padding cell
	DEC	[VCBias]		; DOS does not count it
	RET
VCCell:
	INC	BX
	CMP	[VCWrite],0
	JE	VCStop
	JMP	VCOut

; VA holds a full row at physical column 79 until more text arrives.
VCPhysical:
	MOV	AX,BX
	OR	AX,AX
	JZ	VCZero
	DEC	AX
VCZero:
	MOV	DL,80
	DIV	DL
	RET
VCAsk:
	PUSH	DS
	PUSH	ES
	PUSH	BX
	PUSH	SI
	PUSH	DI
	PUSH	BP
	PUSH	CX
	MOV	AX,5641H
	MOV	CL,0F6H
	INT	0DCH
	CMP	AX,5648H
	JE	VCAsked
	MOV	AH,26H			; Stock VA Askloc
	INT	83H
VCAsked:
	POP	CX
	CLD
	POP	BP
	POP	DI
	POP	SI
	POP	BX
	POP	ES
	POP	DS
	RET
VCOrigin:
	CALL	VCAsk
	MOV	[VCRow],DL
	CALL	VCPhysical
	SUB	[VCRow],AL
	JNC	VCOriginOK
	MOV	[VCRow],0
VCOriginOK:
	RET
VCPosition:
	CALL	VCSpan
	CMP	SI,DI
	JNE	VCInside
	CALL	VCPhysical
	CMP	AH,79
	JNE	VCLocate
	DEC	BX
	JMP	SHORT VCLocate
VCInside:
	MOV	AL,[SI]
	INVOKE	TESTKANJ
	JZ	VCLocate
	CALL	VCPrewrap
VCLocate:
	MOV	AL,1BH
	CALL	VCOut
	MOV	AL,'='
	CALL	VCOut
	MOV	AX,BX
	MOV	DL,80
	DIV	DL
	ADD	AX,2020H
	ADD	AL,[VCRow]
	PUSH	AX
	CALL	VCOut
	POP	AX
	MOV	AL,AH
	JMP	SHORT VCOut
VCSpaces:
	JCXZ	VCSpacesDone
	MOV	AL,' '
	CALL	VCOut
	LOOP	VCSpaces
VCSpacesDone:
	RET
VCKey:
	MOV	AH,8
	INT	int_command
	RET
VCOut:
	MOV	DL,AL
	MOV	AH,2
	INT	int_command
	RET

; Locate cleared CON's delayed wrap. Advance to the next row before
; drawing the cancel marker if the draft filled the last column.
VCCancelMark:
	MOV	AX,[VCWidth]
	OR	AX,AX
	JZ	VCMark
	MOV	DL,80
	DIV	DL
	OR	AH,AH
	JNZ	VCMark
	CALL	VCCrLf
VCMark:
	MOV	AL,5CH
	CALL	VCOut
VCCrLf:
	MOV	AL,0DH
	CALL	VCOut
	MOV	AL,0AH
	JMP	SHORT VCOut
