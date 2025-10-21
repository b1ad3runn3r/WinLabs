#pragma once
// #include <Windows.h>
#include <windows.h>

typedef struct _BLOCKED_ITEM {
    WCHAR* pszSerial;
    struct _BLOCKED_ITEM* pNext;
} BLOCKED_ITEM, *LPBLOCKED_ITEM;

_Success_(return != FALSE)
BOOL RegisterForDeviceNotifications(
    _In_ HWND hWnd
);

VOID HandleDeviceChange(
    _In_ WPARAM wParam, 
    _In_ LPARAM lParam
);

_Success_(return != NULL)
WCHAR* ParseSerialFromDevicePath(
    _In_ LPCWSTR pszDevicePath
);

VOID LogEvent(
    _In_ WORD wType, 
    _Printf_format_string_ LPCWSTR pszFormat,
    ...
);

VOID LogToFile(
    _In_ LPCWSTR pszMessage
);

VOID LoadBlockedList(
    _In_ LPCWSTR pszConfigPath
);

_Success_(return != FALSE)
BOOL IsBlockedSerial(
    _In_ LPCWSTR pszSerial
);

_Success_(return != FALSE)
BOOL DisableDeviceByInterfaceName(
    _In_ LPCWSTR pszInterfaceName
);

_Success_(return != NULL)
WCHAR* ReadRegistryString(
    _In_ HKEY hRoot, 
    _In_ LPCWSTR pszSubKey, 
    _In_ LPCWSTR pszValueName, 
    _In_ LPCWSTR pszDefault
);

