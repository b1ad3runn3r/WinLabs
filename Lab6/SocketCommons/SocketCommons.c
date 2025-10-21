#include "pch.h"
#include "SocketCommons.h"
#include <stdio.h>

#pragma comment(lib, "Ws2_32.lib")

#define _countof(array) (sizeof(array) / sizeof(array[0]))

_Success_(return != FALSE) 
BOOL ReceiveFully(
    _In_ SOCKET s, 
    _Out_writes_bytes_(cb) LPBYTE buffer, 
    _In_ DWORD cb
) {
    DWORD dwTotal = 0;
    while (dwTotal < cb)
    {
        int iRec = recv(s, (char*)buffer + dwTotal, (int)(cb - dwTotal), 0);
        if (iRec == 0 || iRec == SOCKET_ERROR) {
            return FALSE;
        }

        dwTotal += (DWORD)iRec;
    }
    return TRUE;
}

_Success_(return != FALSE) 
BOOL SendFully(
    _In_ SOCKET s, 
    _In_reads_bytes_(cb) LPBYTE buffer, 
    _In_ DWORD cb
) {
    DWORD dwTotal = 0;
    while (dwTotal < cb)
    {
        int iSent = send(s, (const char*)buffer + dwTotal, (int)(cb - dwTotal), 0);
        if (iSent == SOCKET_ERROR) {
            return FALSE;
        }

        dwTotal += (DWORD)iSent;
    }
    return TRUE;
}

VOID GetErrorMessage(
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
        GetSystemDefaultLangID(),
        aBuf,
        _countof(aBuf),
        NULL
    );

    wprintf(L"%s\n", aBuf);
}

