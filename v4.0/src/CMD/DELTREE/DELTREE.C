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
#define PATHLEN 128
#define ALLATTR (_A_SUBDIR | _A_HIDDEN | _A_SYSTEM | _A_RDONLY)
#define SPECIAL (_A_HIDDEN | _A_SYSTEM | _A_RDONLY)

enum { usage = 1, bad = 2, failed = 3, confirm = 4, help = 5, deleting = 6 };

#include <vacmd.h>

/* DOS returns pairs of inclusive lead-byte ranges, terminated by 0,0. */
static unsigned char far *lead_ranges;

static int load_lead_ranges(void)
{
    union REGS r;
    struct SREGS seg;
    segread(&seg);
    r.x.ax = 0x6300;
    r.x.si = 0;
    intdosx(&r,&r,&seg);
    if (!r.x.cflag && !r.h.al) {
        FP_SEG(lead_ranges) = seg.ds;
        FP_OFF(lead_ranges) = r.x.si;
        return lead_ranges && *lead_ranges;
    }
    return 0;
}

static int lead(unsigned char c)
{
    unsigned char far *r;
    if (c >= 0x80)
        for (r = lead_ranges; *r; r += 2)
            if (c >= r[0] && c <= r[1]) return 1;
    return 0;
}

static char *next_char(char *p)
{
    return p + (lead(*p) && p[1] ? 2 : 1);
}

static char *leaf(char *path)
{
    char *p, *name = path;
    for (p = path; *p; p = next_char(p))
        if (*p == '\\' || *p == ':') name = p + 1;
    return name;
}

/* DOS truncates long names and discards text after '*'. Neither is safe
 * for a destructive command. Only the final component may be a pattern. */
static int component(char *p, int pattern)
{
    int width = 8, used = 0, star = 0;
    unsigned char c;
    for (; *p; p = next_char(p)) {
        c = *p;
        if (c == '.') {
            if (!used || width == 3) return 0;
            width = 3;
            used = star = 0;
        } else {
            if (star) return 0;
            if (lead(c)) {
                c = p[1];
                if (c < 0x40 || c == 0x7f || c > 0xfc) return 0;
                used += 2;
            } else {
                if (c <= ' ' || strchr("\"/\\:<>|+,;=[]", c)) return 0;
                if (!pattern && (c == '*' || c == '?')) return 0;
                star = c == '*';
                ++used;
            }
            if (used > width) return 0;
        }
    }
    return used != 0;
}

/* Accept drive paths, including drive-relative paths. HOSTDRV is a DOS
 * drive. Never interpret a UNC name or an empty component as a local path. */
static char *parse(char *p, int *dir_only)
{
    char *q;
    *dir_only = 0;
    if (*p && p[1] == ':') {
        if (!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')))
            return NULL;
        p += 2;
    }
    if (*p == '\\') ++p;
    for (;;) {
        for (q = p; *q && *q != '\\'; q = next_char(q)) ;
        if (!*q) break;
        *q = 0;
        if (!q[1]) {
            *dir_only = 1;
            break;
        }
        if (strcmp(p,".") && strcmp(p,"..") && !component(p,0))
            return NULL;
        *q = '\\';
        p = q + 1;
    }
    return component(p,1) ? p : NULL;
}

/* DOS TRUENAME also expands drive-relative paths and SUBST mappings. */
static int canonical(char *input, char *out)
{
    union REGS r;
    struct SREGS seg;
    segread(&seg);
    seg.es = seg.ds;              /* TRUENAME writes to ES:DI. */
    r.x.ax = 0x6000;
    r.x.si = (unsigned)input;
    r.x.di = (unsigned)out;
    intdosx(&r, &r, &seg);
    /* DOS translates devices to D:/name instead of D:\name. */
    return !r.x.cflag && out[0] >= 'A' && out[0] <= 'Z' &&
           out[1] == ':' && out[2] == '\\' && *leaf(out);
}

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

/* Both names are DOS-canonical. Never fold the second byte of a DBCS
 * character (82 61 and 82 41 are distinct). */
static int contains_path(char *parent, char *path)
{
    unsigned len = strlen(parent);
    return !strncmp(parent,path,len) && (!path[len] || path[len] == '\\');
}

static struct CDSType far *cds;
static unsigned drives;

static int load_cds(void)
{
    struct sysVarsType far *vars;
    struct SREGS seg;
    union REGS r;
    r.x.ax = 0x3000;
    intdos(&r,&r);
    if (r.h.al != 4) return 0;
    segread(&seg);
    r.h.ah = 0x52;
    intdosx(&r,&r,&seg);
    FP_SEG(vars) = seg.es;
    FP_OFF(vars) = r.x.bx;
    cds = (struct CDSType far *)vars->pCDS;
    drives = vars->cCDS;
    return cds && vars->pCDS != -1L && drives && drives <= 26;
}

/* DOS 4 stores the physical current path in the CDS, including the
 * backing prefix of a SUBST drive. Reading it avoids accessing unrelated
 * floppies. Also guard against opaque remote mappings of the same volume. */
static int protected_path(char *full, int root_only)
{
    char current[PATHLEN], check[PATHLEN];
    unsigned i, n, flags, end;
    int drive = *full - 'A';
    if (drive >= drives || !(cds[drive].flags & (CDSINUSE | CDSNET)))
        return 1;
    for (i = 0; i < drives; ++i) {
        flags = cds[i].flags;
        if (!(flags & (CDSINUSE | CDSNET | CDSSPLICE))) continue;
        if (root_only && !(flags & (CDSLOCAL | CDSSPLICE))) continue;
        for (n = 0; n < sizeof(cds[i].text); ++n)
            if (!(current[n] = cds[i].text[n])) break;
        if (n == sizeof(cds[i].text)) return 1;
        /* SUBST copies its argument into the CDS. An overlong or
         * otherwise noncanonical alias can still resolve on the backing
         * drive. Do not rely on a textual comparison in that case. */
        if ((flags & CDSLOCAL) && current[0] == full[0] &&
            !(n == 3 && current[1] == ':' && current[2] == '\\') &&
            (!canonical(current,check) || strcmp(check,current))) return 1;
        if (!root_only && (contains_path(full,current) ||
            ((flags & cds[drive].flags & CDSNET) &&
             (n < 3 || contains_path(full+2,current+2))))) return 1;
        /* JOIN stores the mount point as the whole path, SUBST stores
         * its length in cbEnd followed by the current subdirectory. */
        if ((flags & CDSSPLICE) && !strcmp(full,current)) return 1;
        if (flags & CDSLOCAL) {
            end = cds[i].cbEnd;
            if (end < 2 || end > n) return 1;
            current[end] = 0;
            if (root_only ? !strcmp(full,current) : contains_path(full,current))
                return 1;
        }
    }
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
