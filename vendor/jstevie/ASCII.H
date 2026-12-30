/* $Header: /nw/tony/src/stevie/src/RCS/ascii.h,v 1.2 89/03/11 22:42:03 tony Exp $
 *
 * Definitions of various common control characters
 */

#define	NUL	'\0'
#define	BS	'\010'
#define	TAB	'\011'
#define	NL	'\012'
#define	CR	'\015'
#define	ESC	'\033'
#define	DEL	'\177'

#ifdef KANJI

#ifdef SJIS

#define	KS1	0x81
#define	KS2	0x40
#define	BADCH	0xff

#else /*EUC or JIS*/

#define	SS2	0x8e
#define	SS3	0x8f
#define	KS1	0xa1
#define	KS2	0xa1
#define	BADCH	0xff

#endif

#endif

#ifndef Ctrl
#define	Ctrl(x)	((x) & 0x1f)
#endif
