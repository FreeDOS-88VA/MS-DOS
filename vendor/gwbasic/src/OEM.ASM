	.RADIX	8

DGROUP	GROUP	DSEG,SSEG

DSEG segment public 'DATASG'
        extrn ACTPAG:byte,WDOTOP:byte,WDOBOT:byte,CRTWID:byte,LINCNT:byte
        extrn CSRX:byte,CSRY:byte,FileIn:byte,FileOut:byte
        public PIXBTS,PIXOFS,ATRMSK,QuietVideo,CRTMOD,EgaArrayEnd
        extrn KEYSW:word
        public LayoutClosing
        public TileLength,TileBytes,TileBack,WaitingNotes,TimerPending,EVENT
        .radix 10
FKEY40 db 6,5,1
FKEY80 db 6,10,1
KeepScreen db 0
QuietVideo db 0
SplitKeys db 0                  ; logical row 25 is the DOS system split
ShellKeys db 0
LayoutClosing db 0              ; Nonzero during fatal cleanup (8 for no memory).
NativeVideo db 0
ShadowVideo db 0                ; Native, redirected: never map TVRAM.
ShadowSeg dw 0                  ; DOS block, allocated after the PSP shrink.
ScreenRows db 25                ; Includes BASIC's reserved key line.
SystemCell dw 0
SHADOWPLANE equ 80*25*2
SHADOWPARAS equ 2*SHADOWPLANE/16
CRTMOD db 3
TXTFGC db 7
TXTBGC db 0
VAAttr dw 70h
CSRSHP dw 0607h
FORCLR db 7
BAKCLR db 0
PIXBTS db 0
PIXOFS dw 0
ATRMSK db 0
EgaArrayEnd dw 0
TileBack db 0
TileLength dw 0
TileBytes db 255 dup (?)
WaitingNotes db 0
TimerPending db 0
EVENT db 0
DSEG ends
CSEG	SEGMENT PUBLIC 'CODESG' 
	ASSUME  CS:CSEG,DS:DSEG

INCLUDE	OEM.H

	TITLE   OEM - Vendor provided code

COMMENT *
Written by:     Stjepan Gros <stjepan.gros@gmail.com>
; PC-88VA text target. The editing tables and control-key mapping
; below are derived from the OEM reconstruction by Stjepan Gros and
; TK Chia. No IBM BIOS vectors or PC peripherals are installed.
*
        .radix 10
        extrn SCNSWI:near,SCNCLR:near,SCNTRM:near,FCERR:near,SFTOFF:near
        extrn ResetCoords:near,ScreenHome:near
        extrn FatalCloseAll:near,GIOTRM:near
        public GWINI,SEGINI,GWTERM,TermDevices,InitShadow,LayoutCloseError
GWINI:
        push ax
        ; MapText temporarily hides A0000h-DFFFFh, including any
        ; code, data or stack there. Check before the first bank switch.
        mov ax,ss
        cmp ax,9000h
        jae HighWindow
        mov ax,ds
        cmp ax,9000h
        jae HighWindow
        mov ax,cs
        cmp ax,9000h
        jb WindowOK
HighWindow:
        push cs
        pop ds
        mov dx,offset CSEG:WindowMsg
        mov ah,9
        int 21h
        mov ax,4c01h
        int 21h
WindowMsg db 'GW-BASIC needs a low memory allocation.',13,10,'$'
WindowOK:
        push bx
        push cx
        push dx
        push si
        push di
        push bp
        mov ax,4400h            ; DOS 2+ device information for stdout.
        mov bx,1
        int 21h
        jc ConsoleInit
        and dl,82h
        cmp dl,82h
        je CheckInput
        mov FileOut,1
        mov KeepScreen,1
CheckInput:
        xor bx,bx
        mov ax,4400h
        int 21h
        jc ConsoleInit
        and dl,81h
        cmp dl,81h
        je ConsoleInit
        mov FileIn,1
        mov KeepScreen,1

ConsoleInit:
        mov ACTPAG,0
        call GRPSIZ
        call ResetCoords
        call DetectVideo
        call TakeKeys
        mov al,80
        mov cl,ScreenRows
        call SCNSWI
        cmp KeepScreen,0
        je InitClear
        mov QuietVideo,1
        call ScreenHome
        jmp short InitDone
InitClear:
        xor al,al
        call CLRSCN
InitDone:
        pop bp
        pop di
        pop si
        pop dx
        pop cx
        pop bx
        pop ax
        ret

; SHELL may activate VRAM or change the text layout. Reacquire before
; painting and resume at the child cursor, not at the saved BASIC cursor.
; SEGINI is also called on data relocation (not a shell return).
SEGINI:
        cmp ShellKeys,0
        je KeysDone
        mov ShellKeys,0
        push ax
        push bx
        push cx
        push dx
        call DetectVideo
        call InitShadow         ; The child may have enabled native video.
        cmp KeepScreen,0
        jne ResumeDone
        cmp NativeVideo,0
        jne ResumeNative
        mov ah,26h
        int 83h
        pushf
        push dx
        call TakeKeys
        pop dx
        popf
        jc ResumePaint
        jmp short ResumePos
ResumeNative:
        call TakeNative        ; Returns the current native main cursor in DX.
        jne LostKeys
        cmp cl,LINCNT
        je ResumeHome
        mov al,80
        mov cl,ScreenRows
        call SCNSWI
ResumeHome:
        push dx
        call ScreenHome        ; Discard line links invalidated by child output.
        pop dx
ResumePos:
        add dx,0101h
        cmp dl,WDOBOT
        jbe ResumeY
        mov dl,WDOBOT
ResumeY:
        cmp dl,WDOTOP
        jae ResumeStore
        mov dl,WDOTOP
ResumeStore:
        mov CSRX,dh
        mov CSRY,dl
ResumePaint:
        extrn KEYDSP:near
        call KEYDSP
        cmp NativeVideo,0
        je ResumeDone
        mov al,3
        call CSRDSP
ResumeDone:
        pop dx
        pop cx
        pop bx
        pop ax
KeysDone:
        ret
TermDevices:
        call ReturnKeys
        cmp SplitKeys,0         ; Never start a child if release was refused.
        jne LostKeys
        mov ShellKeys,1
        ret
LostKeys:
        ; No usable lease. Suppress SCNTRM's key-row paint, but run the
        ; normal file and device cleanup before issuing the DOS diagnostic.
        mov byte ptr KEYSW,0
        mov LayoutClosing,1
        call FatalCloseAll
        call GIOTRM
        cmp LayoutClosing,2
        je LayoutWriteError
        jmp TextUnavailable
LayoutCloseError:
        ; A fatal error outside the per-file checkpoint must not reenter
        ; cleanup or run BASIC's interactive error handler.
        cmp LayoutClosing,8
        jne LayoutWriteError
        jmp ShadowStatus
LayoutWriteError:
        push ds
        push cs
        pop ds
        mov dx,offset CSEG:CloseMsg
        mov ah,9
        int 21h
        pop ds
        jmp TextUnavailable
CloseMsg db 'GW-BASIC could not close all files.',13,10,'$'

ReturnKeys:
        cmp SplitKeys,0
        je ReleaseDone
        cmp NativeVideo,0
        jne ReleaseNative
        mov ax,2f0ah            ; SftCtl, restore shift-aware DOS labels
        int 83h
        jmp short ReleaseAck
ReleaseNative:
        push bx
        push cx
        mov bx,1
        call ClientCall
        pop cx
        pop bx
        jne ReleaseDone
ReleaseAck:
        mov SplitKeys,0
ReleaseDone:
        ret
GWTERM:
        call SCNTRM
        cmp NativeVideo,0
        jne TermDone
        cmp QuietVideo,0
        jne TermDone
        mov ax,2503h
        int 83h
TermDone:
        jmp ReturnKeys

; Latch native mode independently of the client ABI: a missing/refused
; service on an active kernel must never send us to the ROM branch.
DetectVideo:
        cmp NativeVideo,0
        jne DetectDone
        mov ax,5641h
        mov cl,0f2h
        int 0dch
        cmp ax,5643h
        jne DetectDone
        mov NativeVideo,1
        cmp KeepScreen,0
        je DetectDone
        mov ShadowVideo,1
        mov QuietVideo,1
        mov FileOut,1           ; For redirected stdin, stdout still goes to DOS.
DetectDone:
        ret

; Called with the final DS, after DOS has freed the PSP block's surplus.
; Keep the shadow across SHELL; DOS frees it when BASIC terminates.
InitShadow:
        cmp ShadowVideo,0
        je ShadowDone
        cmp ShadowSeg,0
        jne ShadowDone
        push ax
        push bx
        push cx
        push di
        push es
        mov bx,SHADOWPARAS
        mov ah,48h
        int 21h
        jc ShadowNoMem
        mov es,ax
        mov ShadowSeg,ax
        pushf
        cld
        xor di,di
        mov ax,20h
        mov cx,80*25
        rep stosw
        mov ax,70h
        mov cx,80*25
        rep stosw
        popf
        pop es
        pop di
        pop cx
        pop bx
        pop ax
ShadowDone:
        ret
ShadowNoMem:
        ; A SHELL return may have open BASIC files. Flush them without
        ; drawing, including if a close fails with no shadow installed.
        mov LayoutClosing,8
        call FatalCloseAll
        call GIOTRM
ShadowStatus:
        mov ax,4c08h            ; DOS insufficient-memory status.
        int 21h

ClientCall:
        mov ax,5641h
        mov cl,0f8h
        int 0dch
        cmp ax,564ah
        ret

; Save the V3 window, map TVRAM for one operation and restore both
; the bank register and IF before returning to DOS or the BIOS.
MapText macro
        push es
        push dx
        pushf
        cli
        cld
        mov dx,152h
        in ax,dx
        push ax
        and ah,0f0h
        or ah,1
        out dx,ax
        mov ax,0a000h
        mov es,ax
endm
UnmapText macro
        pop ax
        mov dx,152h
        out dx,ax
        popf
        pop dx
        pop es
endm

; Keep VAIO's split and cursor geometry. With DOS labels hidden, row
; 25 is already contiguous and SftCtl must stay off. Redirected jobs
; leave the screen to DOS.
TakeKeys:
        cmp KeepScreen,0
        jne TakeDone
        cmp NativeVideo,0
        jne TakeInitial
        MapText
        mov bx,es:[7f20h+14h]  ; split 1 height in rasters
        UnmapText
        cmp bx,16
        jne TakeDone
        mov ax,2f00h            ; stop ROM Shift redraws before KEYDSP
        int 83h
        jc TakeDone
        mov SplitKeys,1
TakeDone:
        ret
TakeInitial:
        call TakeNative
        jne TextUnavailable
        ret
TakeNative:
        mov ah,62h              ; DOS current PSP, obtained outside VAIO.
        int 21h
        mov dx,bx
        xor bx,bx
        call ClientCall
        jne TakeDone
        mov SplitKeys,1
        mov SystemCell,bx
        mov cl,ch
        inc cl
        mov ScreenRows,cl
        cmp ax,564ah            ; Preserve the acquire result for the caller.
        ret
TextUnavailable:
        push cs
        pop ds
        mov dx,offset CSEG:LayoutMsg
        mov ah,9
        int 21h
        mov ax,4c01h
        int 21h
LayoutMsg db 'GW-BASIC needs a free native DOS key row.',13,10,'$'

; Map a cell (or a pair in a main-window scroll). DI and optional SI
; are logical byte offsets. Add the live RSA while the window is mapped
; and IRQs are off. The dedicated system row is not relative to RSA.
; BX becomes the attribute-plane displacement for the duration.
MapVideo macro source
        local Hardware, Mapped, Plane
        cmp ShadowVideo,0
        je Hardware
        push es
        push dx
        pushf
        cld
        push ax                 ; Dummy bank word for the common epilogue.
        mov es,ShadowSeg       ; Cell has verified the shadow is installed.
        mov bx,SHADOWPLANE
        jmp short Mapped
Hardware:
        MapText
        cmp NativeVideo,0
        je Plane
        cmp di,4000             ; Main offsets are below 25 * 160.
        jae Plane
        add di,es:[7f10h]       ; Current native split 0 RSA (byte offset).
        ifnb <source>
        add si,es:[7f10h]
        endif
Plane:
        mov bx,8000h
Mapped:
endm
UnmapVideo macro
        local Hardware, Done
        cmp bx,SHADOWPLANE
        jne Hardware
        pop ax
        popf
        pop dx
        pop es
        jmp short Done
Hardware:
        UnmapText
Done:
endm

; DH=column, DL=row, one-based. Reject invalid coordinates before mapping.
Cell:
        cmp ShadowVideo,0
        je CellBounds
        cmp ShadowSeg,0         ; No backing store until after MAPINI's shrink.
        je CellBad
CellBounds:
        cmp dh,1
        jb CellBad
        cmp dh,80
        ja CellBad
        cmp dl,1
        jb CellBad
        cmp dl,LINCNT
        ja CellBad
        push ax
        mov al,160
        dec dl
        mul dl
        mov di,ax
        inc dl
        cmp dl,LINCNT           ; BASIC's logical last (soft-key) row.
        jne CellColumn
        cmp SplitKeys,0
        je CellColumn
        add di,160              ; Stock VAIO split follows all 25 rows.
        cmp NativeVideo,0
        je CellColumn
        mov di,SystemCell
CellColumn:
        mov al,dh
        xor ah,ah
        dec ax
        shl ax,1
        add di,ax
        pop ax
        clc
        ret
CellBad:
        stc
        ret

        public SCRINP,SCROUT,SCRATR
SCRINP:
        push di
        push bx
        push cx
        xor cl,cl
        call Cell
        jc ScrChar
        MapVideo
        mov cl,es:[di]
        UnmapVideo
ScrChar:
        xor ax,ax
        mov al,cl
        or al,al
        jnz GotChar
        mov al,' '
GotChar:
        pop cx
        pop bx
        pop di
        ret
SCRATR:
        push ax
        push dx
        push di
        push cx
        mov dh,al
        mov dl,bl
        mov ch,70h
        call Cell
        jc ScrColor
        MapVideo
        mov ch,es:[bx+di]
        UnmapVideo
ScrColor:
        mov bl,ch
        mov cl,4
        mov ah,bl
        shr bl,cl
        mov al,bl
        and al,7
        mov bx,offset CSEG:Colors
        xlat cs:[bx]
        test ah,4
        jz ReadColor
        shl al,cl
ReadColor:
        mov bl,al
        pop cx
        xor bh,bh
        pop di
        pop dx
        pop ax
        ret
SCROUT:
        push ax
        push bx
        push si
        push di
        call Cell
        jc ScrWriteDone
        xor ah,ah
        mov si,ax
        MapVideo
        mov es:[di],si
        mov ax,VAAttr
        mov es:[bx+di],ax
        UnmapVideo
ScrWriteDone:
        pop di
        pop si
        pop bx
        pop ax
        clc
        ret

        public CLRSCN,CLREOL
CLRSCN:
        push dx
        mov dx,0101h
        cmp al,2
        jne ClearRow
        mov dl,WDOTOP
ClearRow:
        call CLREOL
        inc dl
        cmp al,2
        je ClearWindow
        cmp dl,LINCNT
        jbe ClearRow
        jmp short ClearDone
ClearWindow:
        cmp dl,WDOBOT
        jbe ClearRow
ClearDone:
        pop dx
        jmp SCNCLR
CLREOL:
        push ax
        push bx
        push cx
        push di
        call Cell
        jc BlankDone
        mov cx,81
        sub cl,dh
        MapVideo
        push cx
        push di
        mov ax,20h
        rep stosw
        pop di
        pop cx
        add di,bx
        mov ax,VAAttr
        rep stosw
        UnmapVideo
BlankDone:
        pop di
        pop cx
        pop bx
        pop ax
        ret

; AX source, BX destination, CH columns and CL rows. Copy overlapping
; rectangles in address order, including attributes. Map one row at a time.
        public SCROLL
SCROLL:
        push ax
        push bx
        push cx
        push dx
        push si
        push di
        push bp
        ; Reject rectangles that touch the key line or leave the main
        ; window, including partial rows that would spill into the next.
        mov dx,ax
        call ScrollBounds
        jc ScrollReject
        call Cell
        jc ScrollReject
        mov si,di
        mov dx,bx
        call ScrollBounds
        jc ScrollReject
        call Cell
        jc ScrollReject
        mov bp,160
        cmp si,di
        jae ScrollNext
        neg bp
        mov al,cl
        dec al
        mov ah,160
        mul ah
        add si,ax
        add di,ax
        xor ax,ax
        mov al,ch
        dec ax
        shl ax,1
        add si,ax
        add di,ax
        jmp short ScrollNext
ScrollReject:
        jmp ScrollDone
ScrollNext:
        or cl,cl
        jnz ScrollCopy
        jmp ScrollDone
ScrollCopy:
        push si
        push di
        push cx
        MapVideo si
        push ds
        push es
        pop ds
        or bp,bp
        jns ScrollLine
        std
ScrollLine:
        mov cl,ch
        xor ch,ch
        push cx
        push si
        push di
        rep movsw
        pop di
        pop si
        pop cx
        add si,bx
        add di,bx
        rep movsw
        pop ds
        UnmapVideo
        pop cx
        pop di
        pop si
        add si,bp
        add di,bp
        dec cl
        jmp ScrollNext
ScrollBounds:
        push ax
        mov al,dh
        or al,al
        jz RectBad
        add al,ch
        jc RectBad
        cmp al,81
        ja RectBad
        mov al,dl
        or al,al
        jz RectBad
        add al,cl
        jc RectBad
        cmp al,LINCNT           ; Exclusive end: reserved key row stays untouched.
        ja RectBad
        pop ax
        clc
        ret
RectBad:
        pop ax
        stc
        ret
ScrollDone:
        pop bp
        pop di
        pop si
        pop dx
        pop cx
        pop bx
        pop ax
        ret

        public CSRDSP
CSRDSP:
        push ax
        push dx
        cmp ShadowVideo,0
        jne CursorDone
        mov QuietVideo,0
        mov dh,CSRX
        mov dl,CSRY
        sub dx,0101h
        cmp NativeVideo,0
        jne NativeCursor
        push ax
        mov ah,8
        int 83h
        pop ax
        or al,al
        mov ax,2500h
        jz SetCursor
        test byte ptr CSRSHP+1,20h
        jnz SetCursor
        mov al,13h
SetCursor:
        int 83h
CursorDone:
        pop dx
        pop ax
        ret
NativeCursor:
        push bx
        push cx
        mov bx,2
        cmp dh,79               ; Logical column 81 is pending wrap.
        jbe NativeCursorY
        mov dh,79
NativeCursorY:
        mov cl,ScreenRows
        sub cl,2
        cmp dl,cl
        jbe NativeCursorShow
        mov dl,cl               ; No main cursor on the separate key row.
        jmp short NativeCursorCall
NativeCursorShow:
        or al,al
        jz NativeCursorCall
        test byte ptr CSRSHP+1,20h
        jnz NativeCursorCall
        inc bx
NativeCursorCall:
        call ClientCall
        pop cx
        pop bx
        jmp short CursorDone

; Read the primitive VA keyboard queue. DOS CON expands function keys
; to shell commands before an application can see their scan codes.
        public KEYINP,POLLEV
PeekKey:
        ; Redirected reads use the DOS stream in GIOKYB.
        cmp FileIn,0
        je SenseVA
        stc
        ret
SenseVA:
        mov ah,0ah
        int 82h
        ret
KEYINP:
        call PeekKey
        jc NoKey
        mov ah,9
        int 82h
        xor cx,cx
        cmp ah,62h
        jb EditorKey
        cmp ah,6bh
        ja AsciiKey
        mov al,ah
        sub al,62h-20h
        mov ah,80h
        jmp short Extended
EditorKey:
        cmp ah,38h
        jb AsciiKey
        cmp ah,3eh
        ja AsciiKey
        push bx
        mov al,ah
        mov bx,offset CSEG:EditScans-38h
        xlat cs:[bx]
        pop bx
        jmp short Control
; Ins, Del, Up, Left, Right, Down, Home
EditScans db 12h,20h,1eh,1dh,1ch,1fh,0bh
AsciiKey:
        cmp al,3
        je Control
        cmp al,13h
        je Control
        xor ah,ah
        or al,al
        ret
Control:
        mov ah,0ffh
Extended:
        test sp,sp
        stc
        ret
NoKey:
        xor ax,ax
        ret
POLLEV:
        call PeekKey
        sbb al,al
        not al
        or al,EVENT
        mov EVENT,0
        ret

        public INKMAP,INFMAP
; Map keystrokes to values for INKEY$
;
; INPUT
;	FLAGS		ZF=1 (?) Impossible
;			ZF=0, CF=0 One-byte character key or IBM scan code
;			ZF=0, CF=1 (?) Special key sequence (e.g. ^Break)
;	AX, DX		Keystroke, in format similar to KEYINP output (?)
; OUTPUT
;	FLAGS		ZF=1 Discard keystroke
;			ZF=0 CF=0 Return keystroke as 1 byte
;			ZF=0 CF=1 Return keystroke as 2 bytes
;	AX		Mapped keystroke
;
INKMAP:	JC	INKZAP
	CMP	AL,0FEH
	CLC
	JNZ	INKSNG
	MOV	AX,DX
	TEST	SP,SP
	STC
	RET
INKZAP:	CMP	SP,SP
INKSNG:	RET

; Map keystrokes to values for (?) purposes other than INKEY$
;
; INPUT
;	FLAGS		ZF=1 (?) Impossible
;			ZF=0, CF=0 One-byte character key or IBM scan code
;			ZF=0, CF=1 (?) Special key sequence (e.g. ^Break)
;	AX, DX		Keystroke, in format similar to KEYINP output (?)
; OUTPUT
;	FLAGS		ZF=1 Discard keystroke
;			ZF=0 CF=0 Return keystroke as 1 byte
;			ZF=0 CF=1 Return keystroke as 2 bytes
;	AX		Mapped keystroke
;
INFMAP:	CALL	INKMAP
	JNC	INFNDB
	CMP	SP,SP
INFNDB:	RET

; Translate a BIOS key for the line editor. AL=FEh carries its scan code
; in DL. Return AX in screen-driver form, or ZF set for an unbound key.
PUBLIC EditKey
EditKey:
        CMP     AL,1BH
        JNE     EditScan
        MOV     AX,0FF15H       ; Esc deletes the logical line.
        JMP     SHORT EditKeyDone
EditScan:
        CMP     AL,0FEH
        JNE     EditKeyDone
        CMP     DL,73H          ; Ctrl-Left through Ctrl-Home
        JB      EditUnused
        CMP     DL,77H
        JA      EditUnused
        PUSH    BX
        MOV     AL,DL
        MOV     BX,OFFSET EditCodes-73H
        XLAT    CS:[BX]
        POP     BX
        OR      AL,AL
        JZ      EditUnused
        MOV     AH,0FFH
EditKeyDone:
        TEST    SP,SP
        RET
EditUnused:
        CMP     SP,SP
        RET
EditCodes DB 2,6,5,0,12D       ; Word left/right, truncate, unbound, clear

; Map control character for editing
;
; INPUT
;	AX		Control character
; OUTPUT
;	FLAGS		ZF=1 ignore character
;			ZF=0 do not ignore
;	AX		Mapped control character to process
;
; REGISTERS AFFECTED
;
PUBLIC	EDTMAP
EDTMAP:	CMP	AX,001FH
	JA	NOEDF
	PUSH	AX
	PUSH	CX
	CMP	AL,0FH
	MOV	CL,AL
	JA	EDTM1X
	MOV	AX,0111111111101100B	; Ask to specially handle ^B, ^C,
	JMP	SHORT TSTEDF		; ^E...^N
EDTM1X:	SUB	CL,10H
	MOV	AX,1111100000010100B	; Ask to specially handle ^R, ^T,
	JMP	SHORT TSTEDF		; ^[...^_

; Map control character for printing
;
; INPUT
;	AX		Control character
; OUTPUT
;	FLAGS		ZF=1 ignore character
;			ZF=0 do not ignore
;	AX		Mapped control character to process
;
; REGISTERS AFFECTED
;
PUBLIC	PRTMAP
PRTMAP:	CMP	AX,001FH
	JA	NOEDF
	PUSH	AX
	PUSH	CX
	CMP	AL,0FH
	MOV	CL,AL
	JA	PRTM1X
	MOV	AX,0011111010000000B	; Ask to specially handle ^G, ^I, ^J,
	JMP	SHORT TSTEDF		; ^K, ^L, ^M
PRTM1X:	SUB	CL,10H
	MOV	AX,1111000000000000B	; Ask to specially handle ^\, ^], ^^,
TSTEDF:	INC	CX			; ^_
	SHR	AX,CL
	POP	CX
	POP	AX
	JNC	NOEDF
MAPEDF:	MOV	AH,0FFH
NOEDF:	TEST	SP,SP
	RET

; Set the shape of the cursor
; (?) This will likely be followed shortly by a call to CSRDSP
;
; INPUT
;	AH		Whether the 3rd parameter to LOCATE is given ---
;			-1 means yes, 0 means no
;	AL		3rd parameter to LOCATE (cursor visibility)
;	BH		Whether the 4th parameter to LOCATE is given
;	BL		4th parameter to LOCATE (cursor start scan line)
;	CH		Whether the 5th parameter to LOCATE is given
;	CL		5th parameter to LOCATE (cursor stop scan line)
; OUTPUT
;	FLAGS		CF=0 Success
;			CF=1 Error
; REGISTERS AFFECTED
;	AX, BX, CX, DX (?)
;
PUBLIC	CSRATR
CSRATR:	MOV	DX,CSRSHP
	TEST	AH,AH
	JZ	CSATSL
	CMP	AL,1
	SBB	AL,AL
	AND	AL,00100000B
	AND	DH,10011111B
	OR	DH,AL
CSATSL:	TEST	BH,BH
	JZ	CSABSL
	CMP	BL,00011111B
	JA	CSAERR
	AND	DH,11100000B
	OR	DH,BL
CSABSL:	TEST	CH,CH
	JZ	CSASET
	CMP	CL,00011111B
	JA	CSAERR
	AND	DL,11100000B
	OR	DL,CL
CSASET:	MOV	CSRSHP,DX
	CLC
	RET
CSAERR:	STC
	RET
PUBLIC	PEKFLT
PEKFLT:	TEST	SP,SP
	RET

; Filter a POKE operation
;
; INPUT
;	ES:DX		Address to poke
;	AL		Value to poke
; OUTPUT
;	FLAGS		ZF=0 Go ahead and do the actual POKE
;			ZF=1 Do not do the actual POKE
; REGISTERS AFFECTED
;	DI (?)
;
PUBLIC	POKFLT
POKFLT:	TEST	AL,AL			; MS-DOS v1.25 DONKEY.BAS uses
	JNZ	POKOK			;	975 DEF SEG: POKE 106,0
	CMP	DX,106D			; to stop any ongoing expansion of
	JNZ	POKOK			; of function keys & Alt- keys ---
	PUSH	AX			; map it to a call to SFTOFF; (?) also
	MOV	AX,ES			; do the actual POKE for good measure
	MOV	DI,DS
	CMP	AX,DI
	POP	AX
	JNZ	POKOK
	CALL	SFTOFF
POKOK:	TEST	SP,SP
	RET
PUBLIC	LCPY
LCPY:	CLC
	RET

; Say how to lay out the function key display
;
; INPUT
;
; OUTPUT
;	DS:[BX]		Number of function keys to display; number of
;			characters from each function key macro to display;
;			index of first function key to display
;
PUBLIC	FKYFMT
FKYFMT:	MOV	BX,OFFSET FKEY40
	CMP	CRTWID,80D
	JB	FKYFM2
	MOV	BX,OFFSET FKEY80
FKYFM2:	RET

PUBLIC	FKYADV
FKYADV:	JZ	LABON
	CMP	CRTWID,80D
	JNB	LABOFF
	XOR	BYTE PTR FKEY40+2,1 XOR 6
	CMP	BYTE PTR FKEY40+2,1
	RET
LABOFF:	CMP	SP,SP
	RET
LABON:	TEST	SP,SP
	RET

PUBLIC	GETFBC
GETFBC:	JC	GETFBG
	MOV	AL,TXTFGC
	MOV	BL,TXTBGC
	RET
GETFBG:	MOV	AL,FORCLR
	MOV	BL,BAKCLR
	RET
PUBLIC	MAPSUP
MAPSUP:	MOV	CH,1
	RET

        .radix 10
; DOS idle interrupt gives resident software time while waiting. The
; minute-relative clock wraps at 6000 hundredths, including at midnight.
        public SleepWait
; DX = seconds (-1 for a key only), DS:BX points to the break flag.
SleepWait:
        mov si,dx
        call Clock
        mov di,ax
WaitLoop:
        cmp byte ptr [bx],0
        jne Wake

        call SenseVA            ; SLEEP wakes on a key even with redirected stdin.
        jnc Wake
        int 28h
        cmp si,-1
        je WaitLoop
        call Clock
        sub ax,di
        jnc Elapsed
        add ax,6000
Elapsed:
        cmp ax,100
        jb WaitLoop
        add di,100
        cmp di,6000
        jb Tick
        sub di,6000
Tick:   dec si
        jnz WaitLoop
Wake:   ret
Clock:  mov ah,2ch
        int 21h
        mov al,100
        mul dh
        xor dh,dh
        add ax,dx
        ret

        public SETFBC,SETCLR
SETFBC:
        jc GrColor
        mov TXTFGC,al
        mov TXTBGC,bl
        push ax
        push bx
        push cx
        ; Mode 1 has one GRB color against black, plus reverse video.
        ; Exchange the red and green bits of the PC BGR index.
        and al,7
        mov ah,0
        jnz HaveColor
        mov al,bl
        and al,7
        mov ah,4
HaveColor:
        mov bx,offset CSEG:Colors
        xlat cs:[bx]
        mov cl,4
        shl al,cl
        or al,ah
        mov byte ptr VAAttr,al
        pop cx
        pop bx
        pop ax
        ret
Colors  db 0,1,4,5,2,3,6,7
GrColor:
        mov FORCLR,al
        mov BAKCLR,bl
        ret
SETCLR:
        pushf
        cld
        mov si,bx
        xor cx,cx
        lodsb
        cmp al,2
        ja CLRERR
        or al,al
        jz CLRERR
        mov cl,al
	LODSW				; We are in SCREEN 0; first get
	TEST	AL,AL			; FOREGROUND
	MOV	AL,AH
	JNZ	CLRFGC
	MOV	AL,TXTFGC
CLRFGC:	XCHG	BX,AX			; Get BACKGROUND
	DEC	CX
	JZ	CLRBG1
	LODSW
	TEST	AL,AL
	MOV	AL,AH
	JNZ	CLRBG2
CLRBG1:	MOV	AL,TXTBGC
CLRBG2:	XCHG	BX,AX			; Check foreground & background
	CMP	AL,1FH			; colours for sanity
	JA	CLRERR
	CMP	BL,0FH
	JA	CLRERR
	CLC				; Set foreground & background
	CALL	SETFBC			; colours for text

        popf
        clc
        ret
CLRERR:
        popf
        stc
        ret
        public GRPSIZ,SWIDTH,SCRSTT
GRPSIZ:
        xor cx,cx
        xor dx,dx
        ret
SWIDTH:
        cmp al,80
        jne ModeError
        cmp cl,LINCNT
        jne ModeError
        clc
        ret
SCRSTT:
        cmp byte ptr [bx],1
        jne ModeError
        cmp byte ptr [bx+2],0
        jne ModeError
        clc
        ret
ModeError:
        stc
        ret

GETHED:
        mov bx,offset CSEG:OEMHED
        cmp bx,bx
        ret
OEMHED db "Microsoft GW-BASIC for PC-88VA (text mode)",0

; The text target has no pixel planes. Reject graphics operations
; before they can reach a PC video adapter.
        public FETCHC,STOREC,NSETCX,LEFTC,RIGHTC,MAPXYC
        public GETHED,TUPC,UPC,SCALXY,GTASPC,PNTINI,SCANL,SCANR
        public READC,SETC,PIXSIZ,EgaSprite,PGINIT,NREAD,NWRITE
        public TDOWNC,DOWNC,CopyPage,PaletteWrite,DacWrite
FETCHC:
STOREC:
NSETCX:
LEFTC:
RIGHTC:
MAPXYC:
TUPC:
UPC:
SCALXY:
GTASPC:
PNTINI:
SCANL:
SCANR:
READC:
SETC:
PIXSIZ:
EgaSprite:
PGINIT:
NREAD:
NWRITE:
TDOWNC:
DOWNC:
CopyPage:
PaletteWrite:
DacWrite:
        jmp FCERR
        public SETATR,PaletteSize,PaletteReset
SETATR:
        stc
        ret
PaletteSize:
        xor cx,cx
PaletteReset:
        ret
        public SNDLPT,EchoLpt,ToggleMotor,SetMotor
        public DONOTE,NoteGap,SetTimerTicks,RDPEN,RDTRIG,RDSTIK
        public SETCBF,INICOM,STACOM,RECCOM,SNDCOM,TRMCOM
SNDLPT:
        mov ah,1
        ret
SETCBF:
        xor dx,dx
        ret
INICOM:
STACOM:
RECCOM:
SNDCOM:
        mov ah,6
        ret
RDPEN:
RDSTIK:
        xor bx,bx
RDTRIG:
        xor al,al
        ret
SetTimerTicks:
        or bx,bx
        jnz TimerError
        or dx,dx
        jz TimerDone
TimerError:
        jmp FCERR
TimerDone:
TRMCOM:
EchoLpt:
ToggleMotor:
SetMotor:
DONOTE:
NoteGap:
        clc
        ret
CSEG ends
SSEG segment stack 'STACKSG'
        db 128 dup (?)
SSEG ends
        end
