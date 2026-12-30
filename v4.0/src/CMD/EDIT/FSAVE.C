/* DOS sibling-file creation, fingerprinting and recoverable replacement.
 * The document layer owns the edited temporary until fs_commit installs it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <io.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <dos.h>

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

/* A CP932 trail byte can equal the DOS path separator. */
const char *fs_leaf(const char *path)
{
    const char *leaf = path;
    while (*path) {
        if (*path == ':' || *path == '\\')
            leaf = path + 1;
        path += CHAR_BYTES(path);
    }
    return leaf;
}

/* DOS canonicalizes the leaf to 8.3 even when it does not yet exist.
 * Compare that spelling before exclusively creating a sibling scratch file. */
static int canonicalName(const char *input, char *output)
{
    union REGS r;
    struct SREGS seg;
    segread(&seg);
    seg.ds = FP_SEG(input);
    seg.es = FP_SEG(output);
    r.x.si = FP_OFF(input);
    r.x.di = FP_OFF(output);
    r.x.ax = 0x6000;
    intdosx(&r, &r, &seg);
    /* DOS 4 returns D:/device for device names. */
    return !r.x.cflag && output[1] == ':' && output[2] == '\\';
}

FILE *fs_create(char *name, size_t namesize, const char *destination)
{
    const char *leaf;
    char canonical[FS_NAME];
    size_t prefix;
    unsigned i;
    int fd;
    FILE *f;

    prefix = (size_t)(fs_leaf(destination) - destination);
    name[0] = 0;
    if (prefix + 13 > namesize || !canonicalName(destination, canonical))
        return NULL;
    leaf = fs_leaf(canonical);
    for (i = 0; i < 4096; ++i) {
        memcpy(name, destination, prefix);
        sprintf(name + prefix, "FS%04X.TMP", i);
        /* The temporary name is ASCII. A non-ASCII leaf cannot match it. */
        if (!strcmp(name + prefix, leaf))
            continue;
        fd = open(name, O_WRONLY | O_CREAT | O_EXCL | O_BINARY, S_IREAD | S_IWRITE);
        if (fd < 0) {
            if (errno == EEXIST)
                continue;
            name[0] = 0;
            return NULL;
        }
        f = fdopen(fd, "wb");
        if (f != NULL)
            return f;
        close(fd);
        unlink(name);
        name[0] = 0;
        return NULL;
    }
    name[0] = 0;
    return NULL;
}

/* CRC-32 in blocks: a DOS timestamp has only two-second resolution. */
void fs_reset(file_stamp *stamp)
{
    stamp->size = 0;
    stamp->crc = ~0UL;
}

void fs_count(file_stamp *stamp, const char *data, unsigned count)
{
    /* A byte's reflected CRC-32 contribution is the XOR of its two
     * nibble contributions. The low nibble advances eight polynomial
     * steps and the high nibble four (polynomial EDB88320h). */
    static const unsigned long low[16] = {
        0x00000000UL, 0x77073096UL, 0xee0e612cUL, 0x990951baUL,
        0x076dc419UL, 0x706af48fUL, 0xe963a535UL, 0x9e6495a3UL,
        0x0edb8832UL, 0x79dcb8a4UL, 0xe0d5e91eUL, 0x97d2d988UL,
        0x09b64c2bUL, 0x7eb17cbdUL, 0xe7b82d07UL, 0x90bf1d91UL
    };
    static const unsigned long high[16] = {
        0x00000000UL, 0x1db71064UL, 0x3b6e20c8UL, 0x26d930acUL,
        0x76dc4190UL, 0x6b6b51f4UL, 0x4db26158UL, 0x5005713cUL,
        0xedb88320UL, 0xf00f9344UL, 0xd6d6a3e8UL, 0xcb61b38cUL,
        0x9b64c2b0UL, 0x86d3d2d4UL, 0xa00ae278UL, 0xbdbdf21cUL
    };
    unsigned long crc = stamp->crc;
    unsigned byte;
    stamp->size += count;
    while (count--) {
        byte = (unsigned char)crc ^ (unsigned char)*data++;
        crc = (crc >> 8) ^ low[byte & 15] ^ high[byte >> 4];
    }
    stamp->crc = crc;
}

/* Distinguish a missing leaf from an invalid drive, path or access error. */
static int inspect(char *name, int *exists)
{
    unsigned attr, error = _dos_getfileattr(name, &attr);
    *exists = error == 0;
    if (error == 3)  /* Path not found; the user can choose another directory. */
        return SAVE_NO_PATH;
    if (error)
        return error == 2 ? SAVE_OK : SAVE_ERROR;
    return attr & (_A_RDONLY | _A_HIDDEN | _A_SYSTEM | _A_SUBDIR) ? SAVE_PROTECTED
                                                                  : SAVE_OK;
}

int fs_writable(char *name)
{
    int exists;
    return inspect(name, &exists);
}

static int fingerprint(char *name, file_stamp *stamp)
{
    char buf[1024];
    unsigned n;
    int ok;
    FILE *fp = fopen(name, "rb");
    if (!fp)
        return 0;
    fs_reset(stamp);
    while ((n = fread(buf, 1, sizeof(buf), fp)) != 0)
        fs_count(stamp, buf, n);
    ok = !ferror(fp);
    if (fclose(fp))
        ok = 0;
    return ok;
}

/* Verify the version actually moved aside before publishing the edited
 * copy. DOS rename refuses an occupied destination. A failed rollback
 * leaves both recovery files in the original directory. */
int fs_commit(const char *temporary, char *destination, const file_stamp *expected,
              save_result *result)
{
    char backup[FS_NAME];
    FILE *reserved;
    int exists, status = inspect(destination, &exists);
    result->backup[0] = 0;
    result->observed.size = -1;
    result->observed.crc = 0;
    if (status != SAVE_OK)
        return status;
    if (exists) {
        reserved = fs_create(backup, sizeof(backup), destination);
        if (!reserved)
            return SAVE_ERROR;
        status = fclose(reserved);
        if (unlink(backup) || status)
            return SAVE_ERROR;
        if (rename(destination, backup))
            return SAVE_ERROR;
        if (!fingerprint(backup, &result->observed))
            status = SAVE_ERROR;
    }
    if (status == SAVE_OK && (result->observed.size != expected->size ||
                              (exists && result->observed.crc != expected->crc)))
        status = SAVE_CHANGED;
    if (status == SAVE_OK && rename(temporary, destination))
        status = SAVE_ERROR;
    if (exists) {
        if (status == SAVE_OK) {
            if (unlink(backup))
                strcpy(result->backup, backup);
        } else if (rename(backup, destination)) {
            strcpy(result->backup, backup);
            status = SAVE_ERROR;
        }
    }
    return status;
}
