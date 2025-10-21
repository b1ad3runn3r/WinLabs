#pragma once
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>

_Success_(return != FALSE)
BOOL ReceiveFully(
    _In_ SOCKET s,
    _Out_writes_bytes_(cb) LPBYTE buffer,
    _In_ DWORD cb
);

_Success_(return != FALSE)
BOOL SendFully(
    _In_ SOCKET s,
    _In_reads_bytes_(cb) LPBYTE buffer,
    _In_ DWORD cb
);

VOID GetErrorMessage(
    VOID
);
