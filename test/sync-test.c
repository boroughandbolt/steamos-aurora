/* Shows what the fixes taken from GE-Proton and Valve's Wine change:
 * left-over wake-ups, memory a heap can't reuse, mutexes that are never
 * abandoned, and (from outside) the memory wineserver keeps per opened file. */
#include <windows.h>
#include <stdio.h>

typedef LONG (WINAPI *wait_alert_t)(const void *, const LARGE_INTEGER *);
typedef LONG (WINAPI *wait_address_t)(const void *, const void *, SIZE_T, const LARGE_INTEGER *);
typedef void (WINAPI *wake_t)(const void *);

static wait_alert_t wait_alert;
static wait_address_t wait_address;
static wake_t wake_single;
static LARGE_INTEGER freq;
static volatile LONG word, stop;
static int failed;

static double now(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (double)t.QuadPart / freq.QuadPart; }

static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    fflush(stdout);
    if (!ok) failed++;
}

static DWORD WINAPI waker(void *arg)
{
    while (!stop) wake_single((void *)&word);
    return 0;
}

/* a wait that timed out must not leave a wake-up behind for the thread's next wait */
static void test_stale_alerts(void)
{
    LARGE_INTEGER zero = {{0}}, tiny;
    LONG value = 0;
    int i, stale = 0, woken = 0;
    double start;
    HANDLE thread = CreateThread(NULL, 0, waker, NULL, 0, NULL);

    tiny.QuadPart = -200; /* 20 us */
    wait_alert(NULL, &zero);
    start = now();
    for (i = 0; i < 2000000 && now() - start < 5; i++)
    {
        if (!wait_address((void *)&word, &value, sizeof(value), &zero)) woken++;
        if (wait_alert(NULL, (i & 63) ? &zero : &tiny) == 0x101) stale++;
    }
    stop = 1;
    WaitForSingleObject(thread, INFINITE);
    printf("     %d waits without time, %d woken, %d left a wake-up behind\n", i, woken, stale);
    check("no left-over wake-ups", !stale);
}

static SIZE_T private_bytes(void)
{
    struct { DWORD cb, faults; SIZE_T v[9]; } mem = { sizeof(mem) };
    BOOL (WINAPI *get)(HANDLE, void *, DWORD) = (void *)GetProcAddress(GetModuleHandleA("kernel32"), "K32GetProcessMemoryInfo");
    get(GetCurrentProcess(), &mem, sizeof(mem));
    return mem.v[7]; /* PrivateUsage */
}

/* many short-lived blocks, one in 31 stays */
static void test_heap(void)
{
    enum { ROUND = 31 * 128, ROUNDS = 400 };
    static void *blocks[ROUND];
    HANDLE heap = HeapCreate(0, 0, 0);
    SIZE_T before = private_bytes(), after, kept = 0;
    double start = now();
    int i, j;

    for (j = 0; j < ROUNDS; j++)
    {
        for (i = 0; i < ROUND; i++) *(char *)(blocks[i] = HeapAlloc(heap, 0, 200)) = 1;
        for (i = 0; i < ROUND; i++) if (i % 31) HeapFree(heap, 0, blocks[i]); else kept += 200;
    }
    start = now() - start;
    after = private_bytes();
    printf("     %.1f MB in use, heap grew by %.1f MB, %.0f ns per block\n", kept / 1e6,
           (after - before) / 1e6, start * 1e9 / ((double)ROUND * ROUNDS));
    check("free blocks are used again", after - before < 8 * kept);
    HeapDestroy(heap);
}

static DWORD WINAPI churn(void *arg)
{
    void *blocks[64] = {0};
    unsigned int seed = (unsigned int)(ULONG_PTR)arg, i;
    for (i = 0; i < 2000000; i++)
    {
        unsigned int n = (seed = seed * 1103515245 + 12345) >> 16 & 63;
        HeapFree(GetProcessHeap(), 0, blocks[n]);
        *(char *)(blocks[n] = HeapAlloc(GetProcessHeap(), 0, 16 + (seed >> 22 & 511))) = 1;
    }
    for (i = 0; i < 64; i++) HeapFree(GetProcessHeap(), 0, blocks[i]);
    return 0;
}

static void time_heap(void)
{
    HANDLE threads[4];
    double start = now();
    int i;
    for (i = 0; i < 4; i++) threads[i] = CreateThread(NULL, 0, churn, (void *)(ULONG_PTR)(i + 1), 0, NULL);
    WaitForMultipleObjects(4, threads, TRUE, INFINITE);
    printf("     4 threads: %.0f ns per free and alloc\n", (now() - start) * 1e9 / 2000000);
}

static HANDLE mutex, owned, die;
static DWORD WINAPI owner(void *arg)
{
    WaitForSingleObject(mutex, INFINITE);
    SetEvent(owned);
    WaitForSingleObject(die, INFINITE);
    return 0;
}
static DWORD WINAPI waiter(void *arg) { return WaitForSingleObject(mutex, 3000); }

/* the owner dies after the last handle was closed: the waiter must be told */
static void test_abandoned(void)
{
    HANDLE a, b;
    DWORD result = 0;
    double start;

    mutex = CreateMutexA(NULL, FALSE, NULL);
    owned = CreateEventA(NULL, FALSE, FALSE, NULL);
    die = CreateEventA(NULL, FALSE, FALSE, NULL);
    a = CreateThread(NULL, 0, owner, NULL, 0, NULL);
    WaitForSingleObject(owned, INFINITE);
    b = CreateThread(NULL, 0, waiter, NULL, 0, NULL);
    Sleep(200);
    CloseHandle(mutex);
    start = now();
    SetEvent(die);
    WaitForSingleObject(a, INFINITE);
    WaitForSingleObject(b, INFINITE);
    GetExitCodeThread(b, &result);
    printf("     waiter got %#lx after %.0f ms\n", result, (now() - start) * 1000);
    check("mutex of a dead thread is abandoned", result == WAIT_ABANDONED);
}

static CONDITION_VARIABLE cond;
static CRITICAL_SECTION cs;
static int turn;
static DWORD WINAPI player(void *arg)
{
    int me = (int)(ULONG_PTR)arg, i;
    EnterCriticalSection(&cs);
    for (i = 0; i < 100000; i++)
    {
        while (turn != me) SleepConditionVariableCS(&cond, &cs, INFINITE);
        turn = !me;
        WakeAllConditionVariable(&cond);
    }
    LeaveCriticalSection(&cs);
    return 0;
}

static void time_handoff(void)
{
    HANDLE threads[2];
    double start = now();
    int i;
    InitializeCriticalSection(&cs);
    for (i = 0; i < 2; i++) threads[i] = CreateThread(NULL, 0, player, (void *)(ULONG_PTR)i, 0, NULL);
    check("two threads taking turns", WaitForMultipleObjects(2, threads, TRUE, 60000) < 2);
    printf("     %.2f us per turn\n", (now() - start) * 1e6 / 200000);
}

static void open_files(void)
{
    char path[MAX_PATH];
    double start = now();
    int i, bad = 0;
    GetModuleFileNameA(NULL, path, sizeof(path));
    for (i = 0; i < 200000; i++)
    {
        HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (file == INVALID_HANDLE_VALUE) bad++;
        else CloseHandle(file);
    }
    printf("     %d files opened, %.1f us each\n", i, (now() - start) * 1e6 / i);
    check("every open worked", !bad);
}

int main(int argc, char **argv)
{
    HMODULE ntdll = GetModuleHandleA("ntdll");
    if (argc > 1 && !freopen(argv[1], "w", stdout)) return 98;
    QueryPerformanceFrequency(&freq);
    wait_alert = (void *)GetProcAddress(ntdll, "NtWaitForAlertByThreadId");
    wait_address = (void *)GetProcAddress(ntdll, "RtlWaitOnAddress");
    wake_single = (void *)GetProcAddress(ntdll, "RtlWakeAddressSingle");
    test_stale_alerts();
    test_heap();
    time_heap();
    test_abandoned();
    time_handoff();
    open_files();
    printf("%d failed\n", failed);
    fflush(stdout);
    return failed;
}
