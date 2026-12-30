/* DOS startup and built-in keyboard help.
 * Derived from Kilo. Copyright (c) 2016 Salvatore Sanfilippo.
 * Copyright (c) 2026 tsupplis. See EDITLIC.TXT. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <io.h>
#include "fsave.h"
#include "screen.h"

#include "editor.h"

static const char *lines[] = {
    "KEDIT Help  -  NEC PC-88VA",
    "KEDIT [file]     Open or create a Shift-JIS text file",
    "Ctrl-B / Right  Move left / right one character",
    "Up / Down       Move one display row",
    "Ctrl-A / E      Line start / end",
    "Ctrl-P / W      Page up / down",
    "Return          Split line",
    "BS or Left      Delete preceding character",
    "Ctrl-D or Del   Delete at cursor",
    "Ctrl-N          Mark selection, then move",
    "Ctrl-G          Cancel prompt or selection",
    "Ctrl-C / X / V  Copy / cut / paste",
    "Ctrl-U          Undo",
    "Ctrl-F          Find, arrows visit matches, Return accepts",
    "F3 / F4         Next / previous match, F5 toggles case in search",
    "Ctrl-R          Replace all",
    "Ctrl-O          Open file",
    "Ctrl-S / F2     Save / save as",
    "Ctrl-Q          Quit (twice to discard changes)",
    "Lines wrap on screen. Saving converts LF to CRLF."
};
#define COUNT (sizeof(lines) / sizeof(lines[0]))

void editorHelp(void)
{
    int row, key;
    const char *s;
    for (row = 0; row < E.height + 2; ++row) {
        s = (unsigned)row < COUNT ? lines[row] : (const char *)"";
        if (row == E.height + 1)
            s = "Ctrl-G or F1 to return";
        screenLine(row, s, strlen(s), row == 0 ? 0x70 : 7, 0, 0);
    }
    screenCursor(row - 1, 0);
    do {
        key = editorReadKey();
    } while (key != ESC_KEY && key != HELP_KEY);
}

int main(int argc, char **argv)
{
    unsigned i;
    if (argc == 2 && !strcmp(argv[1], "/?")) {
        for (i = 0; i < COUNT; ++i)
            puts(lines[i]);
        return 0;
    }
    if (argc > 2 || (argc == 2 && !validName(argv[1]))) {
        fputs("KEDIT: Invalid parameter.\n", stderr);
        return 1;
    }
    if (!editorOpen(argc == 2 ? argv[1] : "", 1)) {
        fputs("KEDIT: Cannot load complete text file.\n", stderr);
        return 1;
    }
    if (!isatty(0) || !isatty(1) || !screenOpen(&E.height, &E.width)) {
        fputs("KEDIT: PC-88VA text console required.\n", stderr);
        return 1;
    }
    editorLoop();
    screenClose();
    return 0;
}
