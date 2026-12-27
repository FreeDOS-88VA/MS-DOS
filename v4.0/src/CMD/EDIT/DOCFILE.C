/* Document loading and transactional saving for EDIT. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <io.h>
#include "fsave.h"
#include "screen.h"

#include "editor.h"

/* DOS would silently shorten overlong components. Count 8.3 bytes,
 * allowing a whole CP932 pair even when its trail resembles punctuation. */
int validName(const char *name)
{
    int used = 0, width = 8;
    unsigned char c;
    if (!*name || strlen(name) >= FS_NAME)
        return 0;
    if (name[1] == ':') {
        if (!((*name >= 'A' && *name <= 'Z') || (*name >= 'a' && *name <= 'z')))
            return 0;
        name += 2;
    }
    if (*name == '\\')
        ++name;
    while ((c = *name) != 0) {
        if (!used && width == 8 && c == '.') {
            ++name;
            if (*name == '.')
                ++name;
            if (*name != '\\')
                return 0;
            ++name;
            continue;
        }
        if (SJIS_PAIR(name)) {
            used += 2;
            name += 2;
        } else {
            ++name;
            if (c == '\\' || c == '.') {
                if (!used || (c == '.' && width == 3))
                    return 0;
                width = c == '.' ? 3 : 8;
                used = 0;
            } else {
                if (c <= ' ' || (c >= 0x7f && (c < 0xa1 || c > 0xdf)) ||
                    strchr("\"/:<>|+,;=[]*?", c))
                    return 0;
                ++used;
            }
        }
        if (used > width)
            return 0;
    }
    return used != 0;
}

/* Check complete lines before editing. Orphan leads would change the
 * boundaries of neighbouring characters when rows are joined. */
static int appendLine(const char *line, int len, int eol)
{
    int i;
    if (len > MAX_LINE)
        return 0;
    for (i = 0; i < len; ++i) {
        unsigned char c = line[i];
        if (SJIS_LEAD(c)) {
            ++i;
            if (i == len || !SJIS_TRAIL(line[i]))
                return 0;
        } else if ((c < 32 && c != '\t') || (c >= 0x7f && (c < 0xa1 || c > 0xdf)))
            return 0;
    }
    return editorInsertRow(E.numrows, line ? line : (const char *)"", len, eol);
}

static const char *ending(int eol) { return eol == 2 ? "\r\n" : "\n"; }

static void countRow(file_stamp *stamp, const erow *row)
{
    fs_count(stamp, row->chars, row->size);
    fs_count(stamp, ending(row->eol), row->eol);
}

/* The diagnostic build substitutes a reader that injects a stream error. */
#ifndef READ_BYTE
#define READ_BYTE(stream) getc(stream)
#endif

/* Read bytes in binary mode. Only a final Ctrl-Z is a DOS EOF marker.
 * Refuse embedded NUL/Ctrl-Z instead of offering a truncated file to save. */
int editorOpen(char *filename, int allow_new)
{
    FILE *fp;
    char *line = NULL, *p;
    unsigned cap = 0;
    int len = 0, c, ok = 1, eol;
    strcpy(E.filename, filename);
    E.saved.size = -1;
    if (!*filename)
        return editorInsertRow(0, "", 0, 0);
    fp = fopen(filename, "rb");
    if (!fp)
        return allow_new && errno == ENOENT && editorInsertRow(0, "", 0, 0);
    if (isatty(fileno(fp))) {
        fclose(fp);
        return 0;
    }
    while ((c = READ_BYTE(fp)) != EOF) {
        if (c == 26) {
            E.eofmark = 1;
            ok = READ_BYTE(fp) == EOF;
            break;
        }
        if (!c) {
            ok = 0;
            break;
        }
        if (c == '\n') {
            eol = len && line[len - 1] == '\r' ? 2 : 1;
            if (eol == 2)
                len--;
            if (!appendLine(line, len, eol)) {
                ok = 0;
                break;
            }
            len = 0;
        } else {
            if (len == MAX_LINE + 1) {
                ok = 0;
                break;
            }
            if ((unsigned)len == cap) {
                /* Allow one extra byte for a possible CR before LF. Cap the
                 * allocation before doubling would overflow a 16-bit count. */
                if (!cap)
                    cap = 128;
                else if (cap <= (MAX_LINE + 1U) / 2)
                    cap *= 2;
                else
                    cap = MAX_LINE + 1U;
                p = realloc(line, cap);
                if (!p) {
                    ok = 0;
                    break;
                }
                line = p;
            }
            line[len++] = (char)c;
        }
    }
    if (ferror(fp))
        ok = 0;
    if (fclose(fp))
        ok = 0;
    /* Always materialize the EOF row. Its zero-length ending distinguishes
     * a final newline followed by an empty row from an unterminated line. */
    if (ok)
        ok = appendLine(line, len, 0);
    if (ok) {
        int i;
        /* Fingerprint disk bytes before normalizing rows for editing and saving. */
        fs_reset(&E.saved);
        for (i = 0; i < E.numrows; ++i) {
            countRow(&E.saved, E.row + i);
            if (E.row[i].eol == 1) {
                E.row[i].eol = 2;
                E.needs_crlf = 1;
            }
        }
        if (E.eofmark)
            fs_count(&E.saved, "\032", 1);
    }
    free(line);
    return ok;
}

/* The buffer becomes clean only after the temporary has been closed and
 * installed. Until then E.saved still describes the previous disk version. */
int editorSave(void)
{
    char temporary[FS_NAME];
    file_stamp written;
    /* A retry authorizes only the version seen at the conflict. Consume
     * that authorization here so another disk change needs fresh consent. */
    const file_stamp *expected = E.confirm_save ? &E.observed : &E.saved;
    save_result result;
    FILE *fp;
    int i, status, ok = 1;
    erow *row;
    E.confirm_save = 0;
    if (!E.dirty && !E.needs_crlf && E.saved.size >= 0) {
        strcpy(E.message, "No changes.");
        return 1;
    }
    status = fs_writable(E.filename);
    if (status == SAVE_OK) {
        fp = fs_create(temporary, sizeof(temporary), E.filename);
        if (!fp)
            goto write_error;
        fs_reset(&written);
        for (i = 0; i < E.numrows && ok; ++i) {
            row = &E.row[i];
            ok = fwrite(row->chars, 1, row->size, fp) == (unsigned)row->size;
            if (ok && row->eol)
                ok = fwrite(ending(row->eol), 1, row->eol, fp) == row->eol;
            countRow(&written, row);
        }
        if (E.eofmark) {
            if (putc(26, fp) == EOF)
                ok = 0;
            fs_count(&written, "\032", 1);
        }
        if (ferror(fp))
            ok = 0;
        if (fclose(fp))
            ok = 0;
        if (!ok) {
            unlink(temporary);
            goto write_error;
        }
        status = fs_commit(temporary, E.filename, expected, &result);
        if (status == SAVE_OK) {
            E.saved = written;
            E.needs_crlf = 0;
            E.dirty = 0;
            if (result.backup[0])
                sprintf(E.message, "Saved. Previous: %s", fs_leaf(result.backup));
            else
                strcpy(E.message, "Saved.");
            return 1;
        }
        if (status == SAVE_ERROR || unlink(temporary)) {
            if (result.backup[0])
                sprintf(E.message, "Old:%s Edited:%s", fs_leaf(result.backup), fs_leaf(temporary));
            else
                sprintf(E.message, "Save failed. Edited copy: %s", fs_leaf(temporary));
            return 0;
        }
        if (status == SAVE_CHANGED) {
            E.observed = result.observed;
            E.confirm_save = 1;
            strcpy(E.message, "File exists or changed.");
            return 0;
        }
    }
    if (status == SAVE_NO_PATH)
        return SAVE_OTHER_NAME;
    if (status == SAVE_PROTECTED) {
        strcpy(E.message, "Save failed. Destination is protected.");
        return 0;
    }
write_error:
    strcpy(E.message, "Save failed. Check space and directory permissions.");
    return 0;
}
