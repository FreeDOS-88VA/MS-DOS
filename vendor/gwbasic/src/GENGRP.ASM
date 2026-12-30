; [ This translation created 10-Feb-83 by Version 4.3 ]

	.RADIX  8		; To be safe

CSEG	SEGMENT PUBLIC 'CODESG' 
	ASSUME  CS:CSEG

INCLUDE	OEM.H

	TITLE   GENGRP  GENERALIZED GRAPHICS    /WHG

	.RADIX	10

CLIPPL=0
WINDOW=0
VIEW=0
TILE=0
HAL=0
PC8A=0
MODEL3=0
TSHIBA=0
ALPCPM=0
HALL4=0
	CLIPPL=PC8A OR TRSER2 OR MODEL3
	WINDOW=PC8A
	VIEW=PC8A OR TRSER2 OR MODEL3
	LINEST=0		;LINE STYLE SWITCH
	LINEST=PC8A OR TRSER2 OR MODEL3
;
;       SYSTEM DEPENDENT SWITCHES:
;

COMMENT	*

THESE ARE THE GENERAL GRAPHICS ROUTINES THAT ASSUME THE "MACHINE
INDEPENDENT" GRAPHICS INTERFACE. THEY DEAL WITHIN A  16-BIT
GRAPHICS COORDINATE SYSTEM FOR BOTH X AND Y. ATTRIBUTES RANGE FROM
0 TO 255.

*
;
; THESE ARE THE RAM LOCATIONS REQUIRED TO SUPPORT THIS PACKAGE
; NOTE THAT ALL OF THESE ARE LOCAL TO THIS CODE EXCEPT
; FORCLR AND BAKCLR WHICH NEED TO BE SET UP BY THE MACHINE DEPENDENT
; CODE EITHER AS CONSTANTS OR THROUGH A COLOR TYPE COMMAND
; NOTE THAT MAXUPD AND MINUPD ARE 3 BYTE CELLS WITH A JMP IN THE
; FIRST BYTE TO BE SET UP BY GRFINI OR INITIALIZED AT STARTUP
;
				;In GW versions, GETFBC is the OEM interface
	EXTRN	GETFBC:NEAR	;for FORCLR and BAKCLR (OEM vars)
	EXTRN	PIXSIZ:NEAR	;Get bits/pixel (0=no graphics available)
DSEG	SEGMENT PUBLIC 'DATASG'
	ASSUME DS:DSEG
	extrn ViewActive:byte,WindowActive:byte
WorldPos dw 4 dup (0)            ; Current world X and Y, two MBF singles.
Origin  dd 2 dup (0)            ; World coordinate at pixel zero on each axis.
Span    dd 2 dup (0)            ; Signed world span, negative for Cartesian Y.
UnitsPerPixel dd 2 dup (0)
ScaleBy dd 2 dup (0)            ; Pixels per world unit.
        EXTRN GXPOS:WORD,GYPOS:WORD
DSEG	ENDS
DSEG	SEGMENT PUBLIC 'DATASG'
	EXTRN	GRPACX:WORD,GRPACY:WORD
DSEG	ENDS
DSEG	SEGMENT PUBLIC 'DATASG'
	EXTRN	MAXDEL:WORD,MINDEL:WORD,MINUPD:WORD,MAXUPD:WORD
DSEG	ENDS
DSEG	SEGMENT PUBLIC 'DATASG'
	EXTRN	ATRBYT:WORD	;External form of the current attribute
DSEG	ENDS
				; used by PAINT for default
;
; THESE ARE THE ROUTINES CALLED INSIDE THE BASIC INTERPRETER
; AND THE SYNTAX TOKEN DEFINITIONS REFERENCED
;
	EXTRN	GETIN2:NEAR,GETBYT:NEAR,CHRGTR:NEAR,$STEP:NEAR,FCERR:NEAR
	EXTRN	CHRGT2:NEAR
	EXTRN	MINUTK:NEAR
	EXTRN	SYNCHR:NEAR
;
	PUBLIC	HLFDE,SCAND,ATRSCN,SCAN1,DOGRPH,XCHGX,XCHGY,XDELT,YDELT
; THESE ARE THE ENTRY POINTS INTO THE MACHINE DEPENDENT GRAPHICS
; ROUTINES. THEY FOLLOW STANDARD CONVENTIONS TO AVOID MODIFICATIONS
; TO CODE IN THIS PACKAGE FOR SPECIFIC IMPLEMENTATIONS
;
	EXTRN	SCALXY:NEAR,MAPXYC:NEAR,UPC:NEAR,DOWNC:NEAR,LEFTC:NEAR
	EXTRN	RIGHTC:NEAR
	EXTRN	READC:NEAR,SETATR:NEAR,NSETCX:NEAR
	EXTRN	FETCHC:NEAR,STOREC:NEAR,SETC:NEAR

	PAGE	
	SUBTTL  SCAN A COORDINATE - SCAN1 AND SCAND

;
; ALLOW A COORDINATE OF THE FORM (X,Y) OR STEP(X,Y)
; THE LATTER IS RELATIVE TO THE GRAPHICS AC.
; THE GRAPHICS AC IS UPDATED WITH THE NEW VALUE
; RESULT IS RETURNED WITH [B,C]=X AND [D,E]=Y
; CALL SCAN1 TO GET FIRST IN A SET OF TWO PAIRS SINCE IT ALLOWS
; A NULL ARGUMENT TO IMPLY THE CURRENT AC VALUE AND
; IT WILL SKIP A "@" IF ONE IS PRESENT
;
SCAN1:	MOV	AL,BYTE PTR [BX]	;GET THE CURRENT CHARACTER
	CMP	AL,LOW "@"	;ALLOW MEANINGLESS "@"
	JNZ	SHORT ??L000
	CALL	CHRGTR		;BY SKIPPING OVER IT
??L000:
	MOV	CX,0		;ASSUME NO COODINATES AT ALL (-SECOND)
	MOV	DH,CH
	MOV	DL,CL
	CMP	AL,LOW OFFSET MINUTK	;SEE IF ITS SAME AS PREVIOUS
	JNZ SHORT SCAND
        JMP SCANN	;USE GRAPHICS ACCUMULATOR
;
; THE STANDARD ENTRY POINT
;
SCAND:  cmp WindowActive,0
        jne WindowCoord
        MOV	AL,BYTE PTR [BX]	;GET THE CURRENT CHARACTER
	CMP	AL,LOW OFFSET $STEP	;IS IT RELATIVE?
	PUSHF			;REMEMBER
	JNZ	SHORT ??L001
	CALL	CHRGTR		;SKIP OVER $STEP TOKEN
??L001:
	CALL	SYNCHR
	DB	OFFSET "("	;SKIP OVER OPEN PAREN
	CALL	GETIN2		;SCAN X INTO [D,E]
ScanY: PUSH	DX		;SAVE WHILE SCANNING Y
	CALL	SYNCHR
	DB	OFFSET 44D	;SCAN COMMA
	CALL	GETIN2		;GET Y INTO [D,E]
	CALL	SYNCHR
	DB	OFFSET ")"
	POP	CX		;GET BACK X INTO [B,C]
	POPF			;RECALL IF RELATIVE OR NOT
        jmp SCANN
; With a WINDOW, keep the exact BASIC cursor for STEP and POINT(2/3).
; Physical pixel rounding happens only after the logical addition.
WindowCoord:
        xor ax,ax
        cmp byte ptr [bx],low offset $STEP
        jne WorldOpen
        call CHRGTR
        mov ax,1
WorldOpen:
        push ax
        call SYNCHR
        db '('
        call FRMEVL
WorldFirst:
        pop ax
        push ax
        xor di,di
        call MapOperand
        push cx                 ; Save logical X and pixel X until Y succeeds.
        push ax
        push dx
        call SYNCHR
        db ','
        call FRMEVL
        mov bp,sp
        mov ax,[bp+6]           ; Absolute/STEP flag below X.
        mov di,4
        call MapOperand
        push dx
        push ax
        push cx
        call SYNCHR
        db ')'
        pop cx
        pop ax
        mov WorldPos+4,ax
        mov WorldPos+6,cx
        pop dx
        pop cx
        pop WorldPos
        pop WorldPos+2
        add sp,2
        mov DrawFraction,8080h
        mov GRPACX,cx
        mov GXPOS,cx
        mov GRPACY,dx
        mov GYPOS,dx
        ret

MapOperand:
        extrn FRMEVL:near,FRCSNG:near,GW_FADD:near,MOVMF:near
        push bx
        push di
        push ax
        call FRCSNG
        pop ax
        pop di
        test ax,ax
        jz AbsoluteWorld
        mov cx,WorldPos[di+2]
        mov dx,WorldPos[di]
        push di
        call GW_FADD
        pop di
AbsoluteWorld:
        extrn MOVRF:near
        call MOVRF
        push cx
        push dx
        call WorldPixel
        mov dx,bx
        pop ax
        pop cx
        pop bx
        ret

PointAbsY:
        or al,1
        pushf
        jmp ScanY
SCANN:  PUSH	BX		;SAVE TEXT POINTER
	MOV	BX,GRPACX	;GET OLD POSITION
	JZ	SHORT SCXREL	;IF ZERO,RELATIVE SO USE OLD BASE
	MOV	BX,0		;IN ABSOLUTE CASE, JUST Y USE ARGEUMENT
SCXREL:	LAHF
	ADD	BX,CX		;ADD NEW VALUE
	RCR	SI,1
	SAHF
	RCL	SI,1
        mov DrawFraction,8080h
	MOV	GRPACX,BX	;UPDATE GRAPHICS ACCUMLATOR
	MOV	GXPOS,BX	;STORE SECOND COORDINTE FOR CALLER
	MOV	CX,BX		;RETURN X IN BC
	MOV	BX,GRPACY	;GET OLDY POSITION
	JZ	SHORT SCYREL	;IF ZERO, RELATIVE SO USE OLD BASE
	MOV	BX,0		;ABSOLUTE SO OFFSET BY 0
SCYREL:	ADD	BX,DX
	MOV	GRPACY,BX	;UPDATE Y PART OF ACCUMULATOR
	MOV	GYPOS,BX	;STORE Y FOR CALLER
	XCHG	BX,DX		;RETURN Y IN [D,E]
	POP	BX		;GET BACK THE TEXT POINTER
	RET	
	PAGE	
	SUBTTL  PSET,PRESET,POINT
;
; THESE ARE THE STATEMENT AND FUNCTION ENTRY POINTS DEFINED BY THIS
; PACKAGE. THE APPROPRIATE ENTRIES MUST BE SELECTED IN THE
; RESERVED WORD TABLES TO GET BASIC TO DISPATCH TO THESE ROUTINES
;
	PUBLIC	PSET,PRESET,POINT

;
; PSET (X,Y)[,ATTRIBUTE] DEFAULT ATTRIBUTE TO FORCLR
; PRESET (X,Y)[,ATTRIBUTE] DEFAULT ATTIBUTE TO BAKCLR
;
PRESET:	PUSH	BX		;Push text pointer
	STC			;Flag to get graphics colors
	CALL	GETFBC		;Get forground/background colors
	MOV	AL,BL		;Get background color
	JMP	PPRSET

PSET:	PUSH	BX		;Push text pointer
	STC			;Flag to get graphics colors
	CALL	GETFBC		;Get forground/background colors
PPRSET:	POP	BX		;Retrieve text pointer
PSETC:	PUSH	AX		;SAVE DEFAULT ATTRIBUTE
	CALL	SCAND		;SCAN A SINGLE COORDINATE
	POP	AX		;GET BACK DEFAULT ATTRIBUTE
	CALL	ATRENT		;SCAN POSSIBLE ATTRIBUTE
	PUSH	BX		;SAVE TEXT POINTER
	CALL	SCALXY		;SCALE INTO BOUNDS
	JAE	SHORT PSTNOT	;NO PSET IF NOT IN BOUNDS
	CALL	MAPXYC		;MAP INTO A "C"
	CALL	SETC		;ACTUALLY DO THE SET
PSTNOT:	POP	BX
	RET	

;
; POINT (X,Y) RETURNS THE ATTRIBUTE STORED AT THAT POINT
; IT RETURNS -1 IF THE POINT IS OUT OF BOUNDS
;
POINT:
        push DrawFraction
        push WorldPos
        push WorldPos+2
        push WorldPos+4
        push WorldPos+6
	CALL	CHRGTR		;POINT IS RECOGNIZED IN EVAL
				;SO NEED TO SKIP ONE MORE CHAR
	PUSH	BX		;Save the text pointer.
	CALL	FETCHC		;Preserve the graphics cursor, GXPOS,
	POP	DX		;and GYPOS across the POINT function
	PUSH	BX		;so cases like
	PUSH	AX		;LINE (x1,y1)-(x2,y2),POINT(x3,y3) will
	MOV	BX,GYPOS	;work correctly.
	PUSH	BX
	MOV	BX,GXPOS
	PUSH	BX
	MOV	BX,GRPACY
	PUSH	BX
	MOV	BX,GRPACX
	PUSH	BX
	XCHG	BX,DX		;Put the text pointer back in HL.
	cmp byte ptr [bx],'('
        jne PointStep
        call CHRGTR
        call FRMEVL
        cmp byte ptr [bx],')'
        jne PointPair
        extrn INTFR2:near
        call INTFR2
        cmp dx,3
        jbe PointSelector
        jmp FCERR
PointSelector:
        push dx
        call CHRGTR
        pop dx
        push bx
        cmp WindowActive,0
        je PhysicalPoint
        cmp dl,2
        jb PhysicalPoint
        mov bx,offset WorldPos
        cmp dl,2
        je LogicalPoint
        add bx,4
LogicalPoint:
        extrn MOVFM:near,VALSNG:near
        call MOVFM
        call VALSNG
        jmp short PointRestore
PhysicalPoint:
        mov bx,GRPACX
        test dl,1
        jz PNTNOT
        mov bx,GRPACY
        jmp short PNTNOT
PointPair:
        ; SCAND saves ZF for absolute versus STEP coordinates before parsing Y.
        cmp WindowActive,0
        je IntegerPair
        xor ax,ax
        call PointWorldPair
        jmp short ReadPoint
PointWorldPair:
        push ax
        jmp WorldFirst
IntegerPair:
        call INTFR2
        call PointAbsY
        jmp short ReadPoint
PointStep: call SCAND
ReadPoint:
	PUSH	BX		;SAVE THE TEXT POINTER
	CALL	SCALXY		;SCALE THE POINT
	MOV	BX,OFFSET 0-1	;ASSUME ILLEGAL POINT
	JAE	SHORT PNTNOT	;NOT LEGAL - RETURN -1
	CALL	MAPXYC
	CALL	READC		;READ OUT THE ATTRIBUTE
	MOV	BL,AL
	MOV	BH,LOW 0
	EXTRN	MAKINT:NEAR
PNTNOT: CALL MAKINT
PointRestore:
	POP	DX		;Restore text pointer
	POP	BX
	MOV	GRPACX,BX
	POP	BX
	MOV	GRPACY,BX
	POP	BX		;Restore GXPOS, GYPOS, and the graphics
	MOV	GXPOS,BX	;cursor.
	POP	BX
	MOV	GYPOS,BX
	POP	AX
	POP	BX
	PUSH	DX
	CALL	STOREC
	POP BX                  ; Retrieve the text pointer and return.
        pop WorldPos+6
        pop WorldPos+4
        pop WorldPos+2
        pop WorldPos
        pop DrawFraction
	RET	
;
; ATTRIBUTE SCAN
; LOOK AT THE CURRENT POSITION AND IF THERE IS AN ARGUMENT READ IT AS
; THE 8-BIT ATTRIBUTE VALUE TO SEND TO SETATR. IF STATEMENT HAS ENDED
; OR THERE IS A NULL ARGUMENT, SEND FORCLR  TO SETATR
;
ATRSCN:	PUSH	BX		;Save text pointer
	STC			;Flag to get graphics colors
	CALL	GETFBC		;Get forground/background colors
	POP	BX		;Retrieve text pointer
ATRENT:	PUSH	CX		;SAVE THE CURRENT POINT
	PUSH	DX
	MOV	DL,AL		;SAVE DEFAULT ATTRIBUTE IN [E]
	DEC	BX		;SEE IF STATEMENT ENDED
	CALL	CHRGTR
	JZ	SHORT ATRFIN	;USE DEFAULT
	CALL	SYNCHR
	DB	OFFSET 44D	;INSIST ON COMMA
	CMP	AL,LOW 44D	;ANOTHER COMMA FOLLOWS?
	JZ	SHORT ATRFIN	;IF SO, NULL ARGUMENT SO USE DEFAULT
	CALL	GETBYT		;GET THE BYTE
ATRFIN:	MOV	AL,DL		;GET ATTRIBUTE INTO [A]
	PUSH	BX		;SAVE THE TEXT POINTER
ATRFI2:
	PUSH	AX		;Save the attribute
	CALL	PIXSIZ		;Test for graphics capability
	OR	AL,AL
	JNZ	SHORT ??L002
	JMP	FCERR		;Graphics not available
??L002:
	POP	AX		;Restore the attributeA
	CALL	SETATR		;SET THE ATTRIBUTE AS THE CURRENT ONE
	JAE	SHORT ??L003
	JMP	FCERR		;ILLEGAL ATTRIBUTES GIVE FUNCTION CALL
??L003:
	MOV	BYTE PTR ATRBYT,AL	;Store legal atribute
	POP	BX
	POP	DX		;GET BACK CURRENT POINT
	POP	CX
	JMP	CHRGT2

	PAGE	
	SUBTTL  UTILITY ROUTINES FOR LINE CODE

;
; XDELT SETS [H,L]=ABS(GXPOS-[B,C]) AND SETS CARRY IF [B,C].GT.GXPOS
; ALL REGISTERS EXCEPT [H,L] AND [A,PSW] ARE PRESERVED
; NOTE: [H,L] WILL BE A DELTA BETWEEN GXPOS AND [B,C] - ADD 1 FOR AN X "COUNT"
;
XDELT:	MOV	BX,GXPOS	;GET ACCUMULATOR POSITION
	MOV	AL,BL
	SUB	AL,CL
	MOV	BL,AL		;DO SUBTRACT INTO [H,L]
	MOV	AL,BH
	SBB	AL,CH
	MOV	BH,AL
CNEGHL:	JNAE	SHORT $+3
	RET			;IF NO CARRY, NO NEED TO NEGATE COUNT
PUBLIC	NEGHL
NEGHL:	XOR	AL,AL		;STANDARD [H,L] NEGATE
	SUB	AL,BL
	MOV	BL,AL
	SBB	AL,BH
	SUB	AL,BL
	MOV	BH,AL
	STC			;FLAG THAT NEGATE TOOK PLACE
	RET	
;
; YDELT SETS [H,L]=ABS(GYPOS-[D,E]) AND SETS CARRY IF [D,E].GT.GYPOS
; ALL REGISTERS EXCEPT [H,L] AND [A,PSW] ARE PRESERVED
;
YDELT:	MOV	BX,GYPOS
	MOV	AL,BL
	SUB	AL,DL
	MOV	BL,AL
	MOV	AL,BH
	SBB	AL,DH
	MOV	BH,AL
	JMP	SHORT CNEGHL
;
; XCHGX EXCHANGES [B,C] WITH GXPOS
; XCHGY EXCHANGES [D,E] WITH GYPOS
; XCHGAC PERFORMS BOTH OF THE ABOVE
; NONE OF THE OTHER REGISTERS IS AFFECTED
;
XCHGY:	PUSH	BX
	MOV	BX,GYPOS
	XCHG	BX,DX
	MOV	GYPOS,BX
	POP	BX
	RET	
XCHGAC:	CALL	XCHGY
XCHGX:	PUSH	BX
	PUSH	CX
	MOV	BX,GXPOS
	POP	SI		;XTHL
	XCHG	SI,BX
	PUSH	SI
	MOV	GXPOS,BX
	POP	CX
	POP	BX
	RET	
	PAGE	
	SUBTTL  LINE COMMAND
;
; LINE [(X1,Y1)]-(X2,Y2) [,ATTRIBUTE[,B[F]]]
; DRAW A LINE FROM (X1,Y1) TO (X2,Y2) EITHER
; 1. STANDARD FORM -- JUST A LINE CONNECTING THE 2 POINTS
; 2. ,B=BOXLINE -- RECTANGLE TREATING (X1,Y1) AND (X2,Y2) AS OPPOSITE CORNERS
; 3. ,BF= BOXFILL --  FILLED RECTANGLE WITH (X1,Y1) AND (X2,Y2) AS OPPOSITE CORNERS
;
PUBLIC DOBOXF,BOXLIN
PUBLIC	GLINE
GLINE:
	CALL	SCAN1		;SCAN THE FIRST COORDINATE
	PUSH	CX		;SAVE THE POINT
	PUSH	DX
	CALL	SYNCHR
	DB	OFFSET MINUTK	;MAKE SURE ITS PROPERLY SEPERATED
	CALL	SCAND		;SCAN THE SECOND SET
	CALL	ATRSCN		;SCAN THE ATTRIBUTE
	POP	DX		;GET BACK THE FIRST POINT
	POP	CX
	jnz LineOptions
        jmp DOLINE
LineOptions:
	CALL	SYNCHR
	DB	OFFSET 44D	;OTHERWISE MUST HAVE A COMMA
	cmp al,','
        je StyledLine
        CALL SYNCHR
        DB OFFSET "B"
	JNZ	SHORT ??L004
	JMP	BOXLIN		;IF JUST "B" THE NON-FILLED BOX
??L004:
        cmp al,','
        je StyledBox
        CALL SYNCHR
	DB	OFFSET "F"	;MUST BE FILLED BOX
        jz DOBOXF
        call ReadStyle          ; BF validates the style and fills solid.
        jmp short DOBOXF
StyledLine:
        call ReadStyle
        mov LineMask,ax
        call DOLINE
        jmp short EndStyle
StyledBox:
        call ReadStyle
        mov LineMask,ax
        call BOXLIN
EndStyle:
        mov LineMask,0ffffh
        ret
ReadStyle:
        push cx
        push dx
        call SYNCHR
        db ','
        call GETIN2
        mov ax,dx
        pop dx
        pop cx
        ret

DOBOXF: cmp ViewActive,0
        je BoxVisible
        extrn BoxOutside:near
        push bx
        call BoxOutside
        pop bx
        jz BoxVisible
        ret
BoxVisible: PUSH	BX		;SAVE THE TEXT POINTER
	CALL	SCALXY		;SCALE FIRST POINT
	CALL	XCHGAC		;SWITCH POINTS
	CALL	SCALXY		;SCALE SECOND POINT
	CALL	YDELT		;SEE HOW MANY LINES AND SET CARRY
	JNB	SHORT ??L005
	CALL	XCHGY		;MAKE [D,E] THE SMALLEST Y
??L005:
	INC	BX		;MAKE [H,L] INTO A COUNT
	PUSH	BX		;SAVE COUNT OF LINES
	CALL	XDELT		;GET WIDTH AND SMALLEST X
	JNB	SHORT ??L006
	CALL	XCHGX		;MAKE [B,C] THE SMALLEST X
??L006:
	INC	BX		;MAKE [H,L] INTO A WIDTH COUNT
	PUSH	BX		;SAVE WIDTH COUNT
	CALL	MAPXYC		;MAP INTO A "C"
	POP	DX		;GET WIDTH COUNT
	POP	CX		;GET LINE COUNT
BOXLOP:	PUSH	DX		;SAVE WIDTH
	PUSH	CX		;SAVE NUMBER OF LINES
	CALL	FETCHC		;LOOK AT CURRENT C
	PUSH	AX		;SAVE BIT MASK OF CURRENT "C"
	PUSH	BX		;SAVE ADDRESS
	XCHG	BX,DX		;SET UP FOR NSETCX WITH COUNT
	CALL	NSETCX		;IN [H,L] OF POINTS TO SETC
	POP	BX		;GET BACK STARTING C
	POP	AX		;ADDRESS AND BIT MASK
	CALL	STOREC		;SET UP AS CURRENT "C"
	CALL	DOWNC		;MOVE TO NEXT LINE DOWN IN Y
	POP	CX		;GET BACK NUMBER OF LINES
	POP	DX		;GET BACK WIDTH
	DEC	CX		;COUNT DOWN LINES
	MOV	AL,CH
	OR	AL,CL		;SEE IF ANY LEFT
	JNZ	SHORT BOXLOP	;KEEP DRAWING MORE LINES
	POP	BX
	RET	
DOLINE:	PUSH	CX		;SAVE COORDINATES
	PUSH	DX
	PUSH	BX		;SAVE TEXT POINTER
	CALL	DOGRPH
	MOV	BX,GRPACX	;RESTORE ORIGINAL SECOND COORDINATE
	MOV	GXPOS,BX
	MOV	BX,GRPACY	;FOR BOXLIN CODE
	MOV	GYPOS,BX
	POP	BX		;RESTORE TEXT POINTER
	POP	DX
	POP	CX
	RET	
BOXLIN:	PUSH	BX		;SAVE TEXT POINTER
	MOV	BX,GYPOS
	PUSH	BX		;SAVE Y2
	PUSH	DX		;SAVE Y1
	XCHG	BX,DX		;MOVE Y2 TO Y1
	CALL	DOLINE		;DO TOP LINE
	POP	BX		;MOVE Y1 TO Y2
	MOV	GYPOS,BX
	XCHG	BX,DX		;RESTORE Y1 TO [D,E]
	CALL	DOLINE
	POP	BX		;GET BACK Y2
	MOV	GYPOS,BX	;AND RESTORE
	MOV	BX,GXPOS	;GET X2
	PUSH	CX		;SAVE X1
	MOV	CX,BX		;SET X1=X2
	CALL	DOLINE
	POP	BX
	MOV	GXPOS,BX	;SET X2=X1
	MOV	CX,BX		;RESTORE X1 TO [B,C]
	CALL	DOLINE
	POP	BX		;RESTORE THE TEXT POINTER
	RET	
;
; DOGRPH DRAWS A LINE FROM ([B,C],[D,E]) TO (GXPOS,GYPOS)
;
DOGRPH:
        cmp ViewActive,0
        je ClipScreen
        extrn ClipSegment:near
        call ClipSegment
        jnc ViewLine
        ret
ViewLine: call XCHGAC
        jmp short DOGRP2
ClipScreen:
	CALL	SCALXY		;CHEATY SCALING - JUST TRUNCATE FOR NOW
	CALL	XCHGAC
	CALL	SCALXY
DOGRP2:	CALL	YDELT		;GET COUNT DIFFERENCE IN [H,L]
	JNB	SHORT ??L007
	CALL	XCHGAC		;IF CURRENT Y IS SMALLER NO EXCHANGE
??L007:
	PUSH	DX		;SAVE Y1 COORDINATE
	PUSH	BX		;SAVE DELTA Y
	CALL	XDELT
	XCHG	BX,DX		;PUT DELTA X INTO [D,E]
	MOV	BX,OFFSET RIGHTC	;ASSUME X WILL GO RIGHT
	JAE	SHORT LINCN2
	MOV	BX,OFFSET LEFTC
LINCN2:	POP	SI		;XTHL
	XCHG	SI,BX
	PUSH	SI		;PUT ROUTINE ADDRESS ON STACK AND GET DELTA Y
	CMP	BX,DX		;SEE WHICH DELTA IS BIGGER
	JAE	SHORT YDLTBG	;YDELTA IS BIGGER OR EQUAL

	MOV	MINDEL,BX	;SAVE MINOR AXIS DELTA (Y)
	POP	BX		;GET X ACTION ROUTINE
	MOV	MAXUPD+1,BX	;SAVE IN MAJOR ACTION ADDRESS
	MOV	BX,OFFSET DOWNC	;ALWAYS INCREMENT Y
	MOV	MINUPD+1,BX	;WHICH IS THE MINOR AXIS
	XCHG	BX,DX		;[H,L]=DELTA X=MAJOR DELTA
	JMP	SHORT LINCN3	;MERGE WITH YDLTBG CASE AND DO DRAW

YDLTBG:	POP	SI		;XTHL
	XCHG	SI,BX
	PUSH	SI		;ACTION ROUTINE FOR X INTO [H,L]
				;SAVE DELTA Y ON THE STACK
	MOV	MINUPD+1,BX	;SAVE ADDRESS OF MINOR AXIS UPDATE
	MOV	BX,OFFSET DOWNC	;Y IS ALWAYS INCREMENT MODE
	MOV	MAXUPD+1,BX	;SAVE AS MAJOR AXIS UPDATE
	XCHG	BX,DX		;[H,L]=DELTA X
	MOV	MINDEL,BX	;SAVE MINOR DELTA
	POP	BX		;[H,L]=DELTA Y=MAJOR DELTA

LINCN3:	POP	DX		;GET BACK Y1

; MAJOR AXIS IS ONE WITH THE LARGEST DELTA
; MINOR IS THE OTHER
; READY TO DRAW NOW
; MINUPD+1=ADDRESS TO GO TO UPDATE MINOR AXIS COORDINATE
; MAXUPD+1=ADDRESS TO GO TO UPDATE MAJOR AXIS COORDINATE
; [H,L]=MAJOR AXIS DELTA=# OF POINTS-1
; MINDEL=DELTA ON MINOR AXIS
;
; IDEA IS
;  SET SUM=MAJOR DELTA/2
;  [B,C]=# OF POINTS
;  MAXDEL=-MAJOR DELTA (CONVENIENT FOR ADDING)
; LINE LOOP (LINLP3):
;       DRAW AT CURRENT POSITION
;       UPDATE MAJOR AXIS
;       SUM=SUM+MINOR DELTA
;       IF SUM.GT.MAJOR DELTA THEN UPDATE MINOR AND SUM=SUM-MAJOR DELTA
;       DECREMENT [B,C] AND TEST FOR 0 -- LOOP IF NOT
; END LOOP

	PUSH	BX		;SAVE FOR SETTING UP COUNT
	MOV	MAXDEL,BX	;SAVE MAJOR DELTA FOR SUMMING
	CALL	MAPXYC		;GET POSITION INTO BITMSK AND [H,L]
	POP	DX
	PUSH	DX		;START SUM AT MAXDEL/2
	CALL	HLFDE
	POP	CX		;GET COUNT IN [B,C]
	INC	CX		;NUMBER OF POINTS IS DELTA PLUS ONE
LINLP3: rol LineMask,1
        jnc SkipLinePixel
        CALL SETC		;SET CURRENT POINT
SkipLinePixel:
	ADD	DX,WORD PTR MINDEL	;ADD SMALL DELTA TO SUM
	CMP	DX,WORD PTR MAXDEL	;TIME TO UPDATE MINOR?
	JB	LINLOP		;NO, UPDATE MAJOR AND CONTINUE
	SUB	DX,WORD PTR MAXDEL	;UPDATE SUM FOR NEXT POINT
	CALL	 WORD PTR MINUPD+1	;ADVANCE MINOR AXIS
LINLOP:	CALL	 WORD PTR MAXUPD+1	;UPDATE MAJOR AXIS
	LOOP	LINLP3		;CONTINUE UNTIL COUNT EXHAUSTED
	RET

HLFDE:	MOV	AL,DH
	OR	AL,AL		;CLEAR CARRY
	RCR	AL,1		;SCALE MEANS SHIFTING RIGHT ONE
	MOV	DH,AL
	MOV	AL,DL
	RCR	AL,1
	MOV	DL,AL
	RET	

	PAGE	
	PAGE	
	SUBTTL  Graphics Initialization

	PUBLIC	GRPINI,GRPRST	;Graphics Initialization routine

	EXTRN	GRPSIZ:NEAR	;Get screen pixel dimension routine (OEM)
DSEG	SEGMENT PUBLIC 'DATASG'
        public DrawFraction
DrawFraction dw 8080h           ; X and Y remainders, biased by half a pixel.
LineMask dw 0ffffh
	EXTRN	DRWSCL:WORD,DRWANG:WORD
DSEG	ENDS

;GRPRST resets graphics.  It is called at CLEARC and during INIT
;Entry - none
;Exit  - all registers preserved
;
        extrn ResetCoords:near,ClearView:near
GRPRST:
	PUSH	AX
	PUSH	CX
        push dx
        call GRPSIZ
        call ResetCoords
        pop dx
	PUSH	BX
	XOR	AL,AL
	MOV	BYTE PTR DRWSCL,AL	;Draw scale init
	MOV	BYTE PTR DRWANG,AL	;Draw angle init
	CALL	GRPINI		;Center the graphics cursor
	STC	
	CALL	GETFBC		;Get foreground/background colors
	CALL	SETATR		;Set the default DRAW color
	POP	BX
	POP	CX
	POP	AX
	RET	

;GRPINI - center the graphics cursor.  This routine has been documented to
;OEMs for versions of GW BASIC which are translated to ASM86.
;Entry - none
;Exit  - none
;
GRPINI:
        mov DrawFraction,8080h
        cmp ViewActive,0
        je FullHome
        jmp HomeCoords
FullHome: CALL	GRPSIZ		;Get screen pixel dimensions
        jcxz GrpIniDone         ; Text mode preserves the last graphics position
	PUSH	CX		;B,C has X dimension
	POP	BX		;Move X dimension to H
	INC	BX		;Adjust for zero relative
	INS86	321,353		;;SHR BX,1
	MOV	GRPACX,BX	;Store as previous position
	PUSH	DX		;D,E has Y dimension
	POP	BX		;Move Y dimension to H
	INC	BX
	INS86	321,353		;;SHR BX,1
	MOV	GRPACY,BX	;Store as previous position
        jmp SyncWorld
GrpIniDone:
	RET	

; VIEW statement parsing and decoration call the existing graphics primitives.
DSEG segment public 'DATASG'
        extrn ViewX:word,ViewY:word,ClipLeft:word,ClipTop:word
        extrn ClipRight:word,ClipBottom:word,Extent:word
WindowCorners dd 4 dup (0)      ; Two (X,Y) pairs of MBF singles.
Rect    dw 4 dup (0)
FillAttr dw 0
EdgeAttr dw 0
DSEG ends
        extrn EOSCHK:near
        extrn $SCREEN:abs

; Returns AX = 1 for SCREEN, zero otherwise, with BX on the first operand.
ScreenOption:
        cmp al,low offset $SCREEN
        jne NoScreen
        call CHRGTR
        mov ax,1
        ret
NoScreen: xor ax,ax
        ret

; Entry for statements. Keep the EOS flags supplied by the dispatcher.
CheckGraphics:
        pushf
        cmp Extent,-1
        je BadGraphics
        popf
        ret

BadGraphics: jmp FCERR

public WindowStmt
WindowStmt:
        call CheckGraphics
        jnz WindowArgs
        mov WindowActive,0
        ret
WindowArgs:
        call ScreenOption
        push ax
        mov di,offset WindowCorners
        call WorldPair
        call SYNCHR
        db offset MINUTK
        mov di,offset WindowCorners+8
        call WorldPair
        call EOSCHK
        pop ax
        mov di,offset WindowCorners
        call SetWindow
        jc BadGraphics
        ret

WorldPair:
        push di
        call SYNCHR
        db '('
        pop di
        call WorldValue
        push di
        call SYNCHR
        db ','
        pop di
        call WorldValue
        call SYNCHR
        db ')'
        ret
WorldValue:
        push di
        call FRMEVL
        push bx
        call FRCSNG
        pop si
        pop bx
        push si
        call MOVMF              ; BX advances to the next single.
        mov di,bx
        pop bx
        ret

public PmapFunc
PmapFunc:
        call CHRGTR
        call SYNCHR
        db '('
        call FRMEVL
        push bx
        call FRCSNG
        call MOVRF
        pop bx
        push cx
        push dx
        call SYNCHR
        db ','
        call GETBYT
        push dx
        call SYNCHR
        db ')'
        pop ax
        pop dx
        pop cx
        cmp al,3
        jbe ValidSelector
        jmp FCERR
ValidSelector:
        jmp MapCoordinate

public ViewStmt
        extrn $PRINT:abs,ViewPrint:near
ViewStmt:
        pushf                   ; Graphics VIEW uses the incoming EOS flag.
        cmp al,low offset $PRINT
        jne GraphicsView
        popf
        jmp ViewPrint
GraphicsView:
        popf
        call CheckGraphics
        jnz ViewArgs
        call GRPSIZ
        call ClearView
        jmp ViewHome
ViewArgs:
        call ScreenOption
        push ax
        mov di,offset Rect
        call PixelPair
        call SYNCHR
        db offset MINUTK
        mov di,offset Rect+4
        call PixelPair
        mov FillAttr,-1
        mov EdgeAttr,-1
        cmp byte ptr [bx],','
        jne ViewEnd
        call CHRGTR
        cmp al,','
        je ViewBorder
        call ViewColor
        mov FillAttr,dx
        cmp byte ptr [bx],','
        jne ViewEnd
ViewBorder:
        call CHRGTR
        call ViewColor
        mov EdgeAttr,dx
ViewEnd:
        call EOSCHK
        push bx
        call GRPSIZ
        mov di,offset Rect
        mov ax,cx
        call OrderPixels
        add di,2
        mov ax,dx
        call OrderPixels
        call ClearView          ; Optional decoration uses full-screen coordinates.
        mov ax,EdgeAttr
        cmp ax,-1
        je ViewFill
        call SETATR
        call RectPoints
        dec cx
        dec dx
        inc GXPOS
        inc GYPOS
        mov ax,GXPOS
        mov GRPACX,ax
        mov ax,GYPOS
        mov GRPACY,ax
        call BOXLIN
ViewFill:
        mov ax,FillAttr
        cmp ax,-1
        je InstallView
        call SETATR
        call RectPoints
        call DOBOXF
InstallView:
        pop bx
        pop ax
        mov di,ax
        call RectPoints
        mov ax,GXPOS
        mov ClipRight,ax
        mov ax,GYPOS
        mov ClipBottom,ax
        mov ClipLeft,cx
        mov ClipTop,dx
        or di,di
        jnz ViewReady
        mov ViewX,cx
        mov ViewY,dx
        sub ClipRight,cx
        sub ClipBottom,dx
        mov ClipLeft,0
        mov ClipTop,0
ViewReady:
        mov ViewActive,1
        ; Only relative VIEW changes the span used by WINDOW.
        mov ax,di
        or ax,ax
        jnz ViewHome
        mov ax,ClipRight
        mov Extent,ax
        mov ax,ClipBottom
        mov Extent+4,ax
ViewHome:
        push bx
        call RefreshScale
        call GRPINI
        pop bx
        ret

ViewColor:
        call GETBYT
        push bx
        push dx
        mov al,dl
        call SETATR
        jnc ColorValid
        jmp FCERR
ColorValid:
        pop dx
        pop bx
        ret

RectPoints:
        mov cx,Rect
        mov dx,Rect+2
        mov ax,Rect+4
        mov GXPOS,ax
        mov ax,Rect+6
        mov GYPOS,ax
        ret

PixelPair:
        push di
        call SYNCHR
        db '('
        pop di
        push di
        call GETIN2
        pop di
        mov [di],dx
        push di
        call SYNCHR
        db ','
        pop di
        push di
        call GETIN2
        pop di
        mov [di+2],dx
        add di,4
        call SYNCHR
        db ')'
        ret

OrderPixels:
        mov si,[di]
        cmp si,[di+4]
        jne OrderDistinct
        jmp FCERR
OrderDistinct:
        jl OrderedPixels
        xchg si,[di+4]
        mov [di],si
OrderedPixels:
        test si,si
        js InvalidPixels
        cmp [di+4],ax
        jb PixelsValid
InvalidPixels: jmp FCERR
PixelsValid: ret

; Erase the active graphics viewport using the current background.
public ClearViewport
ClearViewport:
        stc
        call GETFBC
        mov al,bl
        call SETATR
        mov cx,ClipLeft
        mov dx,ClipTop
        mov ax,ClipRight
        mov GXPOS,ax
        mov ax,ClipBottom
        mov GYPOS,ax
        call DOBOXF
        jmp HomeCoords

; WINDOW and PMAP convert between BASIC world coordinates and viewport pixels.
        extrn FRCINT:near,CONSIH:near,MOVFR:near
        extrn GW_FSUB:near,GW_FDIV:near,FMULT:near,GW_FCOMP:near

; Keep the axis index and the other MBF operand across the string move.
LoadSingle:
        push di
        push cx
        call MOVFM
        pop cx
        pop di
        ret
StoreSingle:
        push di
        call MOVMF
        pop di
        ret

; DI points to four writable MBF singles (x1,y1,x2,y2). AX is
; 1 for WINDOW SCREEN, 0 for Cartesian Y. Preserve BX. Carry means an empty axis.
SetWindow:
        push bx
        push ax
        xor ax,ax               ; X always increases to the right.
        call OrderWorld
        pop ax
        jc WindowDone
        xor ax,1                ; Cartesian Y decreases down the screen.
        add di,4
        call OrderWorld
        jc WindowDone
        mov bx,di               ; Y endpoints, then X four bytes earlier.
        push bx
        sub bx,4
        xor di,di
        call InstallAxis
        pop bx
        mov di,4
        call InstallAxis
        mov WindowActive,1
        call RefreshScale
        call SyncWorld
        clc
WindowDone:
        pop bx
        ret

; Put the endpoint corresponding to pixel zero first.
OrderWorld:
        push ax
        push di
        mov bx,di
        call LoadSingle
        mov cx,word ptr [di+10]
        mov dx,word ptr [di+8]
        call GW_FCOMP
        pop di
        mov cl,al
        pop ax
        je InvalidWorld
        test cl,cl
        js Ascending
        xor al,1
Ascending:
        test al,al
        jz WorldOrdered
        mov ax,word ptr [di]
        xchg ax,word ptr [di+8]
        mov word ptr [di],ax
        mov ax,word ptr [di+2]
        xchg ax,word ptr [di+10]
        mov word ptr [di+2],ax
WorldOrdered: ret               ; TEST above cleared carry.
InvalidWorld: stc               ; Equal endpoints.
        ret

; BX points to the first endpoint of the axis, DI selects X (0) or Y (4).
InstallAxis:
        push bx
        call LoadSingle
        lea bx,Origin[di]
        call StoreSingle
        pop bx
        mov dx,[bx+8]
        mov cx,[bx+10]
        push di
        call GW_FSUB               ; Last endpoint minus first.
        pop di
        lea bx,Span[di]
        jmp MOVMF

RefreshScale:
        cmp WindowActive,0
        je ScaleDone
        xor di,di
        call ScaleAxis
        mov di,4
ScaleAxis:
        push di
        mov bx,Extent[di]
        call CONSIH
        call MOVRF
        pop di
        lea bx,Span[di]
        call LoadSingle
        push di
        call GW_FDIV
        pop di
        lea bx,ScaleBy[di]
        call StoreSingle
        push di
        mov bx,Extent[di]
        call CONSIH
        pop di
        mov cx,word ptr Span[di+2]
        mov dx,word ptr Span[di]
        push di
        call GW_FDIV
        pop di
        lea bx,UnitsPerPixel[di]
        jmp MOVMF
ScaleDone: ret

; FAC -> pixel BX, or pixel BX -> world FAC. DI selects X (0) or Y (4).
WorldPixel:
        push di
        call MOVRF
        lea bx,Origin[di]
        call LoadSingle
        call GW_FSUB
        pop di
        mov cx,word ptr ScaleBy[di+2]
        mov dx,word ptr ScaleBy[di]
        call FMULT
        jmp FRCINT
PixelWorld:
        push di
        call CONSIH
        pop di
        mov cx,word ptr UnitsPerPixel[di+2]
        mov dx,word ptr UnitsPerPixel[di]
        push di
        call FMULT
        pop di
        mov cx,word ptr Origin[di+2]
        mov dx,word ptr Origin[di]
        call GW_FADD
        jmp VALSNG

SyncWorld:
        cmp WindowActive,0
        je ScaleDone
        xor di,di
        mov bx,GRPACX
        call PixelWorld
        mov bx,offset WorldPos
        call StoreSingle
        mov di,4
        mov bx,GRPACY
        call PixelWorld
        mov bx,offset WorldPos+4
        jmp MOVMF
HomeCoords:
        mov bx,Extent
        inc bx
        shr bx,1
        mov GRPACX,bx
        mov bx,Extent+4
        inc bx
        shr bx,1
        mov GRPACY,bx
        jmp SyncWorld

; Map the MBF single in CX:DX using PMAP selector AL (0..3).
; Return the BASIC numeric result with BX preserved.
MapCoordinate:
        push bx
        push ax
        call MOVFR
        call VALSNG
        pop ax
        xor di,di
        test al,1
        jz MapAxis
        mov di,4
MapAxis:
        cmp Extent,-1
        je MapText
        cmp WindowActive,0
        je MapInteger
        test al,2
        jnz MapInverse
        call WorldPixel
        jmp short MapResult
MapInverse:
        call FRCINT
        call PixelWorld
        pop bx
        ret
MapText: xor bx,bx
        jmp short MapResult
MapInteger: call FRCINT
MapResult: call MAKINT
        pop bx
        ret

CSEG	ENDS
	END
