/* SPDX-License-Identifier: MIT
 * PC-88VA port of tsupplis/msdos40-kernel commands/move through fb8c489.
 * DOS 4, small model, byte-packed CDS (-Zp). */
#include <dos.h>
#include <cds.h>
#include <sysvar.h>
#include <io.h>
#include <direct.h>
#include <fcntl.h>
#include <share.h>
typedef unsigned char BYTE;
typedef unsigned short WORD;
#include <msgret.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <vacmd.h>
#include <vapath.h>

enum { missing = 1, bad, failed, make_dir, replace_q, saved, arrow,
       collision, retained, help };

struct source {
    struct source *next;
    unsigned attr;
    unsigned long size;
    char path[1];
};
static struct source *first, **tail = &first;
static int quiet;
static char buffer[4096];

/* Snapshot the whole search before renaming any directory entry. Store only
 * canonical names, so SUBST and drive-relative spellings compare equally. */
static int collect(char *spec)
{
    struct find_t ent;
    struct source *s;
    unsigned err;
    int dir_only, seen = 0;
    char path[PATHLEN], full[PATHLEN], check[PATHLEN], *name;
    if (!parse(spec,&dir_only)) return 0;
    strcpy(path,spec);
    name = leaf(path);
    err = _dos_findfirst(spec,ALLATTR,&ent);
    while (!err) {
        if (strcmp(ent.name,".") && strcmp(ent.name,"..")) {
            if (!component(ent.name,0) ||
                name-path + strlen(ent.name) >= PATHLEN ||
                (ent.attrib & (_A_HIDDEN | _A_SYSTEM | _A_VOLID)) ||
                (dir_only && !(ent.attrib & _A_SUBDIR))) return 0;
            strcpy(name,ent.name);
            /* ASSIGN translates a drive once per DOS call. Reject a
             * chain that would redirect the stored name again on open,
             * rename or delete. Leave the search prefix intact. */
            if (!canonical(path,full) || !canonical(full,check) ||
                strcmp(check,full) ||
                ((ent.attrib & _A_SUBDIR) && protected_path(full,0))) return 0;
            s = malloc(sizeof(*s) + strlen(full));
            if (!s) return 0;
            s->next = NULL;
            s->attr = ent.attrib;
            s->size = ent.size;
            strcpy(s->path,full);
            *tail = s;
            tail = &s->next;
            seen = 1;
        }
        err = _dos_findnext(&ent);
    }
    return seen && (err == 18 || err == 2);
}

/* Supply a dummy leaf only for directory forms such as A:, A:\, . and ..
 * so a dangling DBCS lead byte cannot consume an added separator. */
static int destination(char *arg, char *dest, int *dir)
{
    char path[PATHLEN], *name;
    int ignored;
    if (!*arg || strlen(arg)+2 > PATHLEN || strpbrk(arg,"*?")) return 0;
    strcpy(path,arg);
    name = leaf(path);
    *dir = !*name || !strcmp(name,".") || !strcmp(name,"..");
    if (*dir) strcpy(name,"X");
    if (!parse(path,&ignored) || !canonical_dir(arg,dest)) return 0;
    if (!*leaf(dest)) *dir = 1;
    return 1;
}

static int target_name(char *dest, int dir, struct source *s, char *target)
{
    char *name = leaf(s->path);
    char check[PATHLEN];
    strcpy(target,dest);
    if (dir) {
        if (strlen(dest)+strlen(name)+2 > PATHLEN) return 0;
        if (*leaf(dest)) strcat(target,"\\");
        strcat(target,name);
    }
    return canonical(target,check) && !strcmp(target,check);
}

/* Return -1 on error, 0 for a new name and 1 for a replaceable file. */
static int existing(struct source *s, char *target)
{
    unsigned attr, err;
    err = _dos_getfileattr(target,&attr);
    if (err) return err == 2 || err == 3 ? 0 : -1;
    if ((attr & (SPECIAL | _A_SUBDIR)) || (s->attr & _A_SUBDIR)) return -1;
    return 1;
}

/* DOS/RENAME.ASM accepts only a simple rename for directories. Check
 * this before creating a destination or moving an earlier file. */
static int same_parent(char *src, char *dest)
{
    unsigned prefix = leaf(src) - src;
    return prefix == (unsigned)(leaf(dest) - dest) && !strncmp(src,dest,prefix);
}

static int preflight(char *dest, int dir)
{
    struct source *s, *other;
    char target[PATHLEN];
    for (s = first; s; s = s->next) {
        if (!target_name(dest,dir,s,target) ||
            ((s->attr & _A_SUBDIR) && !same_parent(s->path,target)) ||
            existing(s,target) < 0) {
            message(stderr,failed,s->path,NULL);
            return 0;
        }
        for (other = first; other; other = other->next) {
            /* All targets share a parent. No source may contain another
             * source or overlap any final name, even a later one. */
            if (s != other && !strcmp(leaf(s->path),leaf(other->path))) {
                message(stderr,collision,s->path,other->path);
                return 0;
            }
            if ((s != other && contains_path(s->path,other->path)) ||
                contains_path(other->path,target) ||
                contains_path(target,other->path)) {
                message(stderr,failed,s->path,NULL);
                return 0;
            }
        }
    }
    return 1;
}

static int make_path(char *dir)
{
    char *p, end;
    unsigned attr, err;
    for (p = dir+3; ; p = next_char(p)) {
        end = *p;
        if (end && end != '\\') continue;
        *p = 0;
        err = _dos_getfileattr(dir,&attr);
        if (err ? ((err != 2 && err != 3) || mkdir(dir)) :
                  !(attr & _A_SUBDIR)) {
            *p = end;
            return 0;
        }
        *p = end;
        if (!end) return 1;
    }
}

/* Use DOS rename directly. The CRT may reject directory moves. */
static int dosrename(char *from, char *to)
{
    union REGS r;
    struct SREGS seg;
    segread(&seg);
    seg.es = seg.ds;
    r.h.ah = 0x56;
    r.x.dx = (unsigned)from;
    r.x.di = (unsigned)to;
    intdosx(&r,&r,&seg);
    return !r.x.cflag;
}

/* With a handle, create an exclusive staging file (5Bh). Otherwise rename
 * the previous destination to an unused sibling (56h refuses collisions).
 * Never create, truncate or unlink a pre-existing temporary name. */
static int sibling(char *dest, char *name, int *handle)
{
    unsigned prefix = leaf(dest)-dest, n, attr, err;
    char *p;
    if (prefix+11 > PATHLEN) return 0;
    memcpy(name,dest,prefix);
    p = name + prefix;
    strcpy(p,"~MV000.TMP");
    for (n = 0; n < 1000; ++n) {
        p[3] = '0' + n/100;
        p[4] = '0' + n/10%10;
        p[5] = '0' + n%10;
        if (!strcmp(dest,name)) continue;
        err = _dos_getfileattr(name,&attr);
        if (!err) continue;
        if (err != 2) return 0;
        if (!handle) return dosrename(dest,name);
        err = _dos_creatnew(name,0,handle);
        if (!err) return 1;
        if (err != 80) return 0;
    }
    return 0;
}

static void discard(char *path)
{
    _dos_setfileattr(path,0);
    if (unlink(path)) message(stderr,retained,path,NULL);
}

static int stage_copy(struct source *s, char *dest, char *tmp)
{
    unsigned count, written, date, time, chunk;
    unsigned long left = s->size;
    int in, out, ok;
    if (_dos_open(s->path,O_RDONLY | SH_DENYWR,&in)) return 0;
    if (!sibling(dest,tmp,&out)) {
        _dos_close(in);
        return 0;
    }
    ok = !_dos_getftime(in,&date,&time);
    while (ok && left) {
        chunk = left > sizeof(buffer) ? sizeof(buffer) : (unsigned)left;
        if (_dos_read(in,buffer,chunk,&count) || count != chunk ||
            _dos_write(out,buffer,count,&written) || written != count) ok = 0;
        else left -= count;
    }
    /* The search may predate a long overwrite prompt. A growing source
     * must not be deleted after copying only its previously known size. */
    if (ok && (_dos_read(in,buffer,1,&count) || count)) ok = 0;
    if (ok && _dos_setftime(out,date,time)) ok = 0;
    if (_dos_close(out)) ok = 0;
    if (_dos_close(in)) ok = 0;
    if (ok && !_dos_setfileattr(tmp,s->attr)) return 1;
    discard(tmp);
    return 0;
}

static int moveone(struct source *s, char *dest)
{
    char staged[PATHLEN], backup[PATHLEN];
    int old = existing(s,dest), copied = *s->path != *dest;
    if (old < 0) return 0;
    if (old && !quiet && !question(replace_q,dest)) return 1;
    if (copied && !stage_copy(s,dest,staged)) return 0;
    if (old && !sibling(dest,backup,NULL)) goto cancel;
    if (!dosrename(copied ? staged : s->path,dest)) {
        if (old && !dosrename(backup,dest)) message(stderr,saved,backup,NULL);
        goto cancel;
    }
    if (copied && (((s->attr & _A_RDONLY) &&
        _dos_setfileattr(s->path,s->attr & ~_A_RDONLY)) || unlink(s->path))) {
        if (s->attr & _A_RDONLY) _dos_setfileattr(s->path,s->attr);
        message(stderr,retained,dest,NULL);
        if (old) message(stderr,saved,backup,NULL);
        return 0;
    }
    if (old && unlink(backup)) {
        message(stderr,saved,backup,NULL);
        return 0;
    }
    message(stdout,arrow,s->path,dest);
    return 1;
cancel:
    if (copied) discard(staged);
    return 0;
}

int main(int argc, char **argv)
{
    char list[PATHLEN], dest[PATHLEN], target[PATHLEN], *token, *next;
    unsigned length = 0, size, attr, err;
    int i, dir, create = 0;
    struct source *s;
    load_messages();
    for (i = 1; i < argc; ++i)
        if (!strcmp(argv[i],"/?")) {
            message(stdout,help,NULL,NULL);
            return 0;
        }
    if (!load_cds() || !load_lead_ranges()) goto invalid;
    i = 1;
    while (i < argc && argv[i][0] == '/') {
        if (!stricmp(argv[i],"/Y")) quiet = 1;
        else if (!stricmp(argv[i],"/-Y")) quiet = 0;
        else goto invalid;
        ++i;
    }
    if (argc-i < 2) {
        message(stderr,missing,NULL,NULL);
        return 1;
    }
    if (!destination(argv[argc-1],dest,&dir)) goto invalid;
    for (; i < argc-1; ++i) {
        size = strlen(argv[i]);
        if (!size || length+size >= sizeof(list)) goto invalid;
        if (length && list[length-1] != ',' && argv[i][0] != ',') goto invalid;
        strcpy(list+length,argv[i]);
        length += size;
    }
    if (*list == ',' || list[length-1] == ',' || strstr(list,",,")) goto invalid;
    for (token = list; token; token = next) {
        next = strchr(token,',');
        if (next) *next++ = 0;
        if (!collect(token)) {
            message(stderr,failed,token,NULL);
            return 1;
        }
    }
    if (*leaf(dest)) {
        err = _dos_getfileattr(dest,&attr);
        if (!err && (attr & _A_SUBDIR)) dir = 1;
        else if (dir || first->next) {
            if (err != 2 && err != 3) goto invalid;
            dir = create = 1;
        }
    }
    if (!preflight(dest,dir)) return 1;
    if (create) {
        if (!quiet && !question(make_dir,dest)) return 1;
        if (!make_path(dest)) {
            message(stderr,failed,dest,NULL);
            return 1;
        }
    }
    for (s = first; s; s = s->next) {
        if (!target_name(dest,dir,s,target) || !moveone(s,target)) {
            message(stderr,failed,s->path,NULL);
            /* A failed restoration may have left a named backup. Do
             * not let a later match overwrite it with /Y. */
            return 1;
        }
    }
    return 0;
invalid:
    message(stderr,bad,NULL,NULL);
    return 1;
}
