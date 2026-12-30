/* $Header: /nw/tony/src/stevie/src/RCS/misccmds.c,v 1.14 89/08/06 09:50:17 tony Exp $
 *
 * Various routines to perform specific editing operations or return
 * useful information about the file.
 */

#include "stevie.h"

static	void	openfwd(), openbwd();

extern	bool_t	did_ai;

/*
 * opencmd
 *
 * Add a blank line above or below the current line.
 */

void
opencmd(dir, can_ai)
int	dir;
int	can_ai;			/* if true, consider auto-indent */
{
	if (dir == FORWARD)
		openfwd(can_ai);
	else
		openbwd(can_ai);
}

static void
openfwd(can_ai)
int	can_ai;
{
	register LINE	*l;
	LPTR	*next;
	register uchar	*s;	/* string to be moved to new line, if any */
	int	newindex = 0;	/* index of the cursor on the new line */

	/*
	 * If we're in insert mode, we need to move the remainder of the
	 * current line onto the new line. Otherwise the new line is left
	 * blank.
	 */
	if (State == INSERT || State == REPLACE)
		s = &Curschar->linep->s[Curschar->index];
	else
		s = (uchar *)"";

	if ((next = nextline(Curschar)) == NULL)	/* open on last line */
		next = Fileend;

	/*
	 * By asking for as much space as the prior line had we make sure
	 * that we'll have enough space for any auto-indenting.
	 */
	if ((l = newline(strlen(Curschar->linep->s) + SLOP)) == NULL)
		return;

	if (can_ai && P(P_AI) /* && !anyinput() */) {
		uchar	*p;

		/*
		 * Copy prior line, and truncate after white space
		 */
		strcpy(l->s, Curschar->linep->s);

#ifdef KANJI
		p = l->s;
		while (*p == ' ' || *p == TAB || *p == KS1 && p[1] == KS2) {
			if (*p == KS1)
				p++;
			p++;
		}
#else
		for (p = l->s; *p == ' ' || *p == TAB; p++)
			;
#endif
		if (State == INSERT || State == REPLACE)
			if (p > l->s + Curschar->index)
				p = l->s + Curschar->index;

		strcpy(p, s);		/* copy string to new line */
		newindex = p - l->s;

		/*
		 * If we just did an auto-indent and have no trailing part,
		 * then we didn't type anything on the prior line and it
		 * should be truncated.
		 */
		if (did_ai)
			Curschar->linep->s[0] = NUL;

		did_ai = TRUE;
	} else if (*s != NUL)
		strcpy(l->s, s);		/* copy string to new line */

	/* truncate current line at cursor */
	if (State == INSERT || State == REPLACE)
		*s = NUL;

	Curschar->linep->next = l;	/* link neighbors to new line */
	next->linep->prev = l;

	l->prev = Curschar->linep;	/* link new line to neighbors */
	l->next = next->linep;

	if (next == Fileend)			/* new line at end */
		l->num = Curschar->linep->num + LINEINC;

	else if ((l->prev->num) + 1 == l->next->num)	/* no gap, renumber */
		renum();

	else {					/* stick it in the middle */
		unsigned long	lnum;
		lnum = ((long)l->prev->num + (long)l->next->num) / 2;
		l->num = lnum;
	}

	/*
	 * Get the cursor to the start of the line, so that 'Cursrow'
	 * gets set to the right physical line number for the stuff
	 * that follows...
	 */
	Curschar->index = 0;
	cursupdate();

	/*
	 * If we're doing an open on the last logical line, then
	 * go ahead and scroll the screen up. Otherwise, just insert
	 * a blank line at the right place. We use calls to plines()
	 * in case the cursor is resting on a long line.
	 */
	if (Cursrow + plines(Curschar) == (Rows - 1))
		scrollup(1);
	else
		s_ins(Cursrow+plines(Curschar), 1);

	*Curschar = *nextline(Curschar);	/* cursor moves down */
	Curschar->index = newindex;

	updatescreen();		/* because Botchar is now invalid... */

	cursupdate();		/* update Cursrow before insert */

	CHANGED;		/* needed here - Junn */
}

static void
openbwd(can_ai)
int	can_ai;
{
	register LINE	*l;
	LINE	*prev;
	int	newindex = 0;

	prev = Curschar->linep->prev;

	if ((l = newline(strlen(Curschar->linep->s) + SLOP)) == NULL)
		return;

	Curschar->linep->prev = l;	/* link neighbors to new line */
	prev->next = l;

	l->next = Curschar->linep;	/* link new line to neighbors */
	l->prev = prev;

	if (can_ai && P(P_AI) /* && !anyinput() */) {
		uchar	*p;

		/*
		 * Copy current line, and truncate after white space
		 */
		strcpy(l->s, Curschar->linep->s);

#ifdef KANJI
		p = l->s;
		while (*p == ' ' || *p == TAB || *p == KS1 && p[1] == KS2) {
			if (*p == KS1)
				p++;
			p++;
		}
#else
		for (p = l->s; *p == ' ' || *p == TAB ;p++)
			;
#endif
		*p = NUL;
		newindex = p - l->s;

		did_ai = TRUE;
	}

	Curschar->linep = Curschar->linep->prev;
	Curschar->index = newindex;

	if (prev == Filetop->linep)		/* new start of file */
		Filemem->linep = l;

	renum();	/* keep it simple - we don't do this often */

	cursupdate();			/* update Cursrow before insert */
	if (Cursrow != 0)
		s_ins(Cursrow, 1);		/* insert a physical line */

	updatescreen();

	CHANGED;		/* needed here - Junn */
}

int
cntllines(pbegin,pend)
register LPTR	*pbegin, *pend;
{
	register LINE	*lp;
	int	lnum = 1;

	for (lp = pbegin->linep; lp != pend->linep ;lp = lp->next)
		lnum++;

	return(lnum);
}

/*
 * plines(p) - return the number of physical screen lines taken by line 'p'
 */
int
plines(p)
LPTR	*p;
{
	register int	col = 0;
	register uchar	*s;

	s = p->linep->s;

	if (*s == NUL)		/* empty line */
		return 1;

	for (; *s != NUL ;s++) {
#ifdef KANJI
		if (isKanji(*s)) {
			s++;
			col += (col == Columns - 1)? 3: 2;
		} else
#endif
		if ( *s == TAB && !P(P_LS))
			col += P(P_TS) - (col % P(P_TS));
		else
			col += chars[(unsigned)(*s & 0xff)].ch_size;
	}

	/*
	 * If list mode is on, then the '$' at the end of
	 * the line takes up one extra column.
	 */
	if (P(P_LS))
		col += 1;
	/*
	 * If 'number' mode is on, add another 8.
	 */
	if (P(P_NU))
		col += 8;

	return ((col + (Columns-1)) / Columns);
}

void
fileinfo()
{
	extern	int	numfiles, curfile;
	register long	l1, l2;

	if (bufempty()) {
		l1 = 0;
		l2 = 1;			/* don't div by zero */
	} else {
		l1 = cntllines(Filemem, Curschar);
		l2 = cntllines(Filemem, Fileend) - 1;
	}

	if (numfiles > 1)
#ifdef V6FORMAT
		smsg("\"%s\"%s line %D of %D --%D%%-- (file %d of %d)",
#else
		smsg("\"%s\"%s line %ld of %ld --%ld%%-- (file %d of %d)",
#endif
			(Filename != NULL) ? Filename : (uchar *)"No File",
			Changed ? " [Modified]" : "",
			l1, l2, (l1 * 100)/l2,
			curfile+1, numfiles);
	else
#ifdef V6FORMAT
		smsg("\"%s\"%s line %D of %D --%D%%--",
#else
		smsg("\"%s\"%s line %ld of %ld --%ld%%--",
#endif
			(Filename != NULL) ? Filename : (uchar *)"No File",
			Changed ? " [Modified]" : "",
			l1, l2, (l1 * 100)/l2);
}

/*
 * gotoline(n) - return a pointer to line 'n'
 *
 * Returns a pointer to the line above the start of the file if n is zero, or
 * beyond the end of the file.
 */
LPTR *
gotoline(n)
register int	n;
{
	static	LPTR	l;

	l.index = 0;

	if ( n == 0 )
		l = *prevline(Fileend);
	else {
		LPTR	*p;

		for (l = *Filemem; --n > 0 ;l = *p)
			if ((p = nextline(&l)) == NULL)
				return (LPTR *) NULL;
	}
	return &l;
}

void
inschar(c)
int	c;
{
	register uchar	*p, *pend;

#ifdef KANJI
	int	n = (c & 0xff00)? 2: 1;

	/* make room for the new char. */
	if ( ! canincrease(n) )
		return;

	if (State != REPLACE) {
		p = &Curschar->linep->s[Curschar->linep->size - 1];
		pend = &Curschar->linep->s[Curschar->index];
		for (; p > pend ;p--)
			*p = *(p-n);
		if (n == 2) {
			*p++ = (c >> 8) & 0xff;
			*p = c & 0xff;
		} else {
			*p = c;
		}
	} else {	/* replace mode */
		/*
		 * Once we reach the end of the line, we are effectively
		 * inserting new text, so make sure the string terminator
		 * stays out there.
		 */
		p = &Curschar->linep->s[Curschar->index];
		if (*p == NUL) {
			p[n] = NUL;
			if (n == 2) {
				*p++ = (c >> 8) & 0xff;
				*p = c & 0xff;
			} else {
				*p = c;
			}
		} else if (isKanji(*p)) {	/* kanji */
			if (n == 2) {
				*p++ = (c >> 8) & 0xff;
				*p = c & 0xff;
			} else {
				*p++ = c;
				*p = ' ';	/* pad with space */
			}
		} else {
			if (n == 2) {
				*p++ = (c >> 8) & 0xff;
				if (*p == NUL)
					p[1] = NUL;
				else if (isKanji(*p))
					p[1] = ' ';
				*p = c & 0xff;
			} else {
				*p = c;
			}
		}
	}

#else

	/* make room for the new char. */
	if ( ! canincrease(1) )
		return;

	if (State != REPLACE) {
		p = &Curschar->linep->s[Curschar->linep->size - 1];
		pend = &Curschar->linep->s[Curschar->index];
		for (; p > pend ;p--)
			*p = *(p-1);
		*p = c;

	} else {	/* replace mode */
		/*
		 * Once we reach the end of the line, we are effectively
		 * inserting new text, so make sure the string terminator
		 * stays out there.
		 */
		if (gchar(Curschar) == NUL)
			Curschar->linep->s[Curschar->index+1] = NUL;
		pchar(Curschar, c);
	}

#endif

	/*
	 * If we're in insert mode and showmatch mode is set, then
	 * check for right parens and braces. If there isn't a match,
	 * then beep. If there is a match AND it's on the screen, then
	 * flash to it briefly. If it isn't on the screen, don't do anything.
	 */
	if (!anyinput() && P(P_SM) && State == INSERT
				&& (c == ')' || c == '}' || c == ']')) {
		LPTR	*lpos, csave;

		if ((lpos = showmatch()) == NULL)	/* no match, so beep */
			beep();
		else if (LINEOF(lpos) >= LINEOF(Topchar)) {
			updatescreen();		/* show the new char first */
			csave = *Curschar;
			*Curschar = *lpos;	/* move to matching char */
			cursupdate();
			windgoto(Cursrow, Curscol);
			if (T_CV) toutstr(T_CV, 1);
			delay();		/* brief pause */
			*Curschar = csave;	/* restore cursor position */
			cursupdate();
		}
	}

#ifdef KANJI
	kinc(Curschar);
#else
	inc(Curschar);
#endif
	CHANGED;
}

bool_t
delchar(fixpos)
bool_t	fixpos;		/* if TRUE, fix the cursor position when done */
{
	register int	i;
#ifdef KANJI
	register int	n;
	uchar	*p, *q;
#endif

	/* Check for degenerate case; there's nothing in the file. */
	if (bufempty())
		return FALSE;

	if (lineempty())	/* can't do anything */
		return FALSE;

#ifdef KANJI

	/* Delete the char. at Curschar by shifting everything */
	/* in the line down. */
	n = isKanji(gchar(Curschar))? 2: 1;
	p = Curschar->linep->s;
	for ( i=Curschar->index+n; i < Curschar->linep->size ;i++)
		p[i-n] = p[i];

	/* If we just took off the last character of a non-blank line, */
	/* we don't want to end up positioned at the newline. */
	if (fixpos) {
		if (gchar(Curschar) == NUL
				&& Curschar->index > 0 && State != INSERT) {
			Curschar->index--;
			q = p + Curschar->index;
			while (p < q) {
				if (isKanji(*p))
					p++;
				p++;
			}
			if (p > q)
				Curschar->index--;
		}
	}

#else

	/* Delete the char. at Curschar by shifting everything */
	/* in the line down. */
	for ( i=Curschar->index+1; i < Curschar->linep->size ;i++)
		Curschar->linep->s[i-1] = Curschar->linep->s[i];

	/* If we just took off the last character of a non-blank line, */
	/* we don't want to end up positioned at the newline. */
	if (fixpos) {
		if (gchar(Curschar)==NUL && Curschar->index>0 && State!=INSERT)
			Curschar->index--;
	}

#endif

	CHANGED;

	return TRUE;
}


void
delline(nlines, can_update)
int	nlines;
bool_t	can_update;
{
	register LINE	*p, *q;
	int	doscreen;		/* if true, update the screen */

	doscreen = can_update;
	/*
	 * There's no point in keeping the screen updated if we're
	 * deleting more than a screen's worth of lines.
	 */
	if (nlines > (Rows - 1) && can_update) {
		doscreen = FALSE;
		/* s_del(Cursrow, Rows-1); bug in original 3.69 - Junn */
		s_del(Cursrow, Rows-1-Cursrow);
					/* flaky way to clear rest of screen */
	}

	while ( nlines-- > 0 ) {

		if (bufempty())			/* nothing to delete */
			break;

		if (buf1line()) {		/* just clear the line */
			Curschar->linep->s[0] = NUL;
			Curschar->index = 0;
			break;
		}

		p = Curschar->linep->prev;
		q = Curschar->linep->next;

		if (p == Filetop->linep) {	/* first line of file so... */
			Filemem->linep = q;	/* adjust start of file */
			Topchar->linep = q;	/* and screen */
		}
		p->next = q;
		q->prev = p;

		clrmark(Curschar->linep);	/* clear marks for the line */

		/*
		 * Delete the correct number of physical lines on the screen
		 */
		if (doscreen)
			s_del(Cursrow, plines(Curschar));

		/*
		 * If deleting the top line on the screen, adjust Topchar
		 */
		if (Topchar->linep == Curschar->linep)
			Topchar->linep = q;

		free(Curschar->linep->s);
		free((char *) Curschar->linep);

		Curschar->linep = q;
		Curschar->index = 0;		/* is this right? */
		CHANGED;

		/* If we delete the last line in the file, back up */
		if ( Curschar->linep == Fileend->linep) {
			Curschar->linep = Curschar->linep->prev;
			/* and don't try to delete any more lines */
			break;
		}
	}
}
