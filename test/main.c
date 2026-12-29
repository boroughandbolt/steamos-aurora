/* ARM64EC program with x64 code in it: calls the same imports from both kinds of code. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

void *x64_slot(int);
int x64_once(void), x64_last_error(void), x64_stricmp(const char *, const char *);
__declspec(dllimport) int add_x64(int, int);
BOOLEAN NTAPI RtlIsEcCode(const void *);

static int failed;

static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fflush(stdout);
    if (!ok) failed++;
}

int main(void)
{
    static const char *const names[] = { "InitOnceBeginInitialize", "InitOnceComplete", "GetLastError", "SetLastError", "_stricmp" };
    char path[MAX_PATH];
    int i;

    for (i = 0; i < 5; i++)
    {
        void *ptr = x64_slot(i);
        HMODULE mod = NULL;

        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, ptr, &mod);
        if (!mod || !GetModuleFileNameA(mod, path, sizeof(path))) strcpy(path, "?");
        printf("     %-24s -> %s, %s code\n", names[i], strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path,
               RtlIsEcCode(ptr) ? "ARM64EC" : "x64");
    }
    fflush(stdout);

    SetLastError(77);
    check("ARM64EC code: GetLastError", GetLastError() == 77);
    check("ARM64EC code: _stricmp", !_stricmp("Rivals", "rIVALS"));
    check("ARM64EC code: function of an x64 DLL", add_x64(20, 22) == 1042);
    check("x64 code: InitOnce (kernel32, forwarded)", !x64_once());
    check("x64 code: GetLastError (kernel32, jump)", !x64_last_error());
    check("x64 code: _stricmp (C library)", !x64_stricmp("Rivals", "rIVALS") && x64_stricmp("a", "b") < 0);
    printf("%d failed\n", failed);
    return failed;
}
