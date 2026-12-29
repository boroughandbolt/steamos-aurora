/* x64 code inside an ARM64EC program. Its imports go through the auxiliary IAT. */
typedef void *HANDLE;
__declspec(dllimport) int InitOnceBeginInitialize(void *, unsigned long, int *, void **);
__declspec(dllimport) int InitOnceComplete(void *, unsigned long, void *);
__declspec(dllimport) unsigned long GetLastError(void);
__declspec(dllimport) void SetLastError(unsigned long);
__declspec(dllimport) int _stricmp(const char *, const char *);

static void *once;

void *x64_slot(int i)
{
    switch (i)
    {
    case 0: return (void *)InitOnceBeginInitialize;
    case 1: return (void *)InitOnceComplete;
    case 2: return (void *)GetLastError;
    case 3: return (void *)SetLastError;
    default: return (void *)_stricmp;
    }
}

int x64_once(void)
{
    int pending = 0;
    void *ctx = 0;

    if (!InitOnceBeginInitialize(&once, 0, &pending, &ctx)) return 1;
    if (!pending) return 2;
    if (!InitOnceComplete(&once, 0, (void *)0x5a50)) return 3;
    if (!InitOnceBeginInitialize(&once, 0, &pending, &ctx)) return 4;
    if (pending || ctx != (void *)0x5a50) return 5;
    return 0;
}

int x64_last_error(void)
{
    SetLastError(0x1234);
    return GetLastError() == 0x1234 ? 0 : 1;
}

int x64_stricmp(const char *a, const char *b)
{
    return _stricmp(a, b);
}
