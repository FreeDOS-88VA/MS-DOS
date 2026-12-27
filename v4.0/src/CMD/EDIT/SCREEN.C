/* PC-88VA DOS CON. Leave the function labels alone, even with JFP active. */
#include <dos.h>
#include <string.h>
#include "editor.h"
#include "screen.h"

#define ROWS 24
#define COLS 80
static char previous[ROWS][COLS];
static int sizes[ROWS], starts[ROWS], ends[ROWS], attrs[ROWS];
static unsigned char saved_mode;

static void output(const char *text, unsigned size)
{
    unsigned written;
    _dos_write(1, (void far *)text, size, &written);
}

static int mode(unsigned handle, unsigned function, unsigned char value)
{
    union REGS r;
    r.x.ax = function;
    r.x.bx = handle;
    r.x.dx = value;
    intdos(&r, &r);
    return r.x.cflag ? -1 : r.h.dl;
}

void screenInvalidate(void)
{
    memset(sizes, -1, sizeof(sizes));
}

int screenOpen(int *height, int *width)
{
    int input = mode(0, 0x4400, 0);
    int current = mode(1, 0x4400, 0);
    /* isatty alone also accepts NUL, AUX and other DOS devices. */
    if (input < 0 || (input & 0x81) != 0x81 ||
        current < 0 || (current & 0x82) != 0x82)
        return 0;
    /* Raw output prevents DOS polling for Ctrl-S or Ctrl-C during paint. */
    if (mode(1, 0x4401, (unsigned char)(current | 32)) < 0)
        return 0;
    saved_mode = (unsigned char)current;
    *width = COLS;
    *height = ROWS - 2;
    screenInvalidate();
    output("\033[0m\033*", 6);
    return 1;
}

void screenClose(void)
{
    output("\033[0m\033*", 6);
    mode(1, 0x4401, saved_mode);
}

void screenCursor(int row, int col)
{
    char pos[4];
    pos[0] = 27;
    pos[1] = '=';
    pos[2] = (char)(32 + row);
    pos[3] = (char)(32 + col);
    output(pos, 4);
}

void screenLine(int row, const char *text, int length, int attr, int first, int last)
{
    char line[COLS], buffer[COLS + 32];
    int i, n, reverse = 0, want, width;
    /* Leave the final cell unused to avoid scrolling at the bottom right. */
    int limit = row == ROWS - 1 ? COLS - 1 : COLS;
    if (length > limit)
        length = limit;
    for (i = 0; i < length;) {
        unsigned char c = text[i];
        if (SJIS_LEAD(c) && i + 1 < length && SJIS_TRAIL((unsigned char)text[i+1])) {
            line[i] = c;
            ++i;
            line[i] = text[i];
        } else
            line[i] = (char)((c < 32 || c == 127 || SJIS_LEAD(c)) ? '?' : c);
        ++i;
    }
    if (first < last && last > length && last <= limit) {
        memset(line + length, ' ', last - length);
        length = last;
    }
    if (sizes[row] == length && starts[row] == first && ends[row] == last &&
        attrs[row] == attr && !memcmp(previous[row], line, length))
        return;
    sizes[row] = length;
    starts[row] = first;
    ends[row] = last;
    attrs[row] = attr;
    memcpy(previous[row], line, length);
    screenCursor(row, 0);
    memcpy(buffer, "\033[K", 3);
    n = 3;
    for (i = 0; i < length; i += width) {
        want = attr == 0x70 || (i >= first && i < last);
        if (want != reverse) {
            memcpy(buffer + n, want ? "\033[7m" : "\033[0m", 4);
            n += 4;
            reverse = want;
        }
        width = SJIS_LEAD((unsigned char)line[i]) ? 2 : 1;
        memcpy(buffer + n, line + i, width);
        n += width;
    }
    if (reverse) {
        memcpy(buffer + n, "\033[0m", 4);
        n += 4;
    }
    output(buffer, n);
}

void caseTable(unsigned char *table)
{
    int i;
    for (i = 0; i < 256; ++i)
        table[i] = (unsigned char)(i >= 'a' && i <= 'z' ? i - 32 : i);
}

static int con(int function)
{
    union REGS r;
    r.h.ah = (unsigned char)function;
    intdos(&r, &r);
    return r.h.al;
}

int editorReadKey(void)
{
    int c, t;
    for (;;) {
        c = con(7);
        if (SJIS_LEAD(c)) {
            t = con(7);
            if (SJIS_TRAIL(t))
                return 768 + ((c & 127) << 8) + t;
            continue;
        }
        if (c == 0x80 || c == 0xa0 || c >= 0xfd)
            continue;
        switch (c) {
        case 27:
            if (!con(11))
                return ESC_KEY;
            switch (con(7)) {
            case 'S': return HELP_KEY;
            case 'T': return SAVE_AS;
            case 'U': return FIND_NEXT;
            case 'V': return FIND_PREV;
            case 'W': return TOGGLE_CASE;
            case 'D': return DEL_KEY;
            default: continue;
            }
        case 10: return ARROW_DOWN;
        case 11: return ARROW_UP;
        case 12: return ARROW_RIGHT;
        case 26:
        case CTRL_KEY('A'): return HOME_KEY;
        case CTRL_KEY('B'): return ARROW_LEFT;
        case CTRL_KEY('D'): return DEL_KEY;
        case CTRL_KEY('E'): return END_KEY;
        case CTRL_KEY('G'): return ESC_KEY;
        case CTRL_KEY('N'): return MARK_KEY;
        case CTRL_KEY('P'): return PAGE_UP;
        case CTRL_KEY('U'): return UNDO_KEY;
        case CTRL_KEY('W'): return PAGE_DOWN;
        case 127: return DEL_KEY;
        default: return c;
        }
    }
}
