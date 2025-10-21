#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <stdio.h>

HANDLE ghHeap;

DWORD WINAPI ClientHandler(LPVOID lpParam)
{
    HANDLE hPipe = (HANDLE)lpParam;
    BOOL bSuccess = FALSE;
    DWORD dwBytesRead = 0;
    DWORD dwBytesWritten = 0;
    WCHAR lpwszBuffer[4096] = { 0 };
    // LPWSTR lpwszBuffer = NULL;
    // DWORD dwBufferSize = 4096;

    // lpwszBuffer = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, dwBufferSize * sizeof(WCHAR));
    /*if (lpwszBuffer == NULL) {
        CloseHandle(hPipe);
        return 1;
    }*/

    while (1)
    {
        // bSuccess = ReadFile(hPipe, lpwszBuffer, dwBufferSize * sizeof(WCHAR), &dwBytesRead, NULL);
        bSuccess = ReadFile(hPipe, lpwszBuffer, sizeof(lpwszBuffer), &dwBytesRead, NULL);
        if (!bSuccess || dwBytesRead == 0) {
            break;
        }

        WriteFile(hPipe, lpwszBuffer, dwBytesRead, &dwBytesWritten, NULL);
    }

    // HeapFree(ghHeap, 0, lpwszBuffer);
    FlushFileBuffers(hPipe);
    DisconnectNamedPipe(hPipe);
    CloseHandle(hPipe);
    return 0;
}

int wmain(int argc, wchar_t* argv[]) {
    _setmode(_fileno(stdout), _O_U16TEXT);

    if (argc != 2) {
        return 1;
    }

    ghHeap = GetProcessHeap();

    LPCWSTR lpcwszPipeName = argv[1];
    HANDLE hPipe = INVALID_HANDLE_VALUE;

    while (1) {
        hPipe = CreateNamedPipe(lpcwszPipeName,
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            4096,
            4096,
            0,
            NULL);

        if (hPipe == INVALID_HANDLE_VALUE) {
            break;
        }

        if (ConnectNamedPipe(hPipe, NULL)) {
            HANDLE hThread = CreateThread(NULL, 0, ClientHandler, (LPVOID)hPipe, 0, NULL);
            if (hThread == NULL) {
                CloseHandle(hPipe);
            }
            else {
                CloseHandle(hThread);
            }
        }
        else {
            CloseHandle(hPipe);
        }
    }

    return 0;
}