#pragma once
#include <windows.h>

#define CHUNK_SIZE 8192
#define MD5_HASH_SIZE 16

typedef struct _INTEGRITY_ENTRY {
    LPSTR lpszObjectPath;
    BYTE Hash[MD5_HASH_SIZE];
} INTEGRITY_ENTRY, * PINTEGRITY_ENTRY;

_Success_(return != FALSE)
BOOL CalculateFileHash(
    _In_ LPCWSTR lpFilePath, 
    _Out_ PINTEGRITY_ENTRY pEntry
);

_Success_(return != FALSE)
BOOL CalculateRegistryValueHash(
    _In_ HKEY hKey, 
    _In_ LPCWSTR lpValueName, 
    _Out_ PINTEGRITY_ENTRY pEntry
);

_Success_(return != FALSE)
BOOL ScanFileSystemObject(
    _In_ LPCWSTR lpPath, 
    _Inout_ PINTEGRITY_ENTRY* ppEntries, 
    _Inout_ LPDWORD lpdwCount
);

_Success_(return != FALSE)
BOOL ScanRegistryObject(
    _In_ LPCWSTR lpPath, 
    _Inout_ PINTEGRITY_ENTRY* ppEntries,
    _Inout_ LPDWORD lpdwCount
);

_Success_(return != FALSE)
BOOL SaveIntegrityList(
    _In_ LPCWSTR lpOutputPath, 
    _In_ PINTEGRITY_ENTRY pEntries, 
    _In_ DWORD dwCount
);

_Success_(return != FALSE)
BOOL LoadIntegrityList(
    _In_ LPCWSTR lpInputPath, 
    _Inout_ PINTEGRITY_ENTRY* ppEntries, 
    _Inout_ LPDWORD lpdwCount
);

_Success_(return != FALSE)
BOOL CheckIntegrityList(
    _In_ PINTEGRITY_ENTRY pEntries,
    _In_ DWORD dwCount,
    _In_ LPCWSTR lpSource
);

VOID ReportEventToLog(
    _In_ WORD wType,
    _In_ DWORD dwEventID,
    _In_ LPCWSTR lpMessage,
    _In_ LPCWSTR lpEventSource
);

VOID GetErrorMessage(
    VOID
);

_Success_(return != FALSE)
BOOL IsValidObjectPath(
    _In_ LPCWSTR lpPath
);
