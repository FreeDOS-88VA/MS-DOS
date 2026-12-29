#include <stdio.h>

#if (defined(TEST_T) + defined(TEST_S) + defined(TEST_M) + \
     defined(TEST_C) + defined(TEST_L) + defined(TEST_H)) != 1
#error Select exactly one memory model
#endif

#if defined(TEST_T) || defined(TEST_S) || defined(TEST_M)
#define DATA_BYTES 2
#else
#define DATA_BYTES 4
#endif

#if defined(TEST_T) || defined(TEST_S) || defined(TEST_C)
#define CODE_BYTES 2
#else
#define CODE_BYTES 4
#endif

int main(void)
{
    int (*entry)(void) = main;
    volatile double x = 1.25;
    unsigned data_bytes = (unsigned)sizeof(char *);
    unsigned code_bytes = (unsigned)sizeof(entry);
    int ok = data_bytes == DATA_BYTES && code_bytes == CODE_BYTES
             && x * 2.0 == 2.5;

    printf("data=%u code=%u x=%.2f\n", data_bytes, code_bytes, x);
    puts(ok ? "MSC60-OK" : "MSC60-FAIL");
    return ok ? 0 : 1;
}
