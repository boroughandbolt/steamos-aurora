/* x64 code inside an ARM64EC program. main.c passes the import table entries to
 * call through, so it doesn't depend on which table the linker picks. */
int x64_once(void **begin, void **complete)
{
    int (*volatile *pbegin)(void *, unsigned long, int *, void **) = (void *)begin;
    int (*volatile *pcomplete)(void *, unsigned long, void *) = (void *)complete;
    void *once = 0, *ctx = 0;
    int pending = 0;

    if (!(*pbegin)(&once, 0, &pending, &ctx)) return 1;
    if (!pending) return 2;
    if (!(*pcomplete)(&once, 0, (void *)0x5a50)) return 3;
    if (!(*pbegin)(&once, 0, &pending, &ctx)) return 4;
    if (pending || ctx != (void *)0x5a50) return 5;
    return 0;
}

int x64_last_error(void **get, void **set)
{
    unsigned long (*volatile *pget)(void) = (void *)get;
    void (*volatile *pset)(unsigned long) = (void *)set;

    (*pset)(0x1234);
    return (*pget)() == 0x1234 ? 0 : 1;
}

int x64_stricmp(void **func, const char *a, const char *b)
{
    int (*volatile *pfunc)(const char *, const char *) = (void *)func;
    return (*pfunc)(a, b) + 0;
}
