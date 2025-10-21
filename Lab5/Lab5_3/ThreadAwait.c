#include <windows.h>
#include <stdio.h>
#include <fcntl.h>
#include <io.h>

volatile LONG counter1 = 0;
volatile LONG counter2 = 0;
volatile LONG counter3 = 0;
HANDLE hThread1, hThread2, hThread3;
volatile BOOL thread1_suspended = FALSE;

DWORD WINAPI IncrementCounter(
    _In_ LPVOID lpParam
) {
    DWORD threadId = *(DWORD*)lpParam;
    volatile LONG* counter;
    int delay;

    switch (threadId) {
    case 1: counter = &counter1; delay = 50; break;
    case 2: counter = &counter2; delay = 100; break;
    case 3: counter = &counter3; delay = 150; break;
    default: return 0;
    }

    while (1) {
        Sleep(delay);
        LONG current = InterlockedIncrement(counter);
        wprintf(L"Поток %d: счетчик = %d\n", threadId, current);

        if (current >= 300) break;
    }
    return 0;
}

__inline LONG AtomicRead(
    _Inout_ volatile PLONG value
) {
    return InterlockedCompareExchange(value, 0, 0);
}

int wmain(int argc, WCHAR **argv) {
    _setmode(_fileno(stdout), _O_U16TEXT);
    DWORD id1 = 1, id2 = 2, id3 = 3;

    hThread1 = CreateThread(NULL, 0, IncrementCounter, &id1, 0, NULL);
    hThread2 = CreateThread(NULL, 0, IncrementCounter, &id2, 0, NULL);
    hThread3 = CreateThread(NULL, 0, IncrementCounter, &id3, 0, NULL);

    if (!hThread1 || !hThread2 || !hThread3) {
        wprintf(L"Ошибка создания потоков.\n");
        return 1;
    }

    while (TRUE) {
        // Sleep(50);

        LONG c2 = AtomicRead(&counter2);
        LONG c3 = AtomicRead(&counter3);

        if (c2 == 50 && !thread1_suspended) {
            SuspendThread(hThread1);
            thread1_suspended = TRUE;
            wprintf(L"Поток 2 достиг 50. Поток 1 приостановлен.\n");
        }

        if (c3 == 250 && thread1_suspended) {
            ResumeThread(hThread1);
            thread1_suspended = FALSE;
            wprintf(L"Поток 3 достиг 250. Поток 1 возобновлен.\n");
        }

        if (AtomicRead(&counter1) >= 300 && c2 >= 300 && c3 >= 300) {
            break;
        }
    }

    WaitForSingleObject(hThread1, INFINITE);
    WaitForSingleObject(hThread2, INFINITE);
    WaitForSingleObject(hThread3, INFINITE);

    CloseHandle(hThread1);
    CloseHandle(hThread2);
    CloseHandle(hThread3);

    wprintf(L"Все потоки завершены.\n");
    return 0;
}