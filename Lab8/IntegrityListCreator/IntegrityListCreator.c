#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <IntegrityCommons.h>
#include <Windows.h>

HANDLE ghHeap = NULL;

static BOOL ParseArguments(int argc, WCHAR* argv[], LPWSTR** pppObjectPaths, LPDWORD lpdwObjectCount, LPWSTR* ppListPath) {
    if (argc < 3) {
        return FALSE;
    }

    *lpdwObjectCount = argc - 2;
    *pppObjectPaths = HeapAlloc(ghHeap, 0, (*lpdwObjectCount) * sizeof(LPWSTR));
    if (!*pppObjectPaths) {
        return FALSE;
    }

    for (DWORD i = 0; i < *lpdwObjectCount; i++) {
        (*pppObjectPaths)[i] = argv[i + 1];
    }

    *ppListPath = argv[argc - 1];
    return TRUE;
}

static VOID CleanupEntries(PINTEGRITY_ENTRY pEntries, DWORD dwCount) {
    for (DWORD i = 0; i < dwCount; i++) {
        HeapFree(ghHeap, 0, pEntries[i].lpszObjectPath);
    }
    HeapFree(ghHeap, 0, pEntries);
}

int wmain(int argc, WCHAR** argv) {
    _setmode(_fileno(stdout), _O_U16TEXT);
    ghHeap = GetProcessHeap();

    LPWSTR* ppObjectPaths = NULL;
    DWORD dwObjectCount = 0;
    LPWSTR pListPath = NULL;

    if (!ParseArguments(argc, argv, &ppObjectPaths, &dwObjectCount, &pListPath)) {
        fwprintf(stderr, L"Invalid arguments\n");
        return 1;
    }

    PINTEGRITY_ENTRY pEntries = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, sizeof(INTEGRITY_ENTRY));
    if (pEntries == NULL) {
        return 1;
    }

    DWORD dwEntryCount = 0;

    for (DWORD i = 0; i < dwObjectCount; i++) {
        if (!IsValidObjectPath(ppObjectPaths[i])) {
            fwprintf(stderr, L"Invalid object path: %s\n", ppObjectPaths[i]);
            continue;
        }

        if (wcsstr(ppObjectPaths[i], L"REGISTRY:") == ppObjectPaths[i]) {
            if (!ScanRegistryObject(ppObjectPaths[i], &pEntries, &dwEntryCount)) {
                fwprintf(stderr, L"Failed to scan registry object: %s\n", ppObjectPaths[i]);
            }
        }
        else {
            if (!ScanFileSystemObject(ppObjectPaths[i], &pEntries, &dwEntryCount)) {
                fwprintf(stderr, L"Failed to scan filesystem object: %s\n", ppObjectPaths[i]);
            }
        }
    }

    if (dwEntryCount > 0) {
        if (!SaveIntegrityList(pListPath, pEntries, dwEntryCount)) {
            fwprintf(stderr, L"Failed to save integrity list\n");
        }
        CleanupEntries(pEntries, dwEntryCount);
    }

    HeapFree(ghHeap, 0, ppObjectPaths);
    return 0;
}
