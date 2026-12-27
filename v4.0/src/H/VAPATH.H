/* SPDX-License-Identifier: MIT
 * Shift-JIS path handling and DOS 4 directory guards for DELTREE and MOVE.
 * Adapted from tsupplis/msdos40-kernel through fb8c489. Use -Zp for CDS.
 * Call load_cds and load_lead_ranges before processing any path. */
#define PATHLEN 128
#define ALLATTR (_A_SUBDIR | _A_HIDDEN | _A_SYSTEM | _A_RDONLY)
#define SPECIAL (_A_HIDDEN | _A_SYSTEM | _A_RDONLY)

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
static int canonical_dir(char *input, char *out)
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
           out[1] == ':' && out[2] == '\\';
}

static int canonical(char *input, char *out)
{
    return canonical_dir(input,out) && *leaf(out);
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
