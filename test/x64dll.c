/* A plain x64 DLL: the ARM64EC program must still reach it through its import stub. */
__declspec(dllexport) int add_x64(int a, int b) { return a + b + 1000; }
int __stdcall DllMainCRTStartup(void *a, unsigned long b, void *c) { return 1; }
