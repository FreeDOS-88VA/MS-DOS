/* PC-88VA ROM editor front end for DOS 4. SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <io.h>
#include <dos.h>
#include "editor.h"

/* INT 98h single-segment interface common to VA and VA2. Reserve a
 * complete segment for each buffer, leaving room for end markers. */
#define LIMIT 0xff00U
static char *text;
static unsigned length;
static int eofmark;
static file_stamp original;

static int load(char *name)
{
    FILE *fp;
    int c, lead = 0, cr = 0;
    unsigned line = 0;
    char byte;

    fs_reset(&original);
    fp = fopen(name, "rb");
    if (!fp) {
        original.size = -1;
        eofmark = 1;
        return errno == ENOENT;
    }
    if (isatty(fileno(fp))) {
        fclose(fp);
        return 0;
    }
    while ((c = getc(fp)) != EOF) {
        byte = (char)c;
        fs_count(&original, &byte, 1);
        if (eofmark || (cr && c != '\n'))
            break;
        cr = 0;
        if (lead) {
            if (!SJIS_TRAIL(c))
                break;
            lead = 0;
        } else if (c == 26) {
            eofmark = 1;
            continue;
        } else if (c == '\r') {
            cr = 1;
            continue;
        } else if (c == '\n') {
            c = 0;
            line = 0;
        } else if (SJIS_LEAD(c))
            lead = 1;
        else if ((c < 32 && c != '\t') || (c >= 127 && (c < 161 || c > 223)))
            break;
        if (length >= LIMIT - 1 || (c && ++line > 254))
            break;
        text[length++] = (char)c;
    }
    /* The ROM expects NUL-terminated rows, including the last one. */
    if (length && text[length - 1])
        text[length++] = 0;
    c = c == EOF && !ferror(fp) && !cr && !lead;
    return fclose(fp) == 0 && c;
}

static int save(char *name)
{
    char tmp[FS_NAME];
    save_result result;
    unsigned i;
    int ok, status;
    FILE *fp = fs_create(tmp, sizeof(tmp), name);
    if (!fp)
        return 0;
    for (i = 0; i < length; ++i) {
        if (text[i])
            putc((unsigned char)text[i], fp);
        else
            fputs("\r\n", fp);
    }
    if (eofmark)
        putc(26, fp);
    ok = !ferror(fp);
    if (fclose(fp) || !ok) {
        unlink(tmp);
        return 0;
    }
    status = fs_commit(tmp, name, &original, &result);
    if (*result.backup)
        printf("Original retained as %s\n", result.backup);
    if (status != SAVE_OK)
        printf("Edited copy retained as %s\n", tmp);
    return status == SAVE_OK;
}

/* DOS also reports NUL and AUX as terminals. Require CON attributes. */
static int console(unsigned handle, unsigned mask)
{
    union REGS r;
    r.x.ax = 0x4400;
    r.x.bx = handle;
    intdos(&r, &r);
    return !r.x.cflag && (r.h.dl & mask) == mask;
}

int main(int argc, char **argv)
{
    union REGS r;
    unsigned seg;
    file_stamp before, after;
    if (argc != 2 || !strcmp(argv[1], "/?") || !validName(argv[1])) {
        puts("EDIT filename   F10: save and exit");
        return argc == 2 && !strcmp(argv[1], "/?") ? 0 : 1;
    }
    r.x.ax = 0x5641;
    r.x.cx = 0xf1;
    int86(0xdc, &r, &r);
    if (r.x.ax != 0x4156 || r.x.bx < 0x1340 ||
        !console(0, 0x81) || !console(1, 0x82)) {
        puts("EDIT: PC-88VA console and BIOSAREA=1340 required.");
        return 1;
    }
    if (_dos_allocmem(0x2000, &seg)) {
        puts("EDIT: Insufficient memory.");
        return 1;
    }
    text = (char *)((unsigned long)seg << 16);
    if (fs_writable(argv[1]) != SAVE_OK || !load(argv[1])) {
        puts("EDIT: Cannot open writable text file. Try KEDIT.");
        return 1;
    }
    fs_reset(&before);
    fs_count(&before, text, length);
    r.x.ax = 0;
    r.x.si = seg;
    r.x.cx = LIMIT;
    r.x.di = seg + 0x1000;
    r.x.dx = 0xffff;
    int86(0x98, &r, &r);
    r.x.ax = 0x100;
    r.x.si = length;
    int86(0x98, &r, &r);
    length = r.x.si;
    r.x.ax = 0x400;
    int86(0x98, &r, &r);
    if (length > LIMIT || (length && text[length - 1])) {
        puts("EDIT: Invalid buffer returned by BIOS.");
        return 1;
    }
    fs_reset(&after);
    fs_count(&after, text, length);
    if (before.size == after.size && before.crc == after.crc && original.size >= 0)
        return 0;
    if (!save(argv[1])) {
        puts("EDIT: Save failed.");
        return 1;
    }
    return 0;
}
