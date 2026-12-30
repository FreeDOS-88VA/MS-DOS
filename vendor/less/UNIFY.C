/* VA Shift-JIS input and output use the same code set. Preserve the
 * parsed character and its trail-byte flags for literal search. */
#include "less.h"

void chunify_cs(char *src, CHARSET *cs, char *dst, CHARSET *out)
{
	int i, n = chlen_cs(src, cs);
	for (i = 0; i < n; i++) {
		dst[i] = src[i];
		out[i] = cs ? cs[i] : ASCII;
	}
	dst[n] = NULCH;
	out[n] = NULLCS;
}

int chisvalid_cs(char *src, CHARSET *cs)
{
	return *src != NULCH || !CSISNULLCS(*cs);
}

/* No conversion between historical JIS revisions on the VA. */
void jis78to90(char *str) {}
