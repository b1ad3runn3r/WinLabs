#include <winsock2.h>
#include <ws2tcpip.h>
// #include <stdint.h>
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

static SOCKET gSocketListener = INVALID_SOCKET;
static SOCKET gSocketClientA = INVALID_SOCKET;
static SOCKET gSocketClientB = INVALID_SOCKET;

DWORD WINAPI ClientRelayThread(
    _In_ LPVOID lpParam
) {
    SOCKET sFrom = (SOCKET)(SIZE_T)lpParam;
    SOCKET sTo = (sFrom == gSocketClientA) ? gSocketClientB : gSocketClientA;
    LPBYTE lpData = NULL;

    while (sFrom != INVALID_SOCKET && sTo != INVALID_SOCKET) {
        DWORD dwType = 0;
        DWORD dwLen = 0;
        if (!ReceiveFully(sFrom, (LPBYTE)&dwType, sizeof(dwType))) {
            break;
        }

        if (!ReceiveFully(sFrom, (LPBYTE)&dwLen, sizeof(dwLen))) {
            break;
        }

        if (dwLen) {
            lpData = HeapAlloc(ghHeap, 0, dwLen);
            if (!lpData) {
                break;
            }

            BOOL bOk = ReceiveFully(sFrom, lpData, dwLen);
            if (!bOk) { 
                HeapFree(ghHeap, HEAP_ZERO_MEMORY, lpData);
                lpData = NULL;
                break; 
            }

            if (sTo != INVALID_SOCKET) {
                SendFully(sTo, (LPBYTE)&dwType, sizeof(dwType));
                SendFully(sTo, (LPBYTE)&dwLen, sizeof(dwLen));
                SendFully(sTo, lpData, dwLen);
            }

            // HeapFree(ghHeap, 0, lpData);
            if (dwType == PACKET_TYPE_FILE_START) {
                SIZE_T qwFileSize = 0;
                DWORD dwFilenameChars = 0;
                DWORD dwExtraOffset = 0;
                if (dwLen >= sizeof(DWORD)) {
                    memcpy(&dwFilenameChars, lpData, sizeof(DWORD));
                    dwExtraOffset = sizeof(DWORD) + dwFilenameChars * sizeof(WCHAR);

                    if (dwLen >= dwExtraOffset + sizeof(SIZE_T)) {
                        memcpy(&qwFileSize, lpData + sizeof(DWORD) + dwFilenameChars * sizeof(WCHAR), sizeof(SIZE_T));
                        SIZE_T qwReceived = 0;

                        while (qwReceived < qwFileSize) {
                            DWORD dwChunkType = 0;
                            DWORD dwChunkLen = 0;
                            if (!ReceiveFully(sFrom, (LPBYTE)&dwChunkType, sizeof(dwChunkType))) {
                                goto endloop;
                            }

                            if (!ReceiveFully(sFrom, (LPBYTE)&dwChunkLen, sizeof(dwChunkLen))) {
                                goto endloop;
                            }

                            LPBYTE lpChunk = (LPBYTE)HeapAlloc(ghHeap, 0, dwChunkLen);
                            if (!lpChunk) {
                                goto endloop;
                            }

                            if (!ReceiveFully(sFrom, lpChunk, dwChunkLen)) { 
                                HeapFree(ghHeap, 0, lpChunk); 
                                goto endloop; 
                            }

                            if (sTo != INVALID_SOCKET) {
                                SendFully(sTo, (LPBYTE)&dwChunkType, sizeof(dwChunkType));
                                SendFully(sTo, (LPBYTE)&dwChunkLen, sizeof(dwChunkLen));
                                SendFully(sTo, lpChunk, dwChunkLen);
                            }
                            qwReceived += dwChunkLen;
                            HeapFree(ghHeap, 0, lpChunk);
                        }

                        DWORD dwEndType = PACKET_TYPE_FILE_END;
                        DWORD dwEndLen = 0;

                        if (sTo != INVALID_SOCKET) {
                            SendFully(sTo, (LPBYTE)&dwEndType, sizeof(dwEndType));
                            SendFully(sTo, (LPBYTE)&dwEndLen, sizeof(dwEndLen));
                        }
                    }
                }
            }
            HeapFree(ghHeap, HEAP_ZERO_MEMORY, lpData);
            lpData = NULL;
        }
        else {
            if (sTo != INVALID_SOCKET) {
                SendFully(sTo, (LPBYTE)&dwType, sizeof(dwType));
                SendFully(sTo, (LPBYTE)&dwLen, sizeof(dwLen));
            }
        }
    }
endloop:
    if (lpData) {
        HeapFree(ghHeap, HEAP_ZERO_MEMORY, lpData);
    }
    return 0;
}

int wmain(int argc, WCHAR** argv) {
    _setmode(_fileno(stdout), _O_U16TEXT);
    _setmode(_fileno(stdin), _O_U16TEXT);
    ghHeap = GetProcessHeap();
    if (argc < 2) {
        return 1;
    }

    WORD wVersionRequested = MAKEWORD(2, 2);
    WSADATA wsaData;
    if (WSAStartup(wVersionRequested, &wsaData) != 0) {
        return 1;
    }

    struct addrinfoW hints = { 0 };
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    WCHAR* lpPort = argv[1];
    struct addrinfoW* result = NULL;
    if (GetAddrInfoW(NULL, lpPort, &hints, &result) != 0) { 
        WSACleanup(); 
        return 1; 
    }

    gSocketListener = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (gSocketListener == INVALID_SOCKET) { 
        FreeAddrInfo(result); 
        WSACleanup(); 
        return 1; 
    }

    BOOL bReuse = TRUE;
    setsockopt(
        gSocketListener, 
        SOL_SOCKET, 
        SO_REUSEADDR, 
        (const char*)&bReuse, 
        sizeof(bReuse)
    );

    if (bind(gSocketListener, result->ai_addr, (int)result->ai_addrlen) == SOCKET_ERROR) { 
        closesocket(gSocketListener); 
        FreeAddrInfo(result); 
        WSACleanup(); 
        return 1; 
    }
    FreeAddrInfo(result);

    if (listen(gSocketListener, SOMAXCONN) == SOCKET_ERROR) { 
        closesocket(gSocketListener); 
        WSACleanup(); 
        return 1; 
    }

    gSocketClientA = accept(gSocketListener, NULL, NULL);
    gSocketClientB = accept(gSocketListener, NULL, NULL);

    if (gSocketClientA == INVALID_SOCKET || gSocketClientB == INVALID_SOCKET) { 
        if (gSocketClientA != INVALID_SOCKET) {
            closesocket(gSocketClientA);
        }
             
        if (gSocketClientB != INVALID_SOCKET) {
            closesocket(gSocketClientB);
        }
            
        closesocket(gSocketListener); 
        WSACleanup(); 
        return 1; 
    }

    HANDLE hThreadA = CreateThread(NULL, 0, ClientRelayThread, (LPVOID)(SIZE_T)gSocketClientA, 0, NULL);
    HANDLE hThreadB = CreateThread(NULL, 0, ClientRelayThread, (LPVOID)(SIZE_T)gSocketClientB, 0, NULL);

    if (hThreadA != NULL && hThreadB != NULL) {
        WaitForSingleObject(hThreadA, INFINITE);
        WaitForSingleObject(hThreadB, INFINITE);
    }

    closesocket(gSocketClientA);
    closesocket(gSocketClientB);
    closesocket(gSocketListener);

    WSACleanup();
    return 0;
}
