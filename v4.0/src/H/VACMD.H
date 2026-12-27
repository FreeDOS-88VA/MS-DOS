/* DOS 4 utility messages and confirmation for small-model C programs.
 * Use with INC/VACMSG.INC. Include DOS.H and MSGRET.H first. */
void sysloadmsg(union REGS *, union REGS *);
void sysdispmsg(union REGS *, union REGS *);

static void load_messages(void)
{
    union REGS r;
    memset(&r, 0, sizeof(r));
    sysloadmsg(&r, &r);
    if (r.x.cflag & 1) {
        sysdispmsg(&r, &r);
        exit(1);
    }
}

static void message(int handle, int id, char *first, char *second)
{
    static struct m_sublist subs[2];
    union REGS r;
    struct SREGS seg;
    int i, count = second ? 2 : first ? 1 : 0;

    segread(&seg);
    for (i = 0; i < count; ++i) {
        subs[i].sub_size = sizeof(subs[i]);
        subs[i].sub_value = (unsigned)(i ? second : first);
        subs[i].sub_value_seg = seg.ds;
        subs[i].sub_id = i + 1;
        subs[i].sub_flags = sf_asciiz;
        subs[i].sub_min_width = 1;
        subs[i].sub_pad_char = ' ';
    }
    memset(&r, 0, sizeof(r));
    r.x.ax = id;
    r.x.bx = handle;
    r.x.cx = count;
    r.x.dx = utility_msg_class << 8;
    r.x.si = (unsigned)subs;
    sysdispmsg(&r, &r);
}

static int question(int id, char *path)
{
    static int stopped;
    char c, choice = 0;
    int cr = 0;
    unsigned count;
    int device;
    union REGS r;

    if (stopped) return 0;
    message(stderr, id, path, NULL);
    r.x.ax = 0x4400;
    r.x.bx = stdin;
    intdos(&r, &r);
    if (r.x.cflag) goto stop;
    device = r.x.dx & 0x80;
    for (;;) {
        /* A read at EOF on redirected stdin can raise INT 24h on DOS 4.
         * Check before each byte. CON must wait for an actual answer. */
        if (!device) {
            r.x.ax = 0x4406;
            r.x.bx = stdin;
            intdos(&r, &r);
            if (r.x.cflag || !r.h.al) goto stop;
        }
        if (_dos_read(stdin, &c, 1, &count) || !count) goto stop;
        if (c == 3 || c == 26) goto stop;
        if (c == '\n') return choice == 'Y' || choice == 'y';
        if (c == '\r' && !cr) cr = 1;
        else if (cr || choice || !c) choice = 'N';
        else choice = c;
    }
stop:
    /* Never treat bytes after Ctrl-Z, Ctrl-C or a failed read as
     * consent for the next match in the same command. */
    stopped = 1;
    return 0;
}
