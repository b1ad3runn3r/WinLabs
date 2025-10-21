#include <windows.h>
#include <winsvc.h>

#include <stdio.h>
#include "Config.h"
#include "Utils.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "user32.lib")

HANDLE                  ghHeap = NULL;
SERVICE_STATUS_HANDLE   ghServiceStatusHandle = NULL;
SERVICE_STATUS          gserviceStatus = { 0 };
HANDLE                  ghStopEvent = NULL;
HWND                    ghMsgWindow = NULL;
HDEVNOTIFY              ghDevNotify = NULL;
LPBLOCKED_ITEM          glpBlockedList = NULL;

LRESULT CALLBACK MsgWindowProc(
    _In_ HWND hWnd, 
    _In_ UINT uMsg, 
    _In_ WPARAM wParam, 
    _In_ LPARAM lParam
) {
    if (uMsg == WM_DEVICECHANGE) {
        HandleDeviceChange(wParam, lParam);
    }
    else if (uMsg == WM_CREATE) {
    }

    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

DWORD WINAPI MsgWindowThread(
    _In_opt_ LPVOID lpParam
) {
    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = MsgWindowProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = WND_CLASS_NAME;

    RegisterClassW(&wc);

    ghMsgWindow = CreateWindowEx(
        0,
        wc.lpszClassName,
        L"",
        0,
        0,
        0,
        0,
        0,
        HWND_MESSAGE,
        NULL,
        wc.hInstance,
        NULL
    );

    if (ghMsgWindow) {
        RegisterForDeviceNotifications(ghMsgWindow);
        MSG msg;
        while (GetMessage(&msg, NULL, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        DestroyWindow(ghMsgWindow);
        ghMsgWindow = NULL;
    }
    return 0;
}

DWORD WINAPI ServiceCtrlHandlerEx(
    _In_ DWORD dwControl,
    _In_opt_ DWORD dwEventType,
    _In_opt_ LPVOID lpEventData,
    _In_opt_ LPVOID lpContext
) {
    switch (dwControl) {
    case SERVICE_CONTROL_STOP:
    case SERVICE_CONTROL_SHUTDOWN:
        gserviceStatus.dwCurrentState = SERVICE_STOP_PENDING;
        SetServiceStatus(ghServiceStatusHandle, &gserviceStatus);
        if (ghStopEvent) {
            SetEvent(ghStopEvent);
        }
        return NO_ERROR;

    default:
        return ERROR_CALL_NOT_IMPLEMENTED;
    }
}

VOID WINAPI ServiceMain(
    _In_ DWORD argc, 
    _In_ LPWSTR* argv
) {
    ghServiceStatusHandle = RegisterServiceCtrlHandlerEx(SERVICE_NAME, (LPHANDLER_FUNCTION_EX)ServiceCtrlHandlerEx, NULL);
    gserviceStatus.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    gserviceStatus.dwControlsAccepted = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN;
    gserviceStatus.dwCurrentState = SERVICE_START_PENDING;
    SetServiceStatus(ghServiceStatusHandle, &gserviceStatus);

    ghStopEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (ghStopEvent == NULL) {
        gserviceStatus.dwCurrentState = SERVICE_STOPPED;
        SetServiceStatus(ghServiceStatusHandle, &gserviceStatus);
        return;
    }

    HANDLE hThread = CreateThread(NULL, 0, MsgWindowThread, NULL, 0, NULL);
    if (hThread == NULL) {
        gserviceStatus.dwCurrentState = SERVICE_STOPPED;
        SetServiceStatus(ghServiceStatusHandle, &gserviceStatus);
        return;
    }

    WCHAR* pszLogPath = ReadRegistryString(HKEY_LOCAL_MACHINE, SERVICE_REGISTRY_PARAMS_PATH, REGISTRY_VALUE_LOG_FILE, DEFAULT_LOG_FILE);
    WCHAR* pszConfigPath = ReadRegistryString(HKEY_LOCAL_MACHINE, SERVICE_REGISTRY_PARAMS_PATH, REGISTRY_VALUE_CONFIG_FILE, DEFAULT_CONFIG_FILE);

    LoadBlockedList(pszConfigPath);

    HeapFree(ghHeap, 0, pszConfigPath);
    HeapFree(ghHeap, 0, pszLogPath);

    gserviceStatus.dwCurrentState = SERVICE_RUNNING;
    SetServiceStatus(ghServiceStatusHandle, &gserviceStatus);

    WaitForSingleObject(ghStopEvent, INFINITE);
    if (ghMsgWindow) {
        PostMessageW(ghMsgWindow, WM_QUIT, 0, 0);
    }

    WaitForSingleObject(hThread, INFINITE);
    if (ghDevNotify) {
        UnregisterDeviceNotification(ghDevNotify);
        ghDevNotify = NULL;
    }

    if (ghStopEvent) {
        CloseHandle(ghStopEvent);
        ghStopEvent = NULL;
    }

    LPBLOCKED_ITEM p = glpBlockedList;
    while (p) {
        BLOCKED_ITEM* nx = p->pNext;
        HeapFree(ghHeap, 0, p->pszSerial);
        HeapFree(ghHeap, 0, p);
        p = nx;
    }

    glpBlockedList = NULL;
    gserviceStatus.dwCurrentState = SERVICE_STOPPED;
    SetServiceStatus(ghServiceStatusHandle, &gserviceStatus);
}

int wmain(int argc, WCHAR **argv) {
    ghHeap = GetProcessHeap();
    SERVICE_TABLE_ENTRY st[] = {
        { (LPWSTR)SERVICE_NAME, (LPSERVICE_MAIN_FUNCTION) ServiceMain },
        { NULL, NULL }
    };

    StartServiceCtrlDispatcherW(st);
    return 0;
}
