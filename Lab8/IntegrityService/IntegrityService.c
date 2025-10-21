#include <IntegrityCommons.h>
#include <winsvc.h>
#include <strsafe.h>

#pragma comment(lib, "advapi32.lib")

#define SERVICE_NAME L"IntegrityMonitorService"
#define SERVICE_DISPLAY_NAME L"Integrity Monitor Service"
#define DEFAULT_LIST_PATH L"C:\\Temp\\IntegrityList.txt"
#define CHECK_INTERVAL 1800000 // 30 minutes

SERVICE_STATUS gServiceStatus;
SERVICE_STATUS_HANDLE gStatusHandle;
HANDLE ghStopEvent = NULL;
HANDLE ghHeap = NULL;

BOOL CheckIntegrity(LPCWSTR lpIntegrityListPath) {
    PINTEGRITY_ENTRY pStoredEntries = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, sizeof(INTEGRITY_ENTRY));
    if (pStoredEntries == NULL) {
        return FALSE;
    }

    DWORD dwStoredCount = 0;

    // Sleep(10000);

    if (!LoadIntegrityList(lpIntegrityListPath, &pStoredEntries, &dwStoredCount)) {
        ReportEventToLog(EVENTLOG_ERROR_TYPE, 1001, L"Failed to load integrity list", SERVICE_NAME);
        return FALSE;
    }

    BOOL bIntegrityValid = CheckIntegrityList(pStoredEntries, dwStoredCount, SERVICE_NAME);

    for (DWORD i = 0; i < dwStoredCount; i++) {
        HeapFree(ghHeap, 0, pStoredEntries[i].lpszObjectPath);
    }
    HeapFree(ghHeap, 0, pStoredEntries);

    return bIntegrityValid;
}

DWORD WINAPI MonitoringThread(LPVOID lpParam) {
    LPCWSTR lpIntegrityListPath = (LPCWSTR)lpParam;
    // Sleep(10000);

    CheckIntegrity(lpIntegrityListPath);

    while (WaitForSingleObject(ghStopEvent, CHECK_INTERVAL) == WAIT_TIMEOUT) {
        CheckIntegrity(lpIntegrityListPath);
    }

    return 0;
}

VOID WINAPI ServiceCtrlHandler(DWORD dwControl) {
    switch (dwControl) {
    case SERVICE_CONTROL_STOP:
        gServiceStatus.dwCurrentState = SERVICE_STOP_PENDING;
        SetServiceStatus(gStatusHandle, &gServiceStatus);
        SetEvent(ghStopEvent);
        break;
    default:
        break;
    }
}

VOID WINAPI ServiceMain(DWORD dwArgc, LPWSTR* lpszArgv) {
    ghHeap = GetProcessHeap();
    gStatusHandle = RegisterServiceCtrlHandlerW(SERVICE_NAME, ServiceCtrlHandler);
    if (!gStatusHandle) {
        return;
    }

    ZeroMemory(&gServiceStatus, sizeof(gServiceStatus));
    gServiceStatus.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    gServiceStatus.dwCurrentState = SERVICE_START_PENDING;
    gServiceStatus.dwControlsAccepted = SERVICE_ACCEPT_STOP;
    SetServiceStatus(gStatusHandle, &gServiceStatus);

    ghStopEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!ghStopEvent) {
        gServiceStatus.dwCurrentState = SERVICE_STOPPED;
        SetServiceStatus(gStatusHandle, &gServiceStatus);
        return;
    }

    LPCWSTR lpIntegrityListPath = NULL;
    if (dwArgc > 1) {
        lpIntegrityListPath = lpszArgv[1];
    }
    else {
        lpIntegrityListPath = DEFAULT_LIST_PATH;
    }

    gServiceStatus.dwCurrentState = SERVICE_RUNNING;
    SetServiceStatus(gStatusHandle, &gServiceStatus);

    HANDLE hMonitoringThread = CreateThread(NULL, 0, MonitoringThread, (LPVOID)lpIntegrityListPath, 0, NULL);
    if (hMonitoringThread) {
        WaitForSingleObject(hMonitoringThread, INFINITE);
        CloseHandle(hMonitoringThread);
    }

    CloseHandle(ghStopEvent);
    gServiceStatus.dwCurrentState = SERVICE_STOPPED;
    SetServiceStatus(gStatusHandle, &gServiceStatus);
}

int wmain(int argc, WCHAR **argv) {
    ghHeap = GetProcessHeap();

    SERVICE_TABLE_ENTRYW ServiceTable[] = {
        {SERVICE_NAME, ServiceMain},
        {NULL, NULL}
    };

    if (!StartServiceCtrlDispatcherW(ServiceTable)) {
        return GetLastError();
    }

    return 0;
}