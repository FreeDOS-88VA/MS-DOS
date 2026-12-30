/* $Header: /nw/tony/src/stevie/src/RCS/alloc.c,v 1.5 89/08/06 09:49:22 tony Exp $
 *
 * Various allocation routines and routines returning information about
 * allocated objects.
 */

#include "stevie.h"

uchar *
alloc(size)
unsigned size;
{
	register uchar	*p;	/* pointer to new storage space */

	if ((p = (uchar *) malloc(size)) == NULL) {
		/* there is no more room... */
		emsg("alloc() is unable to find memory!");
	}
	return(p);
}

uchar *
strsave(string)
register uchar	*string;
{
	register uchar	*p;

	if ((p = alloc(strlen(string)+1)) == NULL)
		return NULL;
	return((uchar *)strcpy(p, string));
}

void
screenalloc()
{
#ifndef PC98_VRAM
	int	i;
	register uchar	*p;

	/*
	 * If we're changing the size of the screen, free the old arrays
	 */
	if (Realscreen != NULL) {
		for (i = 0; Realscreen[i]; i++)
			free(Realscreen[i]);
		free((char *)Realscreen);
	}
	if (Nextscreen != NULL) {
		for (i = 0; Nextscreen[i]; i++)
			free(Nextscreen[i]);
		free((char *)Nextscreen);
	}

	Realscreen = (uchar **)malloc((Rows + Rows) * sizeof(uchar *));
	Nextscreen = (uchar **)malloc((Rows + Rows) * sizeof(uchar *));
	if (Realscreen == NULL || Nextscreen == NULL)
		goto cant;

	for (i = 0; i < Rows; i++) {
		if ((p = (uchar *)malloc(Columns + 1)) == NULL)
			goto cant;
		*p = NUL;
		Realscreen[i] = p;
		if ((p = (uchar *)malloc(Columns + 1)) == NULL)
			goto cant;
		*p = NUL;
		Nextscreen[i] = p;
	}
	for (i = Rows; i < Rows + Rows; i++) {
		Realscreen[i] = NULL;
		Nextscreen[i] = NULL;
	}
	return;
cant:
	fprintf(stderr, "Unable to allocate screen memory!\n");
#ifdef FEPCTRL
	if (P(P_FC))
		fep_term();
#endif
	exit(1);
#endif /*PC98_VRAM*/
}

/*
 * Allocate and initialize a new line structure with room for
 * 'nchars'+1 characters. We add one to nchars here to allow for
 * null termination because all the callers would just do it otherwise.
 */
LINE *
newline(nchars)
int	nchars;
{
	register LINE	*l;

	if ((l = (LINE *) alloc(sizeof(LINE))) == NULL)
		return (LINE *) NULL;

	l->s = alloc((unsigned) (nchars+1));	/* the line is empty */
	if (l->s == NULL) {
		free((char *)l);
		return (LINE *) NULL;
	}
	l->s[0] = NUL;
	l->size = nchars + 1;

	l->prev = (LINE *) NULL;	/* should be initialized by caller */
	l->next = (LINE *) NULL;

	return l;
}

/*
 * filealloc() - construct an initial empty file buffer
 */
void
filealloc()
{
	Filemem->linep = newline(0);
	Filetop->linep = newline(0);
	Fileend->linep = newline(0);
	if (Filemem->linep == NULL || Filetop->linep == NULL
					|| Fileend->linep == NULL) {
		fprintf(stderr,"Unable to allocate file memory!\n");
		exit(1);
	}
	Filemem->index = 0;
	Filetop->index = 0;
	Fileend->index = 0;

	Filetop->linep->next = Filemem->linep;	/* connect Filetop to Filemem */
	Filemem->linep->prev = Filetop->linep;

	Filemem->linep->next = Fileend->linep;	/* connect Filemem to Fileend */
	Fileend->linep->prev = Filemem->linep;

	*Curschar = *Filemem;
	*Topchar  = *Filemem;

	Filemem->linep->num = 0;
	Fileend->linep->num = 0xffff;

	clrall();		/* clear all marks */
	u_clear();		/* clear the undo buffer */
}

/*
 * freeall() - free the current buffer
 *
 * Free all lines in the current buffer.
 */
void
freeall()
{
	register LINE	*lp, *xlp;

	for (lp = Filetop->linep; lp != NULL ;lp = xlp) {
		if (lp->s != NULL)
			free(lp->s);
		xlp = lp->next;
		free((char *)lp);
	}

	Curschar->linep = NULL;		/* clear pointers */
	Filetop->linep = NULL;
	Filemem->linep = NULL;
	Fileend->linep = NULL;

	u_clear();
}

/*
 * bufempty() - return TRUE if the buffer is empty
 */
bool_t
bufempty()
{
	return (buf1line() && Filemem->linep->s[0] == NUL);
}

/*
 * buf1line() - return TRUE if there is only one line
 */
bool_t
buf1line()
{
	return (Filemem->linep->next == Fileend->linep);
}

/*
 * lineempty() - return TRUE if the current line is empty
 */
bool_t
lineempty()
{
	return (Curschar->linep->s[0] == NUL);
}

/*
 * endofline() - return TRUE if the given position is at end of line
 *
 * This routine will probably never be called with a position resting
 * on the NUL byte, but handle it correctly in case it happens.
 */
bool_t
endofline(p)
register LPTR	*p;
{
#ifdef KANJI
	register uchar	*s, *t;

	s = p->linep->s;
	t = s + p->index;
	if (*t == NUL)
		return TRUE;
	while (s <= t) {
		if (isKanji(*s))
			s++;
		s++;
	}
	return (*s == NUL);
#else
	return (p->linep->s[p->index] == NUL || p->linep->s[p->index+1] == NUL);
#endif
}
/*
 * canincrease(n) - returns TRUE if the current line can be increased 'n' bytes
 *
 * This routine returns immediately if the requested space is available.
 * If not, it attempts to allocate the space and adjust the data structures
 * accordingly. If everything fails it returns FALSE.
 */
bool_t
canincrease(n)
register int	n;
{
	register int	nsize;
	register uchar	*s;		/* pointer to new space */
	unsigned int	newsize;

	nsize = strlen(Curschar->linep->s) + 1 + n;	/* size required */

	if (nsize <= Curschar->linep->size)
		return TRUE;

	if (nsize > MAXLINE) {
		emsg("Line too long");
#ifdef FEPCTRL
		if ((State == INSERT || State == REPLACE) && P(P_FC))
			fep_off();
#endif
		State = NORMAL;
		return FALSE;
	}

	if (nsize + SLOP > MAXLINE)
		newsize = MAXLINE;
	else
		newsize = (unsigned)(nsize + SLOP);

	/*
	 * Need to allocate more space for the string. Allow some extra
	 * space on the assumption that we may need it soon. This avoids
	 * excessive numbers of calls to malloc while entering new text.
	 */
	if ((s = alloc(newsize)) == NULL) {
		emsg("Can't add anything, file is too big!");
#ifdef FEPCTRL
		if ((State == INSERT || State == REPLACE) && P(P_FC))
			fep_off();
#endif
		State = NORMAL;
		return FALSE;
	}

	Curschar->linep->size = newsize;
	strcpy(s, Curschar->linep->s);
	free(Curschar->linep->s);
	Curschar->linep->s = s;

	return TRUE;
}

#ifdef KANJI
uchar *
mkstr(c)
unsigned int	c;
{
	static	uchar	s[3];

	if (c & 0xff00) {
		s[0] = (c >> 8) & 0xff;
		s[1] = c & 0xff;
		s[2] = NUL;
	} else {
		s[0] = c;
		s[1] = NUL;
	}

	return s;
}
#else
uchar *
mkstr(c)
uchar	c;
{
	static	uchar	s[2];

	s[0] = c;
	s[1] = NUL;

	return s;
}
#endif
