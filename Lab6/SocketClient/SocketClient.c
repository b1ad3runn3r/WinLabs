#define _CRT_SECURE_NO_WARNINGS

#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <SocketCommons.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <windows.h>

HANDLE ghHeap;

#define PACKET_TYPE_TEXT 1
#define PACKET_TYPE_FILE_START 2
#define PACKET_TYPE_FILE_CHUNK 3
#define PACKET_TYPE_FILE_END 4

DWORD WINAPI ReceiverThread(
    _In_ LPVOID lpParam
) {
    SOCKET s = (SOCKET)(SIZE_T)lpParam;
    while (TRUE) {
        DWORD dwType = 0;
        DWORD dwLen = 0;

        if (!ReceiveFully(s, (LPBYTE)&dwType, sizeof(dwType))) {
            break;
        }

        if (!ReceiveFully(s, (LPBYTE)&dwLen, sizeof(dwLen))) {
            break;
        }

        if (dwLen)
        {
            LPBYTE lpData = HeapAlloc(ghHeap, 0, dwLen);
            if (!lpData) {
                break;
            }

            if (!ReceiveFully(s, lpData, dwLen)) {
                HeapFree(ghHeap, 0, lpData); 
                break; 
            }

            if (dwType == PACKET_TYPE_TEXT) {
                wprintf(L"> %s\n", (WCHAR*)lpData);
            }
            else if (dwType == PACKET_TYPE_FILE_START && dwLen > 4) {
                DWORD dwFilenameChars = 0;
                memcpy(&dwFilenameChars, lpData, sizeof(DWORD));

                WCHAR lpFilename[MAX_PATH] = { 0 };
                wcscpy(lpFilename, (WCHAR*)(lpData + sizeof(DWORD)));
                //wcscat(lpFilename, L".sent");

                SIZE_T qwFileSize = 0;
                memcpy(&qwFileSize, lpData + sizeof(DWORD) + dwFilenameChars * sizeof(WCHAR), sizeof(SIZE_T));

                HANDLE hFile = CreateFile(
                    lpFilename, 
                    GENERIC_WRITE, 
                    0, 
                    NULL, 
                    CREATE_ALWAYS, 
                    FILE_ATTRIBUTE_NORMAL, 
                    NULL
                );

                if (hFile == INVALID_HANDLE_VALUE) { 
                    HeapFree(ghHeap, 0, lpData); 
                    GetErrorMessage();
                    break; 
                }

                SIZE_T qwReceived = 0;
                while (qwReceived < qwFileSize)
                {
                    DWORD dwChunkType = 0;
                    DWORD dwChunkLen = 0;
                    if (!ReceiveFully(s, (LPBYTE)&dwChunkType, sizeof(dwChunkType))) { 
                        CloseHandle(hFile); 
                        goto recv_end;
                    }

                    if (!ReceiveFully(s, (LPBYTE)&dwChunkLen, sizeof(dwChunkLen))) { 
                        CloseHandle(hFile); 
                        goto recv_end; 
                    }

                    LPBYTE lpChunk = HeapAlloc(ghHeap, 0, dwChunkLen);
                    if (!lpChunk) { 
                        CloseHandle(hFile); 
                        goto recv_end; 
                    }

                    if (!ReceiveFully(s, lpChunk, dwChunkLen)) { 
                        HeapFree(ghHeap, 0, lpChunk); 
                        CloseHandle(hFile); 
                        goto recv_end; 
                    }

                    DWORD dwWritten = 0;
                    WriteFile(hFile, lpChunk, dwChunkLen, &dwWritten, NULL);
                    HeapFree(ghHeap, 0, lpChunk);
                    qwReceived += dwChunkLen;
                }

                wprintf(L"%s\n", L"File fully received");
                CloseHandle(hFile);

            recv_end:;
            }
            HeapFree(ghHeap, 0, lpData);
        }
        else
        {
            if (dwType == PACKET_TYPE_FILE_END) {
            }
        }
    }
    return 0;
}

int wmain(int argc, WCHAR** argv) {
    _setmode(_fileno(stdout), _O_U16TEXT);
    _setmode(_fileno(stdin), _O_U16TEXT);

    ghHeap = GetProcessHeap();
    if (argc < 3) {
        return 1;
    }

    WORD wVersionRequested = MAKEWORD(2, 2);
    WSADATA wsaData;
    if (WSAStartup(wVersionRequested, &wsaData) != 0) {
        return 1;
    }

    SOCKET s = INVALID_SOCKET;

    struct addrinfoW hints = { 0 };
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    struct addrinfoW* result = NULL;
    if (GetAddrInfo(argv[1], argv[2], &hints, &result) != 0) { 
        WSACleanup(); 
        return 1; 
    }

    s = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (s == INVALID_SOCKET) { 
        FreeAddrInfoW(result); 
        WSACleanup(); 
        return 1; 
    }

    if (connect(s, result->ai_addr, (int)result->ai_addrlen) == SOCKET_ERROR) { 
        closesocket(s); 
        FreeAddrInfoW(result); 
        WSACleanup(); 
        return 1; 
    }

    FreeAddrInfo(result);
    HANDLE hRecv = CreateThread(NULL, 0, ReceiverThread, (LPVOID)(SIZE_T)s, 0, NULL);
    WCHAR wBuffer[1024];

    while (1)
    {
        if (!fgetws(wBuffer, 1024, stdin)) {
            break;
        }

        size_t len = wcslen(wBuffer);
        if (len > 0 && wBuffer[len - 1] == L'\n') { 
            wBuffer[len - 1] = L'\0'; 
            len--; 
        }

        if (len >= 9 && wcsncmp(wBuffer, L"/sendfile", 9) == 0) {
            WCHAR* lpPath = NULL;
            if (len > 10) {
                lpPath = &wBuffer[10];
            }

            if (lpPath == NULL) {
                wprintf(L"%s\n", L"Неправильная команда");
                continue;
            }

            HANDLE hFile = CreateFile(
                lpPath, 
                GENERIC_READ, 
                FILE_SHARE_READ, 
                NULL, 
                OPEN_EXISTING, 
                FILE_ATTRIBUTE_NORMAL, 
                NULL
            );

            if (hFile == INVALID_HANDLE_VALUE) {
                GetErrorMessage();
                continue;
            }

            LARGE_INTEGER liSize;
            GetFileSizeEx(hFile, &liSize);
            SIZE_T qwFileSize = (SIZE_T)liSize.QuadPart;

            WCHAR* lpFilename = wcsrchr(lpPath, L'\\');
            if (lpFilename) {
                lpFilename++;
            }
            else {
                lpFilename = lpPath;
            }

            DWORD dwFilenameChars = (DWORD)(wcslen(lpFilename) + 1);
            DWORD dwszMeta = sizeof(DWORD) + dwFilenameChars * sizeof(WCHAR) + sizeof(SIZE_T);
            LPBYTE lpMeta = HeapAlloc(ghHeap, 0, dwszMeta);
            if (lpMeta == NULL) {
                CloseHandle(hFile);
                goto cleanup;
            }

            memcpy(lpMeta, &dwFilenameChars, sizeof(DWORD));
            memcpy(lpMeta + sizeof(DWORD), lpFilename, dwFilenameChars * sizeof(WCHAR));
            memcpy(lpMeta + sizeof(DWORD) + dwFilenameChars * sizeof(WCHAR), &qwFileSize, sizeof(SIZE_T));

            DWORD dwType = PACKET_TYPE_FILE_START;
            DWORD dwLen = dwszMeta;

            SendFully(s, (LPBYTE)&dwType, sizeof(dwType));
            SendFully(s, (LPBYTE)&dwLen, sizeof(dwLen));
            SendFully(s, lpMeta, dwszMeta);

            HeapFree(ghHeap, 0, lpMeta);

            const DWORD dwChunkSize = 64 * 1024;
            LPBYTE lpChunk = HeapAlloc(ghHeap, 0, dwChunkSize);
            if (lpChunk == NULL) {
                CloseHandle(hFile);
                goto cleanup;
            }

            DWORD dwRead = 0;
            while (ReadFile(hFile, lpChunk, dwChunkSize, &dwRead, NULL) && dwRead > 0)
            {
                DWORD dwCType = PACKET_TYPE_FILE_CHUNK;
                DWORD dwCLen = dwRead;

                SendFully(s, (LPBYTE)&dwCType, sizeof(dwCType));
                SendFully(s, (LPBYTE)&dwCLen, sizeof(dwCLen));
                SendFully(s, lpChunk, dwCLen);
            }

            HeapFree(ghHeap, 0, lpChunk);
            CloseHandle(hFile);

            DWORD dwEndType = PACKET_TYPE_FILE_END;
            DWORD dwEndLen = 0;

            SendFully(s, (LPBYTE)&dwEndType, sizeof(dwEndType));
            SendFully(s, (LPBYTE)&dwEndLen, sizeof(dwEndLen));
        }
        else
        {
            DWORD dwType = PACKET_TYPE_TEXT;
            DWORD dwLen = (DWORD)((len + 1) * sizeof(WCHAR));
            LPBYTE lpMsg = (LPBYTE)wBuffer;

            SendFully(s, (LPBYTE)&dwType, sizeof(dwType));
            SendFully(s, (LPBYTE)&dwLen, sizeof(dwLen));
            SendFully(s, lpMsg, dwLen);
        }
    }

cleanup:
    closesocket(s);
    WaitForSingleObject(hRecv, INFINITE);
    WSACleanup();

    return 0;
}
