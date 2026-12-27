/* SPDX-License-Identifier: MIT
 * PC-88VA port of tsupplis/msdos40-kernel commands/deltree through fb8c489.
 * Keep DOS 4's CDS layout byte-packed (-Zp). */
#include <dos.h>
#include <cds.h>
#include <sysvar.h>
#include <io.h>
#include <direct.h>
typedef unsigned char BYTE;
typedef unsigned short WORD;
#include <msgret.h>
#include <stdlib.h>
#include <string.h>

#include <stddef.h>

enum { usage = 1, bad = 2, failed = 3, confirm = 4, help = 5, deleting = 6 };

#include <vacmd.h>
#include <vapath.h>

static int selected(char *, unsigned);

static int matches(char *spec, int dir_only)
{
    struct find_t ent;
    unsigned err;
    int seen = 0, ok = 1;
    char path[PATHLEN], *name;
    strcpy(path, spec);
    name = leaf(path);
    err = _dos_findfirst(spec, ALLATTR, &ent);
    while (!err) {
        if (strcmp(ent.name, ".") && strcmp(ent.name, "..")) {
            if (!component(ent.name,0)) return 0;
            if ((name-path) + strlen(ent.name) >= PATHLEN) return 0;
            strcpy(name, ent.name);
            seen = 1;
            if ((dir_only && !(ent.attrib & _A_SUBDIR)) ||
                !selected(path, ent.attrib)) ok = 0;
        }
        err = _dos_findnext(&ent);
    }
    return ok && seen && (err == 18 || err == 2);
}

static int quiet;
static int safe_target(char *path, unsigned attr);

static int erase(char *path, unsigned attr)
{
    struct find_t ent;
    unsigned err, len = strlen(path);
    int dir = attr & _A_SUBDIR, ok = 1;
    if (dir) {
        /* Reuse the caller's path buffer. Each level owns its search state. */
        if (len + 4 >= PATHLEN) return 0;
        strcpy(path + len, "\\*.*");
        err = _dos_findfirst(path, ALLATTR, &ent);
        while (!err) {
            if (strcmp(ent.name,".") && strcmp(ent.name,"..")) {
                if (!component(ent.name,0) ||
                    len + 1 + strlen(ent.name) >= PATHLEN) return 0;
                strcpy(path + len + 1,ent.name);
                if (!safe_target(path,ent.attrib) || !erase(path,ent.attrib))
                    ok = 0;
            }
            err = _dos_findnext(&ent);
        }
        path[len] = 0;
        if (!ok || (err != 18 && err != 2)) return 0;
    }
    /* FINFO.ASM rejects the directory bit on a set-attribute request.
     * DOS preserves it while changing the four writable flags. */
    if ((attr & SPECIAL) && _dos_setfileattr(path, attr & _A_ARCH)) return 0;
    if ((dir ? rmdir(path) : unlink(path)) == 0) return 1;
    if (attr & SPECIAL) _dos_setfileattr(path, attr & (SPECIAL | _A_ARCH));
    message(stderr, failed, path, NULL);
    return 0;
}

/* A full field of question marks matches a star in a DOS search.
 * Keep narrower patterns (e.g. ?.*) usable even at the root. */
static int whole_field(char *p, int width)
{
    while (*p == '?') {
        ++p;
        --width;
    }
    return *p == '*' || (!width && (!*p || *p == '.'));
}

/* Use a literal leaf for TRUENAME, which need not accept wildcards. */
static int safe_pattern(char *spec, char *name)
{
    char full[PATHLEN], saved[13], *p;
    int ok;
    if (!whole_field(name,8)) return 1;
    p = strchr(name,'.');
    if (p && !whole_field(p+1,3)) return 1;
    strcpy(saved,name);
    strcpy(name,"X");
    ok = canonical(spec,full);
    strcpy(name,saved);
    if (!ok) return 0;
    p = leaf(full);
    if (p == full+3) return 0;
    p[-1] = 0;
    return !protected_path(full,1);
}

static int safe_target(char *path, unsigned attr)
{
    char full[PATHLEN];
    return canonical(path,full) &&
           (!(attr & _A_SUBDIR) || !protected_path(full,0));
}

static int selected(char *path, unsigned attr)
{
    if (!safe_target(path,attr)) return 0;
    if (!quiet && !question(confirm,path))
        return 1;
    message(stdout, deleting, path, NULL);
    return erase(path,attr);
}

int main(int argc, char **argv)
{
    int i, dir_only, rc = 0;
    char pattern[PATHLEN], *name;
    load_messages();
    for (i = 1; i < argc; ++i)
        if (!strcmp(argv[i],"/?")) {
            message(stdout,help,NULL,NULL);
            return 0;
        }
    if (!load_cds() || !load_lead_ranges()) {
        message(stderr,bad,NULL,NULL);
        return 1;
    }
    i = 1;
    while (i < argc && argv[i][0] == '/') {
        if (stricmp(argv[i], "/Y")) { message(stderr, bad, NULL, NULL); return 1; }
        quiet = 1;
        ++i;
    }
    if (i == argc) { message(stderr, usage, NULL, NULL); return 1; }
    for (; i < argc; ++i) {
        if (strlen(argv[i]) + 5 > sizeof(pattern) || strchr(argv[i], '/')) {
            message(stderr, bad, NULL, NULL);
            rc = 1;
            continue;
        }
        strcpy(pattern, argv[i]);
        name = parse(pattern,&dir_only);
        if (!name || !safe_pattern(pattern,name)) {
            message(stderr, bad, NULL, NULL);
            rc = 1;
            continue;
        }
        if (!matches(pattern, dir_only)) {
            message(stderr, failed, argv[i], NULL);
            rc = 1;
        }
    }
    return rc;
}
