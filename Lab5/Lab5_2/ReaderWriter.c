#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <conio.h>
#include <fcntl.h>
#include <io.h>

WCHAR aFilePath[MAX_PATH] = { 0 };
#define BUFFER_SIZE 4096

volatile BOOL gIsShutdown = FALSE;
SRWLOCK gSRWLock;
HANDLE ghHeap;

static void GetErrorMessage(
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
        GetUserDefaultLangID(),
        aBuf,
        512,
        NULL
    );

    wprintf(L"%s\n", aBuf);
}

BOOL WINAPI StopHandler(
    _In_ DWORD dwCtrlType
) {
    if (dwCtrlType == CTRL_C_EVENT) {
        wprintf(L"\nПолучен Ctrl+C, завершение программы...\n");
        gIsShutdown = TRUE;
        return TRUE;
    }
    return FALSE;
}

DWORD WINAPI WriterRoutine(
    _In_opt_ LPVOID lpParam
) {
    DWORD dwCurrentTID = GetCurrentThreadId();
    srand(dwCurrentTID);

    while (!gIsShutdown) {
        AcquireSRWLockExclusive(&gSRWLock);
        if (gIsShutdown) {
            ReleaseSRWLockExclusive(&gSRWLock);
            break;
        }

        HANDLE hFile = CreateFile(
            aFilePath,
            FILE_APPEND_DATA,
            FILE_SHARE_READ,
            NULL,
            OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            NULL
        );

        if (hFile == INVALID_HANDLE_VALUE) {
            wprintf(L"Писатель %d: Не удаётся открыть указанный файл\n", dwCurrentTID);
            ReleaseSRWLockExclusive(&gSRWLock);
            continue;
        }

        WCHAR write_buffer[BUFFER_SIZE];
        DWORD bytesWritten;
        ULONGLONG timestamp = GetTickCount64();

        int length = swprintf_s(write_buffer, _countof(write_buffer),
            L"Начало записи писателем %d, таймстамп: %llu\n",
            dwCurrentTID, timestamp);

        if (length < 0) {
            wprintf(L"Писатель %d: Ошибка форматирования строки\n", dwCurrentTID);
            CloseHandle(hFile);
            ReleaseSRWLockExclusive(&gSRWLock);
            continue;
        }

        BOOL writeResult = WriteFile(
            hFile,
            write_buffer,
            length * sizeof(WCHAR),
            &bytesWritten,
            NULL
        );

        if (!writeResult) {
            wprintf(L"Писатель %d: Ошибка записи (Ошибка: %lu)\n",
                dwCurrentTID, GetLastError());
        }
        else {
            wprintf(L"Писатель %d: %lu байт записаны в файл\n",
                dwCurrentTID, bytesWritten);
        }

        CloseHandle(hFile);
        ReleaseSRWLockExclusive(&gSRWLock);
        Sleep(1000 + (rand() % 2000));
    }

    return 0;
}

DWORD WINAPI ReaderRoutine(
    _In_opt_ LPVOID lpParam
) {
    DWORD dwCurrentTID = GetCurrentThreadId();
    srand(dwCurrentTID);

    while (!gIsShutdown) {
        AcquireSRWLockShared(&gSRWLock);

        if (gIsShutdown) {
            ReleaseSRWLockShared(&gSRWLock);
            break;
        }

        wprintf(L"Читатель %d: Начало чтения из файла\n", dwCurrentTID);

        HANDLE hFile = CreateFile(
            aFilePath,
            GENERIC_READ,
            FILE_SHARE_READ,
            NULL,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            NULL
        );

        if (hFile == INVALID_HANDLE_VALUE) {
            DWORD error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND) {
                wprintf(L"Читатель %d: Файл не существует (по крайней мере - ещё)\n", dwCurrentTID);
            }
            else {
                wprintf(L"Читатель %d: Не удается открыть файл на чтение (Ошибка: %lu)\n",
                    dwCurrentTID, error);
            }
            ReleaseSRWLockShared(&gSRWLock);

            Sleep(500);
            continue;
        }

        LARGE_INTEGER fileSize;
        if (!GetFileSizeEx(hFile, &fileSize)) {
            wprintf(L"Читатель %d: Не удаётся получить размер файла (Ошибка: %lu)\n",
                dwCurrentTID, GetLastError());
            CloseHandle(hFile);
            ReleaseSRWLockShared(&gSRWLock);
            continue;
        }

        WCHAR read_buffer[BUFFER_SIZE];
        DWORD bytesRead;
        DWORD totalBytesRead = 0;
        int line_count = 0;

        if (fileSize.QuadPart > 0) {
            SetFilePointer(hFile, 0, NULL, FILE_BEGIN);

            while (TRUE) {
                BOOL readResult = ReadFile(
                    hFile,
                    read_buffer,
                    sizeof(read_buffer) - sizeof(WCHAR),
                    &bytesRead,
                    NULL
                );

                if (!readResult || bytesRead == 0) {
                    break;
                }

                totalBytesRead += bytesRead;

                DWORD charsRead = bytesRead / sizeof(WCHAR);
                read_buffer[charsRead] = L'\0';

                WCHAR* ptr = read_buffer;
                while (*ptr) {
                    if (*ptr == L'\n') line_count++;
                    ptr++;
                }
            }
        }

        if (totalBytesRead == 0) {
            wprintf(L"Читатель %d: Файл пуст\n", dwCurrentTID);
        }
        else {
            wprintf(L"Читатель %d: Прочитано %lu байт (%d строк)\n",
                dwCurrentTID, totalBytesRead, line_count);
        }

        CloseHandle(hFile);

        ReleaseSRWLockShared(&gSRWLock);
        Sleep(500 + (rand() % 1500));
    }

    return 0;
}

int wmain(int argc, WCHAR **argv) {
    _setmode(_fileno(stdout), _O_U16TEXT);
    DWORD cReaders = 2;
    DWORD cWriters = 4;
    LPHANDLE lphReaders = NULL;
    LPHANDLE lphWriters = NULL;
    wcscpy(aFilePath, L"C:\\Users\\bladerunner\\Desktop\\Lab5Test.txt");

    if (!SetConsoleCtrlHandler(StopHandler, TRUE)) {
        return 1;
    }

    ghHeap = GetProcessHeap();
    InitializeSRWLock(&gSRWLock);
    

    lphReaders = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, sizeof(HANDLE) * cReaders);
    if (lphReaders == NULL) {
        goto cleanup;
    }

    lphWriters = HeapAlloc(ghHeap, HEAP_ZERO_MEMORY, sizeof(HANDLE) * cWriters);
    if (lphWriters == NULL) {
        goto cleanup;
    }

    for (DWORD i = 0; i < cReaders; ++i) {
        lphReaders[i] = CreateThread(NULL, 0, ReaderRoutine, NULL, 0, NULL);
        if (lphReaders[i] == NULL) {
            goto cleanup;
        }
    }

    for (DWORD i = 0; i < cWriters; ++i) {
        lphWriters[i] = CreateThread(NULL, 0, WriterRoutine, NULL, 0, NULL);
        if (lphWriters[i] == NULL) {
            goto cleanup;
        }
    }

    WaitForMultipleObjects(cReaders, lphReaders, TRUE, INFINITE);
    WaitForMultipleObjects(cWriters, lphWriters, TRUE, INFINITE);

cleanup:
    for (DWORD i = 0; i < cWriters && lphWriters != NULL; ++i) {
        if (lphWriters[i] != NULL) {
            CloseHandle(lphWriters[i]);
        }
    }

    for (DWORD i = 0; i < cReaders && lphReaders != NULL; ++i) {
        if (lphReaders[i] != NULL) {
            CloseHandle(lphReaders[i]);
        }
    }

    HeapFree(ghHeap, HEAP_ZERO_MEMORY, lphWriters);
    HeapFree(ghHeap, HEAP_ZERO_MEMORY, lphReaders);

    return 0;
}