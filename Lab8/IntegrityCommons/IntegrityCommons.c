#include "pch.h"
#include "IntegrityCommons.h"
#include <bcrypt.h>
#include <strsafe.h>

#pragma comment(lib, "bcrypt.lib")

extern HANDLE ghHeap;

static BOOL HashData(PBYTE pbData, DWORD cbData, PBYTE pHash) {
    BCRYPT_ALG_HANDLE hAlgorithm = NULL;
    BCRYPT_HASH_HANDLE hHash = NULL;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&hAlgorithm, BCRYPT_MD5_ALGORITHM, NULL, 0);
    if (!BCRYPT_SUCCESS(status)) return FALSE;

    status = BCryptCreateHash(hAlgorithm, &hHash, NULL, 0, NULL, 0, 0);
    if (!BCRYPT_SUCCESS(status)) {
        BCryptCloseAlgorithmProvider(hAlgorithm, 0);
        return FALSE;
    }

    status = BCryptHashData(hHash, pbData, cbData, 0);
    if (!BCRYPT_SUCCESS(status)) {
        BCryptDestroyHash(hHash);
        BCryptCloseAlgorithmProvider(hAlgorithm, 0);
        return FALSE;
    }

    status = BCryptFinishHash(hHash, pHash, MD5_HASH_SIZE, 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlgorithm, 0);
    return BCRYPT_SUCCESS(status);
}

_Success_(return != FALSE)
BOOL CalculateFileHash(
    _In_ LPCWSTR lpFilePath,
    _Out_ PINTEGRITY_ENTRY pEntry
) {
    HANDLE hFile = CreateFileW(
        lpFilePath, 
        GENERIC_READ, 
        FILE_SHARE_READ, 
        NULL, 
        OPEN_EXISTING, 
        FILE_ATTRIBUTE_NORMAL, 
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE) {
        return FALSE;
    }

    BCRYPT_ALG_HANDLE hAlgorithm = NULL;
    BCRYPT_HASH_HANDLE hHash = NULL;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&hAlgorithm, BCRYPT_MD5_ALGORITHM, NULL, 0);
    if (!BCRYPT_SUCCESS(status)) {
        CloseHandle(hFile);
        return FALSE;
    }

    status = BCryptCreateHash(hAlgorithm, &hHash, NULL, 0, NULL, 0, 0);
    if (!BCRYPT_SUCCESS(status)) {
        CloseHandle(hFile);
        BCryptCloseAlgorithmProvider(hAlgorithm, 0);
        return FALSE;
    }

    BYTE buffer[CHUNK_SIZE];
    DWORD dwBytesRead;
    while (ReadFile(hFile, buffer, CHUNK_SIZE, &dwBytesRead, NULL) && dwBytesRead > 0) {
        status = BCryptHashData(hHash, buffer, dwBytesRead, 0);
        if (!BCRYPT_SUCCESS(status)) {
            BCryptDestroyHash(hHash);
            BCryptCloseAlgorithmProvider(hAlgorithm, 0);
            CloseHandle(hFile);
            return FALSE;
        }
    }

    status = BCryptFinishHash(hHash, pEntry->Hash, MD5_HASH_SIZE, 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlgorithm, 0);
    CloseHandle(hFile);
    return BCRYPT_SUCCESS(status);
}

_Success_(return != FALSE)
BOOL CalculateRegistryValueHash(
    _In_ HKEY hKey,
    _In_ LPCWSTR lpValueName,
    _Out_ PINTEGRITY_ENTRY pEntry
) {
    DWORD dwType, dwDataSize;
    if (RegQueryValueExW(hKey, lpValueName, NULL, &dwType, NULL, &dwDataSize) != ERROR_SUCCESS) return FALSE;

    PBYTE pbData = HeapAlloc(ghHeap, 0, dwDataSize);
    if (!pbData) return FALSE;

    if (RegQueryValueExW(hKey, lpValueName, NULL, NULL, pbData, &dwDataSize) != ERROR_SUCCESS) {
        HeapFree(ghHeap, 0, pbData);
        return FALSE;
    }

    BOOL bResult = HashData(pbData, dwDataSize, pEntry->Hash);
    HeapFree(ghHeap, 0, pbData);
    return bResult;
}

static BOOL AddEntryToList(PINTEGRITY_ENTRY *ppEntries, LPDWORD lpdwCount, LPCSTR pszPath, PBYTE pHash) {
    PINTEGRITY_ENTRY pNewEntries = HeapReAlloc(ghHeap, 0, *ppEntries, (*lpdwCount + 1) * sizeof(INTEGRITY_ENTRY));
    if (!pNewEntries) {
        return FALSE;
    }

    *ppEntries = pNewEntries;
    // PINTEGRITY_ENTRY pEntry = &(*ppEntries)[*lpdwCount];
    PINTEGRITY_ENTRY pEntry = *ppEntries + *lpdwCount;

    SIZE_T pathLen = strlen(pszPath);
    pEntry->lpszObjectPath = HeapAlloc(ghHeap, 0, pathLen + 1);
    if (!pEntry->lpszObjectPath) return FALSE;

    StringCchCopyA(pEntry->lpszObjectPath, pathLen + 1, pszPath);
    CopyMemory(pEntry->Hash, pHash, MD5_HASH_SIZE);
    (*lpdwCount)++;
    return TRUE;
}

static VOID ConvertPathToUTF8(LPCWSTR lpWidePath, LPSTR* ppszUtf8Path) {
    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, lpWidePath, -1, NULL, 0, NULL, NULL);
    *ppszUtf8Path = HeapAlloc(ghHeap, 0, utf8Len);
    if (*ppszUtf8Path) {
        WideCharToMultiByte(CP_UTF8, 0, lpWidePath, -1, *ppszUtf8Path, utf8Len, NULL, NULL);
    }
}

_Success_(return != FALSE)
BOOL ScanFileSystemObject(
    _In_ LPCWSTR lpPath,
    _Inout_ PINTEGRITY_ENTRY * ppEntries,
    _Inout_ LPDWORD lpdwCount
) {
    WCHAR searchPath[MAX_PATH];
    StringCchCopyW(searchPath, MAX_PATH, lpPath);
    StringCchCatW(searchPath, MAX_PATH, L"\\*");

    WIN32_FIND_DATAW findData;
    HANDLE hFind = FindFirstFileW(searchPath, &findData);
    if (hFind == INVALID_HANDLE_VALUE) return FALSE;

    do {
        if (wcscmp(findData.cFileName, L".") == 0 || wcscmp(findData.cFileName, L"..") == 0) continue;

        WCHAR fullPath[MAX_PATH];
        StringCchCopyW(fullPath, MAX_PATH, lpPath);
        StringCchCatW(fullPath, MAX_PATH, L"\\");
        StringCchCatW(fullPath, MAX_PATH, findData.cFileName);

        LPSTR pszUtf8Path = NULL;
        ConvertPathToUTF8(fullPath, &pszUtf8Path);
        if (!pszUtf8Path) {
            FindClose(hFind);
            return FALSE;
        }

        if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!ScanFileSystemObject(fullPath, ppEntries, lpdwCount)) {
                HeapFree(ghHeap, 0, pszUtf8Path);
                FindClose(hFind);
                return FALSE;
            }
        }
        else {
            INTEGRITY_ENTRY entry;
            if (CalculateFileHash(fullPath, &entry)) {
                if (!AddEntryToList(ppEntries, lpdwCount, pszUtf8Path, entry.Hash)) {
                    HeapFree(ghHeap, 0, pszUtf8Path);
                    FindClose(hFind);
                    return FALSE;
                }
            }
        }
        HeapFree(ghHeap, 0, pszUtf8Path);
    } while (FindNextFileW(hFind, &findData));

    FindClose(hFind);
    return TRUE;
}

_Success_(return != FALSE)
BOOL ScanRegistryObject(
    _In_ LPCWSTR lpPath,
    _Inout_ PINTEGRITY_ENTRY * ppEntries,
    _Inout_ LPDWORD lpdwCount
) {
    HKEY hRootKey;
    LPCWSTR subKey = wcschr(lpPath, L'\\');
    if (!subKey) {
        return FALSE;
    }
    subKey++;

    if (wcsstr(lpPath, L"HKEY_LOCAL_MACHINE") == lpPath + 10) {
        hRootKey = HKEY_LOCAL_MACHINE;
        subKey += wcslen(L"HKEY_LOCAL_MACHINE") + 1;
    }
    else if (wcsstr(lpPath, L"HKEY_CURRENT_USER") == lpPath + 10) {
        hRootKey = HKEY_CURRENT_USER;
        subKey += wcslen(L"HKEY_CURRENT_USER") + 1;
    }
    else if (wcsstr(lpPath, L"HKEY_CURRENT_CONFIG") == lpPath + 10) {
        hRootKey = HKEY_CURRENT_CONFIG;
        subKey += wcslen(L"HKEY_CURRENT_CONFIG") + 1;
    }
    else {
        return FALSE;
    }

    HKEY hKey;
    if (RegOpenKeyEx(hRootKey, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return FALSE;
    }

    DWORD dwMaxValueNameLen, dwMaxValueDataLen, dwValueCount;
    if (RegQueryInfoKey(
        hKey, 
        NULL, 
        NULL, 
        NULL, 
        NULL, 
        NULL, 
        NULL, 
        &dwValueCount, 
        &dwMaxValueNameLen, 
        &dwMaxValueDataLen, 
        NULL, 
        NULL
    ) != ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return FALSE;
    }

    if (dwValueCount > 0) {
        WCHAR* valueName = HeapAlloc(ghHeap, 0, (dwMaxValueNameLen + 1) * sizeof(WCHAR));
        if (!valueName) {
            RegCloseKey(hKey);
            return FALSE;
        }

        for (DWORD i = 0; i < dwValueCount; i++) {
            DWORD dwValueNameSize = dwMaxValueNameLen + 1;
            if (RegEnumValue(
                hKey, 
                i, 
                valueName, 
                &dwValueNameSize, 
                NULL, 
                NULL, 
                NULL, 
                NULL
            ) == ERROR_SUCCESS) {
                WCHAR fullValuePath[MAX_PATH];
                StringCchCopy(fullValuePath, MAX_PATH, lpPath);
                StringCchCat(fullValuePath, MAX_PATH, L"\\");
                StringCchCat(fullValuePath, MAX_PATH, valueName);

                LPSTR pszUtf8Path = NULL;
                ConvertPathToUTF8(fullValuePath, &pszUtf8Path);
                if (!pszUtf8Path) {
                    HeapFree(ghHeap, 0, valueName);
                    RegCloseKey(hKey);
                    return FALSE;
                }

                INTEGRITY_ENTRY entry;
                if (CalculateRegistryValueHash(hKey, valueName, &entry)) {
                    if (!AddEntryToList(ppEntries, lpdwCount, pszUtf8Path, entry.Hash)) {
                        HeapFree(ghHeap, 0, pszUtf8Path);
                        HeapFree(ghHeap, 0, valueName);
                        RegCloseKey(hKey);
                        return FALSE;
                    }
                }
                HeapFree(ghHeap, 0, pszUtf8Path);
            }
        }
        HeapFree(ghHeap, 0, valueName);
    }

    DWORD dwMaxSubkeyLen, dwSubkeyCount;
    if (RegQueryInfoKey(
        hKey, 
        NULL, 
        NULL, 
        NULL, 
        &dwSubkeyCount, 
        &dwMaxSubkeyLen, 
        NULL, 
        NULL, 
        NULL, 
        NULL, 
        NULL, 
        NULL
    ) != ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return FALSE;
    }

    if (dwSubkeyCount > 0) {
        WCHAR* subkeyName = HeapAlloc(ghHeap, 0, (dwMaxSubkeyLen + 1) * sizeof(WCHAR));
        if (!subkeyName) {
            RegCloseKey(hKey);
            return FALSE;
        }

        for (DWORD i = 0; i < dwSubkeyCount; i++) {
            DWORD dwSubkeyNameSize = dwMaxSubkeyLen + 1;
            if (RegEnumKeyEx(hKey, i, subkeyName, &dwSubkeyNameSize, NULL, NULL, NULL, NULL) == ERROR_SUCCESS) {
                WCHAR fullSubkeyPath[MAX_PATH];
                StringCchCopy(fullSubkeyPath, MAX_PATH, lpPath);
                StringCchCat(fullSubkeyPath, MAX_PATH, L"\\");
                StringCchCat(fullSubkeyPath, MAX_PATH, subkeyName);

                if (!ScanRegistryObject(fullSubkeyPath, ppEntries, lpdwCount)) {
                    HeapFree(ghHeap, 0, subkeyName);
                    RegCloseKey(hKey);
                    return FALSE;
                }
            }
        }
        HeapFree(ghHeap, 0, subkeyName);
    }

    RegCloseKey(hKey);
    return TRUE;
}

static VOID HashToHexString(PBYTE pHash, LPSTR pszHexString) {
    for (int i = 0; i < MD5_HASH_SIZE; i++) {
        StringCchPrintfA(&pszHexString[i * 2], 3, "%02x", pHash[i]);
    }
}

_Success_(return != FALSE)
BOOL SaveIntegrityList(
    _In_ LPCWSTR lpOutputPath,
    _In_ PINTEGRITY_ENTRY pEntries,
    _In_ DWORD dwCount
) {
    if (wcsstr(lpOutputPath, L"REGISTRY:") == lpOutputPath) {
        HKEY hRootKey;
        LPCWSTR subKey = wcschr(lpOutputPath + 9, L'\\');
        if (!subKey) {
            return FALSE;
        }

        WCHAR keyPath[MAX_PATH];
        StringCchCopy(keyPath, MAX_PATH, subKey + 1);
        LPWSTR valueName = wcsrchr(keyPath, L'\\');
        if (!valueName) {
            return FALSE;
        }

        *valueName = L'\0';
        valueName++;

        if (wcsstr(lpOutputPath, L"HKEY_LOCAL_MACHINE") == lpOutputPath + 10) {
            hRootKey = HKEY_LOCAL_MACHINE;
            subKey += wcslen(L"HKEY_LOCAL_MACHINE") + 1;
        }
        else if (wcsstr(lpOutputPath, L"HKEY_CURRENT_USER") == lpOutputPath + 10) {
            hRootKey = HKEY_CURRENT_USER;
            subKey += wcslen(L"HKEY_CURRENT_USER") + 1;
        }
        else if (wcsstr(lpOutputPath, L"HKEY_CURRENT_CONFIG") == lpOutputPath + 10) {
            hRootKey = HKEY_CURRENT_CONFIG;
            subKey += wcslen(L"HKEY_CURRENT_CONFIG") + 1;
        }
        else {
            return FALSE;
        }

        HKEY hKey;
        if (RegCreateKeyEx(hRootKey, keyPath, 0, NULL, 0, KEY_WRITE, NULL, &hKey, NULL) != ERROR_SUCCESS) {
            return FALSE;
        }

        DWORD dwTotalSize = 0;
        for (DWORD i = 0; i < dwCount; i++) {
            dwTotalSize += (DWORD)strlen(pEntries[i].lpszObjectPath) + 1 + (MD5_HASH_SIZE * 2) + 2;
        }

        LPSTR pszData = HeapAlloc(ghHeap, 0, dwTotalSize);
        if (!pszData) {
            RegCloseKey(hKey);
            return FALSE;
        }

        LPSTR pszCurrent = pszData;
        CHAR szHash[MD5_HASH_SIZE * 2 + 1];
        for (DWORD i = 0; i < dwCount; i++) {
            HashToHexString(pEntries[i].Hash, szHash);
            SIZE_T lineLen = strlen(pEntries[i].lpszObjectPath) + 1 + (MD5_HASH_SIZE * 2) + 2;
            StringCchPrintfA(pszCurrent, lineLen, "%s %s\r\n", pEntries[i].lpszObjectPath, szHash);
            pszCurrent += strlen(pszCurrent);
        }

        LSTATUS status = RegSetValueEx(hKey, valueName, 0, REG_BINARY, (BYTE*)pszData, (DWORD)(pszCurrent - pszData));
        HeapFree(ghHeap, 0, pszData);
        RegCloseKey(hKey);
        return status == ERROR_SUCCESS;
    }
    else {
        HANDLE hFile = CreateFile(
            lpOutputPath, 
            GENERIC_WRITE, 
            0, 
            NULL, 
            CREATE_ALWAYS, 
            FILE_ATTRIBUTE_NORMAL, 
            NULL
        );

        if (hFile == INVALID_HANDLE_VALUE) {
            return FALSE;
        }

        BOOL bSuccess = TRUE;
        CHAR szHash[MD5_HASH_SIZE * 2 + 1];
        for (DWORD i = 0; i < dwCount && bSuccess; i++) {
            HashToHexString(pEntries[i].Hash, szHash);
            SIZE_T lineLen = strlen(pEntries[i].lpszObjectPath) + 1 + (MD5_HASH_SIZE * 2) + 2;
            LPSTR pszLine = HeapAlloc(ghHeap, 0, lineLen);
            if (!pszLine) {
                bSuccess = FALSE;
                break;
            }

            StringCchPrintfA(pszLine, lineLen, "%s %s\r\n", pEntries[i].lpszObjectPath, szHash);
            DWORD dwWritten;
            if (!WriteFile(hFile, pszLine, (DWORD)strlen(pszLine), &dwWritten, NULL)) {
                bSuccess = FALSE;
            }
            HeapFree(ghHeap, 0, pszLine);
        }
        CloseHandle(hFile);
        return bSuccess;
    }
}

_Success_(return != FALSE)
BOOL LoadIntegrityList(
    _In_ LPCWSTR lpInputPath,
    _Inout_ PINTEGRITY_ENTRY * ppEntries,
    _Inout_ LPDWORD lpdwCount
) {
    if (wcsstr(lpInputPath, L"REGISTRY:") == lpInputPath) {
        HKEY hRootKey;
        LPCWSTR subKey = wcschr(lpInputPath + 9, L'\\');
        if (!subKey) return FALSE;

        WCHAR keyPath[MAX_PATH];
        StringCchCopyW(keyPath, MAX_PATH, subKey + 1);
        LPWSTR valueName = wcsrchr(keyPath, L'\\');
        if (!valueName) return FALSE;
        *valueName = L'\0';
        valueName++;

        if (wcsstr(lpInputPath, L"HKEY_LOCAL_MACHINE") == lpInputPath + 10) {
            hRootKey = HKEY_LOCAL_MACHINE;
            subKey += wcslen(L"HKEY_LOCAL_MACHINE") + 1;
        }
        else if (wcsstr(lpInputPath, L"HKEY_CURRENT_USER") == lpInputPath + 10) {
            hRootKey = HKEY_CURRENT_USER;
            subKey += wcslen(L"HKEY_CURRENT_USER") + 1;
        }
        else if (wcsstr(lpInputPath, L"HKEY_CURRENT_CONFIG") == lpInputPath + 10) {
            hRootKey = HKEY_CURRENT_CONFIG;
            subKey += wcslen(L"HKEY_CURRENT_CONFIG") + 1;
        }
        else {
            return FALSE;
        }

        HKEY hKey;
        if (RegOpenKeyExW(hRootKey, keyPath, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
            return FALSE;
        }

        DWORD dwDataSize;
        if (RegQueryValueExW(hKey, valueName, NULL, NULL, NULL, &dwDataSize) != ERROR_SUCCESS) {
            RegCloseKey(hKey);
            return FALSE;
        }

        LPSTR pszData = HeapAlloc(ghHeap, 0, dwDataSize);
        if (!pszData) {
            RegCloseKey(hKey);
            return FALSE;
        }

        if (RegQueryValueExW(hKey, valueName, NULL, NULL, (BYTE*)pszData, &dwDataSize) != ERROR_SUCCESS) {
            HeapFree(ghHeap, 0, pszData);
            RegCloseKey(hKey);
            return FALSE;
        }

        RegCloseKey(hKey);

        LPSTR pszCurrent = pszData;
        while (pszCurrent < pszData + dwDataSize) {
            LPSTR pszPathEnd = strchr(pszCurrent, ' ');
            if (!pszPathEnd) break;

            LPSTR pszHashEnd = strstr(pszPathEnd + 1, "\r\n");
            if (!pszHashEnd) pszHashEnd = pszData + dwDataSize;

            SIZE_T pathLen = pszPathEnd - pszCurrent;
            SIZE_T hashLen = pszHashEnd - (pszPathEnd + 1);

            if (hashLen == MD5_HASH_SIZE * 2) {
                PINTEGRITY_ENTRY pNewEntries = HeapReAlloc(ghHeap, 0, *ppEntries, (*lpdwCount + 1) * sizeof(INTEGRITY_ENTRY));
                if (!pNewEntries) {
                    HeapFree(ghHeap, 0, pszData);
                    return FALSE;
                }

                *ppEntries = pNewEntries;
                PINTEGRITY_ENTRY pEntry = *ppEntries + *lpdwCount;

                pEntry->lpszObjectPath = HeapAlloc(ghHeap, 0, pathLen + 1);
                if (!pEntry->lpszObjectPath) {
                    HeapFree(ghHeap, 0, pszData);
                    return FALSE;
                }

                StringCchCopyA(pEntry->lpszObjectPath, pathLen + 1, pszCurrent);

                for (SIZE_T i = 0; i < MD5_HASH_SIZE; i++) {
                    CHAR szByte[3] = { pszPathEnd[1 + i * 2], pszPathEnd[2 + i * 2], '\0' };
                    pEntry->Hash[i] = (BYTE)strtoul(szByte, NULL, 16);
                }

                (*lpdwCount)++;
            }

            pszCurrent = pszHashEnd + 2;
        }

        HeapFree(ghHeap, 0, pszData);
        return TRUE;
    }
    else {
        HANDLE hFile = CreateFile(
            lpInputPath,
            GENERIC_READ, 
            FILE_SHARE_READ, 
            NULL, 
            OPEN_EXISTING, 
            FILE_ATTRIBUTE_NORMAL, 
            NULL
        );
        if (hFile == INVALID_HANDLE_VALUE) {
            return FALSE;
        }

        DWORD dwFileSize = GetFileSize(hFile, NULL);
        LPSTR pszData = HeapAlloc(ghHeap, 0, dwFileSize + 1);
        if (!pszData) {
            CloseHandle(hFile);
            return FALSE;
        }

        DWORD dwRead;
        if (!ReadFile(hFile, pszData, dwFileSize, &dwRead, NULL)) {
            HeapFree(ghHeap, 0, pszData);
            CloseHandle(hFile);
            return FALSE;
        }
        pszData[dwFileSize] = '\0';
        CloseHandle(hFile);

        LPSTR pszLine = pszData;
        while (pszLine && *pszLine) {
            LPSTR pszNextLine = strstr(pszLine, "\r\n");
            if (pszNextLine) {
                *pszNextLine = '\0';
                pszNextLine += 2;
            }

            LPSTR pszSpace = strrchr(pszLine, ' ');
            if (pszSpace && strlen(pszSpace + 1) == MD5_HASH_SIZE * 2) {
                *pszSpace = '\0';

                PINTEGRITY_ENTRY pNewEntries = HeapReAlloc(ghHeap, 0, *ppEntries, (*lpdwCount + 1) * sizeof(INTEGRITY_ENTRY));
                if (!pNewEntries) {
                    HeapFree(ghHeap, 0, pszData);
                    return FALSE;
                }

                *ppEntries = pNewEntries;
                PINTEGRITY_ENTRY pEntry = *ppEntries + *lpdwCount;

                pEntry->lpszObjectPath = HeapAlloc(ghHeap, 0, strlen(pszLine) + 1);
                if (!pEntry->lpszObjectPath) {
                    HeapFree(ghHeap, 0, pszData);
                    return FALSE;
                }

                StringCchCopyA(pEntry->lpszObjectPath, strlen(pszLine) + 1, pszLine);

                for (SIZE_T i = 0; i < MD5_HASH_SIZE; i++) {
                    CHAR szByte[3] = { pszSpace[1 + i * 2], pszSpace[2 + i * 2], '\0' };
                    pEntry->Hash[i] = (BYTE)strtoul(szByte, NULL, 16);
                }

                (*lpdwCount)++;
            }

            pszLine = pszNextLine;
        }

        HeapFree(ghHeap, 0, pszData);
        return TRUE;
    }
}

_Success_(return != FALSE)
BOOL CheckIntegrityList(
    _In_ PINTEGRITY_ENTRY pEntries,
    _In_ DWORD dwCount,
    _In_ LPCWSTR lpSource
) {
    BOOL bIntegrityValid = TRUE;
    WCHAR szMessage[1024];

    for (DWORD i = 0; i < dwCount; i++) {
        INTEGRITY_ENTRY currentEntry;
        currentEntry.lpszObjectPath = pEntries[i].lpszObjectPath;

        BOOL bHashValid = FALSE;

        if (strstr(pEntries[i].lpszObjectPath, "REGISTRY:") == pEntries[i].lpszObjectPath) {
            HKEY hRootKey;
            LPCSTR subKey = strchr(pEntries[i].lpszObjectPath + 9, '\\');
            if (!subKey) {
                continue;
            }
            subKey++;

            LPCSTR valueName = strrchr(subKey, '\\');
            if (!valueName) {
                continue;
            }

            WCHAR wSubKey[MAX_PATH];
            WCHAR wValueName[MAX_PATH];

            MultiByteToWideChar(CP_UTF8, 0, subKey, (int)(valueName - subKey), wSubKey, MAX_PATH);
            MultiByteToWideChar(CP_UTF8, 0, valueName + 1, -1, wValueName, MAX_PATH);

            if (strstr(pEntries[i].lpszObjectPath, "HKEY_LOCAL_MACHINE") == pEntries[i].lpszObjectPath + 10) {
                hRootKey = HKEY_LOCAL_MACHINE;
                subKey += strlen("HKEY_LOCAL_MACHINE") + 1;
            }
            else if (strstr(pEntries[i].lpszObjectPath, "HKEY_CURRENT_USER") == pEntries[i].lpszObjectPath + 10) {
                hRootKey = HKEY_CURRENT_USER;
                subKey += strlen("HKEY_CURRENT_USER") + 1;
            }
            else if (strstr(pEntries[i].lpszObjectPath, "HKEY_CURRENT_CONFIG") == pEntries[i].lpszObjectPath + 10) {
                hRootKey = HKEY_CURRENT_CONFIG;
                subKey += strlen("HKEY_CURRENT_CONFIG") + 1;
            }
            else {
                return FALSE;
            }

            HKEY hKey;
            if (RegOpenKeyExW(hRootKey, wSubKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
                bHashValid = CalculateRegistryValueHash(hKey, wValueName, &currentEntry);
                RegCloseKey(hKey);
            }
        }
        else {
            WCHAR wFilePath[MAX_PATH];
            MultiByteToWideChar(CP_UTF8, 0, pEntries[i].lpszObjectPath, -1, wFilePath, MAX_PATH);
            bHashValid = CalculateFileHash(wFilePath, &currentEntry);
        }

        if (!bHashValid || memcmp(currentEntry.Hash, pEntries[i].Hash, MD5_HASH_SIZE) != 0) {
            bIntegrityValid = FALSE;
            WCHAR wObjectPath[MAX_PATH];
            MultiByteToWideChar(CP_UTF8, 0, pEntries[i].lpszObjectPath, -1, wObjectPath, MAX_PATH);
            StringCchPrintf(szMessage, 1024, L"Integrity violation detected for: %s", wObjectPath);
            ReportEventToLog(EVENTLOG_ERROR_TYPE, 1002, szMessage, lpSource);
        }
    }

    if (bIntegrityValid) {
        ReportEventToLog(EVENTLOG_INFORMATION_TYPE, 1000, L"Integrity check passed successfully", lpSource);
    }

    return bIntegrityValid;
}

VOID ReportEventToLog(
    _In_ WORD wType, 
    _In_ DWORD dwEventID, 
    _In_ LPCWSTR lpMessage, 
    _In_ LPCWSTR lpEventSource
) {
    HANDLE hEventLog = RegisterEventSourceW(NULL, lpEventSource);
    if (hEventLog) {
        LPCWSTR lpStrings[1] = { lpMessage };
        ReportEventW(hEventLog, wType, 0, dwEventID, NULL, 1, 0, lpStrings, NULL);
        DeregisterEventSource(hEventLog);
    }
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

_Success_(return != FALSE)
BOOL IsValidObjectPath(
    _In_ LPCWSTR lpPath
) {
    if (wcsstr(lpPath, L"REGISTRY:") == lpPath) {
        return wcsstr(lpPath, L"REGISTRY:\\HKEY_") == lpPath;
    }
    else {
        return (lpPath[0] >= L'A' && lpPath[0] <= L'Z' && lpPath[1] == L':');
    }
}
