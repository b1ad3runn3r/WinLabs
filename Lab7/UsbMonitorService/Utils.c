#include "Utils.h"
#include "Config.h"

#include <dbt.h>
#include <strsafe.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <windows.h>

extern HDEVNOTIFY ghDevNotify;
extern HANDLE ghHeap;
extern LPBLOCKED_ITEM glpBlockedList;

_Success_(return != FALSE)
BOOL RegisterForDeviceNotifications(
    _In_ HWND hWnd
) {
    DEV_BROADCAST_DEVICEINTERFACE_W filter;

    ZeroMemory(&filter, sizeof(filter));
    filter.dbcc_size = sizeof(filter);
    filter.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
    filter.dbcc_classguid = GUID_DEVINTERFACE_USB_DEVICE;
    ghDevNotify = RegisterDeviceNotification(hWnd, &filter, DEVICE_NOTIFY_WINDOW_HANDLE);

    return (ghDevNotify != NULL);
}

VOID HandleDeviceChange(
    _In_ WPARAM wParam, 
    _In_ LPARAM lParam
) {
    if (lParam == 0) {
        return;
    }

    PDEV_BROADCAST_HDR pHdr = (PDEV_BROADCAST_HDR)lParam;
    if (pHdr->dbch_devicetype != DBT_DEVTYP_DEVICEINTERFACE) {
        return;
    }

    PDEV_BROADCAST_DEVICEINTERFACE_W pDevInf = (PDEV_BROADCAST_DEVICEINTERFACE_W)pHdr;
    WCHAR* pszDevicePath = pDevInf->dbcc_name;
    WCHAR* pszSerial = ParseSerialFromDevicePath(pszDevicePath);

    if (wParam == DBT_DEVICEARRIVAL) {
        if (pszSerial) {
            LogEvent(EVENTLOG_INFORMATION_TYPE, L"USB device ARRIVAL serial=%s", pszSerial);
            WCHAR msg[1024];
            StringCchPrintf(msg, 1024, L"ARRIVAL: %s (serial=%s)\r\n", pszDevicePath, pszSerial);
            LogToFile(msg);

            if (IsBlockedSerial(pszSerial)) {
                LogEvent(EVENTLOG_WARNING_TYPE, L"Blocked USB device detected serial=%s - attempting disable", pszSerial);
                DisableDeviceByInterfaceName(pszDevicePath);
            }
        }
        else {
            LogEvent(EVENTLOG_INFORMATION_TYPE, L"USB device ARRIVAL path=%s", pszDevicePath);
            WCHAR msg[1024];
            StringCchPrintf(msg, 1024, L"ARRIVAL: %s\r\n", pszDevicePath);
            LogToFile(msg);
        }
    }
    else if (wParam == DBT_DEVICEREMOVECOMPLETE) {
        if (pszSerial) {
            LogEvent(EVENTLOG_INFORMATION_TYPE, L"USB device REMOVED serial=%s", pszSerial);
            WCHAR msg[1024];
            StringCchPrintf(msg, 1024, L"REMOVED: %s (serial=%s)\r\n", pszDevicePath, pszSerial);
            LogToFile(msg);
        }
        else {
            LogEvent(EVENTLOG_INFORMATION_TYPE, L"USB device REMOVED path=%s", pszDevicePath);
            WCHAR msg[1024];
            StringCchPrintf(msg, 1024, L"REMOVED: %s\r\n", pszDevicePath);
            LogToFile(msg);
        }
    }
    if (pszSerial) {
        HeapFree(ghHeap, 0, pszSerial);
    }
}

_Success_(return != NULL)
WCHAR* ParseSerialFromDevicePath(
    _In_ LPCWSTR pszDevicePath
) {
    if (!pszDevicePath) {
        return NULL;
    }

    LPCWSTR p = pszDevicePath;
    LPCWSTR lastHash = NULL;
    LPCWSTR prevHash = NULL;

    while (*p) {
        if (*p == L'#') {
            prevHash = lastHash;
            lastHash = p;
        }
        p++;
    }

    if (lastHash && prevHash) {
        LPCWSTR start = prevHash + 1;
        LPCWSTR end = lastHash;
        size_t len = end - start;
        if (len > 0) {
            WCHAR* psz = (WCHAR*)HeapAlloc(ghHeap, 0, (len + 1) * sizeof(WCHAR));
            if (psz) {
                wcsncpy_s(psz, len + 1, start, len);
                psz[len] = 0;
                return psz;
            }
        }
    }
    LPCWSTR lastBackslash = wcsrchr(pszDevicePath, L'\\');
    if (lastBackslash && *(lastBackslash + 1)) {
        LPCWSTR start = lastBackslash + 1;
        size_t len = wcslen(start);
        WCHAR* psz = (WCHAR*)HeapAlloc(ghHeap, 0, (len + 1) * sizeof(WCHAR));
        if (psz) {
            StringCchCopy(psz, len + 1, start);
            return psz;
        }
    }
    return NULL;
}

VOID LogEvent(
    _In_ WORD wType, 
    _Printf_format_string_ LPCWSTR pszFormat,
    ...
) {
    HANDLE hEventSource = RegisterEventSource(NULL, SERVICE_NAME);

    if (hEventSource) {
        WCHAR szBuffer[1024];
        va_list args;

        va_start(args, pszFormat);
        StringCchVPrintf(szBuffer, 1024, pszFormat, args);
        va_end(args);

        LPCWSTR msgs[1];
        msgs[0] = szBuffer;
        ReportEvent(hEventSource, wType, 0, 0x1000, NULL, 1, 0, msgs, NULL);
        DeregisterEventSource(hEventSource);
    }
}

VOID LogToFile(
    _In_ LPCWSTR pszMessage
) {
    WCHAR* pszLogPath = ReadRegistryString(
        HKEY_LOCAL_MACHINE, 
        SERVICE_REGISTRY_PARAMS_PATH, 
        REGISTRY_VALUE_LOG_FILE, 
        DEFAULT_LOG_FILE
    );

    HANDLE hFile = CreateFile(
        pszLogPath, 
        FILE_APPEND_DATA, 
        FILE_SHARE_READ | FILE_SHARE_WRITE, 
        NULL, 
        OPEN_ALWAYS, 
        FILE_ATTRIBUTE_NORMAL, 
        NULL
    );

    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD dwWritten = 0;
        int utf8len = WideCharToMultiByte(CP_UTF8, 0, pszMessage, (DWORD)wcslen(pszMessage), NULL, 0, 0, NULL);
        if (utf8len > 0) {
            LPBYTE lpBuf = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, (utf8len + 1) * sizeof(BYTE));
            if (lpBuf == NULL) {
                CloseHandle(hFile);
                HeapFree(ghHeap, 0, pszLogPath);
                return;
            }

            WideCharToMultiByte(CP_UTF8, 0, pszMessage, (DWORD)wcslen(pszMessage), lpBuf, utf8len, 0, NULL);
            WriteFile(hFile, lpBuf, utf8len, 0, NULL);
            CloseHandle(hFile);
            HeapFree(ghHeap, 0, lpBuf);
        }
    }

    HeapFree(ghHeap, 0, pszLogPath);
}

_Success_(return != NULL)
WCHAR* ReadRegistryString(
    _In_ HKEY hRoot, 
    _In_ LPCWSTR pszSubKey, 
    _In_ LPCWSTR pszValueName, 
    _In_ LPCWSTR pszDefault
) {
    HKEY hKey = NULL;
    LPWSTR pszRet = NULL;
    if (RegOpenKeyExW(hRoot, pszSubKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD dwType = 0;
        DWORD dwSize = 0;
        if (RegQueryValueEx(hKey, pszValueName, NULL, &dwType, NULL, &dwSize) == ERROR_SUCCESS && dwSize > 0) {
            pszRet = HeapAlloc(ghHeap, 0, dwSize + sizeof(WCHAR));
            if (pszRet) {
                RegQueryValueEx(hKey, pszValueName, NULL, &dwType, (LPBYTE)pszRet, &dwSize);

                if (dwType != REG_EXPAND_SZ && dwType != REG_SZ) {
                    HeapFree(ghHeap, 0, pszRet);
                    pszRet = NULL;
                }
                else {
                    size_t len = wcslen(pszRet);
                    LPWSTR tmp = NULL;
                    tmp = HeapReAlloc(ghHeap, 0, pszRet, (len + 1) * sizeof(WCHAR));
                    if (tmp == NULL) {
                        RegCloseKey(hKey);
                        HeapFree(ghHeap, 0, pszRet);
                        return NULL;
                    }
                    pszRet = tmp;
                }
            }
        }
        RegCloseKey(hKey);
    }
    if (!pszRet) {
        size_t len = wcslen(pszDefault);
        pszRet = HeapAlloc(ghHeap, 0, (len + 1) * sizeof(WCHAR));
        if (pszRet == NULL) {
            return NULL;
        }

        StringCchCopy(pszRet, len + 1, pszDefault);
    }
    return pszRet;
}

VOID LoadBlockedList(
    _In_ LPCWSTR pszConfigPath
) {
    if (pszConfigPath == NULL) {
        return;
    }

    HANDLE hFile = CreateFile(
        pszConfigPath, 
        GENERIC_READ, 
        FILE_SHARE_READ, 
        NULL, 
        OPEN_EXISTING, 
        FILE_ATTRIBUTE_NORMAL, 
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE) {
        return;
    }

    DWORD dwSize = GetFileSize(hFile, NULL);
    if (dwSize == INVALID_FILE_SIZE) {
        CloseHandle(hFile);
        return;
    }

    LPBYTE lpBuf = HeapAlloc(ghHeap, 0, dwSize + 2);
    if (lpBuf == NULL) {
        CloseHandle(hFile);
        return;
    }

    DWORD dwRead = 0;
    if (ReadFile(hFile, lpBuf, dwSize, &dwRead, NULL) == FALSE) {
        CloseHandle(hFile);
        HeapFree(ghHeap, 0, lpBuf);
        return;
    }

    CloseHandle(hFile);

    int outLen = MultiByteToWideChar(CP_UTF8, 0, (LPCCH)lpBuf, dwRead, NULL, 0);
    if (outLen > 0) {
        LPWSTR lpsz = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, (outLen + 1) * sizeof(WCHAR));
        if (lpsz == NULL) {
            HeapFree(ghHeap, 0, lpBuf);
            return;
        }

        MultiByteToWideChar(CP_UTF8, 0, (LPCCH)lpBuf, dwRead, lpsz, outLen);
        lpsz[outLen] = 0;

        WCHAR* ctx = NULL;
        WCHAR* token = wcstok_s(lpsz, L"\r\n", &ctx);

        while (token) {
            size_t len = wcslen(token);
            if (len) {
                LPBLOCKED_ITEM lpItem = HeapAlloc(ghHeap, 0, sizeof(BLOCKED_ITEM));
                if (lpItem == NULL) {
                    HeapFree(ghHeap, 0, lpBuf);
                    HeapFree(ghHeap, 0, lpsz);
                    return;
                }

                lpItem->pszSerial = HeapAlloc(ghHeap, 0, (len + 1) * sizeof(WCHAR));
                if (lpItem->pszSerial == NULL) {
                    HeapFree(ghHeap, 0, lpBuf);
                    HeapFree(ghHeap, 0, lpsz);
                    // HeapFree(ghHeap, 0, lpItem); - will be freed already
                    return;
                }

                StringCchCopyW(lpItem->pszSerial, len + 1, token);
                lpItem->pNext = glpBlockedList;
                glpBlockedList = lpItem;
            }
            token = wcstok_s(NULL, L"\r\n", &ctx);
        }
        HeapFree(ghHeap, 0, lpsz);
    }

    HeapFree(ghHeap, 0, lpBuf);
}

_Success_(return != FALSE)
BOOL IsBlockedSerial(
    _In_ LPCWSTR lpszSerial
) {
    if (lpszSerial == NULL) {
        return FALSE;
    }

    MessageBox(NULL, L"AAAAAAAAA", L"BBBBBBBBB", MB_OK);

    LPBLOCKED_ITEM p = glpBlockedList;
    while (p) {
        if (_wcsicmp(p->pszSerial, lpszSerial) == 0) {
            return TRUE;
        }
        p = p->pNext;
    }
    return FALSE;
}

_Success_(return != FALSE)
BOOL DisableDeviceByInterfaceName(
    _In_ LPCWSTR pszInterfaceName
) {
    if (!pszInterfaceName) {
        return FALSE;
    }

    HDEVINFO hDevInfo = SetupDiGetClassDevsW(&GUID_DEVINTERFACE_USB_DEVICE, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (hDevInfo == INVALID_HANDLE_VALUE) {
        return FALSE;
    }

    SP_DEVICE_INTERFACE_DATA ifData = { 0 };

    ifData.cbSize = sizeof(ifData);
    DWORD i = 0;
    BOOL bResult = FALSE;

    while (SetupDiEnumDeviceInterfaces(hDevInfo, NULL, &GUID_DEVINTERFACE_USB_DEVICE, i, &ifData)) {
        DWORD requiredSize = 0;
        SetupDiGetDeviceInterfaceDetailW(hDevInfo, &ifData, NULL, 0, &requiredSize, NULL);
        PSP_DEVICE_INTERFACE_DETAIL_DATA pDetail = HeapAlloc(ghHeap, 0, requiredSize);
        if (pDetail) {
            pDetail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA);

            SP_DEVINFO_DATA devInfo = { 0 };

            devInfo.cbSize = sizeof(devInfo);
            if (SetupDiGetDeviceInterfaceDetailW(hDevInfo, &ifData, pDetail, requiredSize, NULL, &devInfo)) {
                if (_wcsicmp(pszInterfaceName, pDetail->DevicePath) == 0) {
                    SP_PROPCHANGE_PARAMS propChangeParams = { 0 };

                    propChangeParams.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER);
                    propChangeParams.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
                    propChangeParams.StateChange = DICS_DISABLE;
                    propChangeParams.Scope = DICS_FLAG_GLOBAL;
                    propChangeParams.HwProfile = 0;

                    SP_CLASSINSTALL_HEADER header = { 0 };

                    header.cbSize = sizeof(header);

                    SetupDiSetClassInstallParams(
                        hDevInfo, 
                        &devInfo, 
                        (PSP_CLASSINSTALL_HEADER)&propChangeParams, 
                        sizeof(propChangeParams)
                    );

                    if (SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, hDevInfo, &devInfo)) {
                        bResult = TRUE;
                    }
                }
            }
            HeapFree(ghHeap, 0, pDetail);
        }

        if (bResult) {
            break;
        }

        i++;
    }
    SetupDiDestroyDeviceInfoList(hDevInfo);
    return bResult;
}
