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

int main(void)
{
    IMAGE_LOAD_CONFIG_DIRECTORY64 *cfg;
    int i, once_dummy = 0;
    void *once = NULL;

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
    printf("%d failed\n", failed);
    return failed;
}
