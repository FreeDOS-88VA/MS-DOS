#include <stdio.h>
#include <malloc.h>
int main(void)
{
    unsigned char _huge *p = halloc(70000L, 1);
    int ok;
    if (!p) return 2;
    p[0L] = 11;
    p[65535L] = 22;
    p[65536L] = 33;
    p[69999L] = 44;
    ok = p[0L] == 11 && p[65535L] == 22 &&
         p[65536L] == 33 && p[69999L] == 44;
    hfree(p);
    puts(ok ? "HUGE-OK" : "HUGE-FAIL");
    return ok ? 0 : 1;
}
