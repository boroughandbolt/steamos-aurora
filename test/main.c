/* ARM64EC program with x64 code in it. The x64 code calls the same functions
 * through both import tables: the regular one and the auxiliary one. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

int x64_once(void **, void **), x64_last_error(void **, void **), x64_stricmp(void **, const char *, const char *);
__declspec(dllimport) int add_x64(int, int);

static int failed;
static BYTE *base;
static ULONG iat, iat_size, aux;

static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fflush(stdout);
    if (!ok) failed++;
}

static IMAGE_DATA_DIRECTORY *dir(int i)
{
    return &((IMAGE_NT_HEADERS64 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew))->OptionalHeader.DataDirectory[i];
}

/* entry of an import in the regular table, or in the auxiliary one */
static void **slot(const char *name, int use_aux)
{
    IMAGE_IMPORT_DESCRIPTOR *d = (void *)(base + dir(IMAGE_DIRECTORY_ENTRY_IMPORT)->VirtualAddress);
    int i;

    for (; d->Name; d++)
    {
        ULONGLONG *names = (void *)(base + d->OriginalFirstThunk);
        for (i = 0; names[i]; i++)
        {
            if (names[i] >> 63 || strcmp((char *)base + (ULONG)names[i] + 2, name)) continue;
            return (void **)(base + d->FirstThunk + (use_aux ? aux - iat : 0)) + i;
        }
    }
    printf("import %s not found\n", name);
    exit(99);
}

static void show(const char *name)
{
    int i;
    for (i = 0; i < 2; i++)
    {
        char path[MAX_PATH] = "?";
        void *ptr = *slot(name, i);
        HMODULE mod = NULL;

        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, ptr, &mod);
        if (mod) GetModuleFileNameA(mod, path, sizeof(path));
        printf("     %-24s %-9s -> %s, %s code\n", name, i ? "auxiliary" : "regular",
               strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path, RtlIsEcCode((DWORD64)ptr) ? "ARM64EC" : "x64");
    }
    fflush(stdout);
}

/* Time per call of a function that takes no arguments. The pointers are volatile
 * so that every call goes through the check for x64 code. */
static double time_calls(DWORD (WINAPI *volatile *func)(void), int count)
{
    LARGE_INTEGER start, end, freq;
    int i;

    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
    for (i = 0; i < count; i++) (*func)();
    QueryPerformanceCounter(&end);
    return (end.QuadPart - start.QuadPart) * 1e9 / freq.QuadPart / count;
}

static void speed(const char *name, void *ptr)
{
    DWORD (WINAPI *volatile func)(void) = (void *)ptr;
    double best = 1e9;
    int i;

    for (i = 0; i < 7; i++)
    {
        double t = time_calls(&func, 200000);
        if (t < best) best = t;
    }
    printf("     %-44s %8.1f ns  (%s code, %02x %02x)\n", name, best,
           RtlIsEcCode((DWORD64)ptr) ? "ARM64EC" : "x64", ((BYTE *)ptr)[0], ((BYTE *)ptr)[1]);
    fflush(stdout);
}

static void speeds(void)
{
    HMODULE k32 = GetModuleHandleA("kernel32.dll"), ntdll = GetModuleHandleA("ntdll.dll");
    DWORD (WINAPI *volatile get)(void) = (void *)GetProcAddress(k32, "GetLastError");

    SetLastError(78);
    check("ARM64EC code: GetLastError from GetProcAddress", get() == 78);
    printf("time per call from ARM64EC code:\n");
    speed("GetLastError, regular table", *slot("GetLastError", 0));
    speed("GetLastError, auxiliary table", *slot("GetLastError", 1));
    speed("GetLastError, GetProcAddress(kernel32)", GetProcAddress(k32, "GetLastError"));
    speed("GetCurrentThreadId, GetProcAddress(kernel32)", GetProcAddress(k32, "GetCurrentThreadId"));
    speed("GetTickCount, GetProcAddress(kernel32)", GetProcAddress(k32, "GetTickCount"));
    speed("RtlGetLastWin32Error, GetProcAddress(ntdll)", GetProcAddress(ntdll, "RtlGetLastWin32Error"));
}

int main(int argc, char **argv)
{
    IMAGE_LOAD_CONFIG_DIRECTORY64 *cfg;
    int i, once_dummy = 0;
    void *once = NULL;

    if (argc > 1 && !freopen(argv[1], "w", stdout)) return 98;
    base = (BYTE *)GetModuleHandleA(NULL);
    cfg = (void *)(base + dir(IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG)->VirtualAddress);
    iat = dir(IMAGE_DIRECTORY_ENTRY_IAT)->VirtualAddress;
    iat_size = dir(IMAGE_DIRECTORY_ENTRY_IAT)->Size;
    aux = ((ULONG *)cfg->CHPEMetadataPointer)[11];
    printf("     regular table %lx (%lx bytes), auxiliary table %lx\n", iat, iat_size, aux);

    /* make sure that these are imported */
    InitOnceBeginInitialize((INIT_ONCE *)&once, 0, &once_dummy, NULL);
    InitOnceComplete((INIT_ONCE *)&once, 0, NULL);

    show("InitOnceBeginInitialize");
    show("GetLastError");
    show("_stricmp");
    show("add_x64");

    SetLastError(77);
    check("ARM64EC code: GetLastError", GetLastError() == 77);
    check("ARM64EC code: _stricmp", !_stricmp("Rivals", "rIVALS"));
    check("ARM64EC code: function of an x64 DLL", add_x64(20, 22) == 1042);

    for (i = 0; i < 2; i++)
    {
        printf("x64 code through the %s table:\n", i ? "auxiliary" : "regular");
        fflush(stdout);
        check("InitOnce (kernel32, forwarded)", !x64_once(slot("InitOnceBeginInitialize", i), slot("InitOnceComplete", i)));
        check("GetLastError (kernel32, jump)", !x64_last_error(slot("GetLastError", i), slot("SetLastError", i)));
        check("_stricmp (C library)", !x64_stricmp(slot("_stricmp", i), "Rivals", "rIVALS") &&
              x64_stricmp(slot("_stricmp", i), "a", "b") < 0);
    }
    speeds();
    printf("%d failed\n", failed);
    return failed;
}
