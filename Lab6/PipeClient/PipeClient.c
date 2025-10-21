#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <stdio.h>

HANDLE ghHeap;

int wmain(int argc, wchar_t* argv[]) {
    _setmode(_fileno(stdout), _O_U16TEXT);
    _setmode(_fileno(stdin), _O_U16TEXT);

    if (argc != 2) {
        wprintf(L"Usage: client <pipe_name>\n");
        return 1;
    }

    ghHeap = GetProcessHeap();

    LPCWSTR lpcwszPipeName = argv[1];
    HANDLE hPipe = CreateFileW(lpcwszPipeName,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL);

    if (hPipe == INVALID_HANDLE_VALUE) {
        wprintf(L"Failed to connect to pipe\n");
        return 1;
    }

    DWORD dwMode = PIPE_READMODE_MESSAGE;
    BOOL bSuccess = SetNamedPipeHandleState(hPipe, &dwMode, NULL, NULL);
    if (!bSuccess) {
        wprintf(L"Failed to set pipe mode\n");
        CloseHandle(hPipe);
        return 1;
    }

    wprintf(L"Connected to server. Type messages (empty line to exit):\n");

    DWORD dwBytesWritten = 0;
    DWORD dwBytesRead = 0;
    LPWSTR lpwszInputBuffer = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, 4096 * sizeof(WCHAR));
    LPWSTR lpwszResponse = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, 4096 * sizeof(WCHAR));

    if (lpwszInputBuffer == NULL || lpwszResponse == NULL) {
        wprintf(L"Memory allocation failed\n");
        CloseHandle(hPipe);
        if (lpwszInputBuffer) HeapFree(ghHeap, 0, lpwszInputBuffer);
        if (lpwszResponse) HeapFree(ghHeap, 0, lpwszResponse);
        return 1;
    }

    while (1) {
        wprintf(L"> ");
        fflush(stdout);

        if (fgetws(lpwszInputBuffer, 4096, stdin) == NULL) {
            break;
        }

        SIZE_T nInputLength = wcslen(lpwszInputBuffer);
        if (nInputLength <= 1) {
            break;
        }

        DWORD dwBufferSize = (DWORD)(nInputLength * sizeof(WCHAR));
        bSuccess = WriteFile(hPipe, lpwszInputBuffer, dwBufferSize, &dwBytesWritten, NULL);
        if (!bSuccess) {
            wprintf(L"Failed to send message\n");
            break;
        }

        bSuccess = ReadFile(hPipe, lpwszResponse, 4096 * sizeof(WCHAR), &dwBytesRead, NULL);
        if (bSuccess && dwBytesRead > 0) {
            lpwszResponse[dwBytesRead / sizeof(WCHAR)] = L'\0';
            wprintf(L"Echo: %s", lpwszResponse);
        }
        else {
            wprintf(L"Failed to receive response\n");
            break;
        }
    }

    HeapFree(ghHeap, 0, lpwszInputBuffer);
    HeapFree(ghHeap, 0, lpwszResponse);
    CloseHandle(hPipe);
    wprintf(L"Disconnected\n");
    return 0;
}