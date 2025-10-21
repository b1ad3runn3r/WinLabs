#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <io.h>

typedef struct LIST_NODE {
    DWORD data;
    struct LIST_NODE* next;
} LIST_NODE;


LIST_NODE* glpList = NULL;
CRITICAL_SECTION gCritSection;
CONDITION_VARIABLE gCondVariable;
volatile BOOL gRunning = TRUE;
DWORD gdwcProducers = 0;
HANDLE ghHeap;

static VOID GetErrorMessage(
    VOID
) {
    DWORD dwLastError = GetLastError();
    if (dwLastError == ERROR_SUCCESS) {
        return;
    }

    WCHAR aBuf[512] = { 0 };
    FormatMessage(
        FORMAT_MESSAGE_FROM_SYSTEM,
        NULL,
        dwLastError,
        GetUserDefaultLangID(),
        aBuf,
        512,
        NULL
    );

    wprintf(L"%s\n", aBuf);
}

BOOL WINAPI StopHandler(
    _In_ DWORD signal
) {
    if (signal == CTRL_C_EVENT) {
        wprintf(L"\nПолучен Ctrl+C, завершение программы...\n");
        gRunning = FALSE;
        WakeAllConditionVariable(&gCondVariable);
        return TRUE;
    }

    return FALSE;
}

_Success_(return != FALSE)
BOOL ListEmplace(
    _In_ DWORD data
) {
    LIST_NODE* new_node = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, sizeof(LIST_NODE));
    if (new_node == NULL) {
        return FALSE;
    }

    new_node->data = data;
    new_node->next = NULL;

    EnterCriticalSection(&gCritSection);
    new_node->next = glpList;
    glpList = new_node;

    wprintf(L"Добавлено: %d\n", data);

    LeaveCriticalSection(&gCritSection);
    WakeConditionVariable(&gCondVariable);

    return TRUE;
}

_Success_(return != FALSE)
BOOL ListPop(
    _Out_ LPDWORD lpdwValue
) {
    EnterCriticalSection(&gCritSection);

    while (glpList == NULL && gRunning) {
        SleepConditionVariableCS(&gCondVariable, &gCritSection, INFINITE);
    }

    if (glpList == NULL) {
        LeaveCriticalSection(&gCritSection);
        *lpdwValue = -1;
        return TRUE;
    }

    LIST_NODE* temp = glpList;
    DWORD data = temp->data;
    glpList = glpList->next;
    HeapFree(ghHeap, HEAP_ZERO_MEMORY, temp);

    wprintf(L"Удалено: %d\n", data);

    LeaveCriticalSection(&gCritSection);
    *lpdwValue = data;
    return TRUE;
}

DWORD WINAPI ProducerRoutine(
    _In_opt_ LPVOID param
) {
    srand(GetCurrentThreadId());
    while (gRunning) {
        if (ListEmplace(rand() % 1000) == FALSE) {
            return 1;
        }

        Sleep(200 + (rand() % 300));
    }

    return 0;
}

DWORD WINAPI ConsumerRoutine(
    _In_opt_ LPVOID param
) {
    srand(GetCurrentThreadId());

    while (gRunning) {
        DWORD value;
        if (ListPop(&value)) {
            if (value == -1) {
                break;
            }
        }
        else {
            return 1;
        }
        

        Sleep(300 + (rand() % 400));
    }

    return 0;
}

int wmain(int argc, WCHAR **argv) {
    _setmode(_fileno(stdout), _O_U16TEXT);
    ghHeap = GetProcessHeap();

    DWORD cProducers = 4;
    DWORD cConsumers = 2;
    LPHANDLE lphProducers = NULL;
    LPHANDLE lphConsumers = NULL;

    if (!SetConsoleCtrlHandler(StopHandler, TRUE)) {
        return 1;
    }

    InitializeCriticalSection(&gCritSection);
    InitializeConditionVariable(&gCondVariable);
    gdwcProducers = cProducers;

    lphProducers = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, sizeof(HANDLE) * cProducers);
    if (lphProducers == NULL) {
        goto cleanup;
    }

    lphConsumers = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, sizeof(HANDLE) * cConsumers);
    if (lphConsumers == NULL) {
        goto cleanup;
    }

    for (DWORD i = 0; i < cProducers; i++) {
        lphProducers[i] = CreateThread(NULL, 0, ProducerRoutine, NULL, 0, NULL);
        if (lphProducers[i] == NULL) {
            goto cleanup;
        }
    } 

    for (DWORD i = 0; i < cConsumers; i++) {
        lphConsumers[i] = CreateThread(NULL, 0, ConsumerRoutine, NULL, 0, NULL);
        if (lphConsumers[i] == NULL) {
            goto cleanup;
        }
    }

    WaitForMultipleObjects(cProducers, lphProducers, TRUE, INFINITE);
    WaitForMultipleObjects(cConsumers, lphConsumers, TRUE, INFINITE);


cleanup:
    GetErrorMessage();
    for (DWORD i = 0; i < cProducers && lphProducers != NULL; ++i) {
        if (lphProducers[i] != NULL) {
            CloseHandle(lphProducers[i]);
        }
    }

    for (DWORD i = 0; i < cConsumers && lphConsumers != NULL; ++i) {
        if (lphConsumers[i] != NULL) {
            CloseHandle(lphConsumers[i]);
        }
    }

    HeapFree(ghHeap, HEAP_ZERO_MEMORY, lphProducers);
    HeapFree(ghHeap, HEAP_ZERO_MEMORY, lphConsumers);

    while (glpList != NULL) {
        LIST_NODE* temp = glpList;
        glpList = glpList->next;
        HeapFree(ghHeap, HEAP_ZERO_MEMORY, temp);
    }

    DeleteCriticalSection(&gCritSection);
    return 0;
}
