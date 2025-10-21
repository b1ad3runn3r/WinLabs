#define _CRT_SECURE_NO_WARNINGS
#include <Windows.h>
#include <winternl.h>
#include <stdio.h>
#include <fcntl.h>
#include <psapi.h>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ntdll.lib")

#define MAX_THREADS 4

typedef NTSTATUS(NTAPI* PNtQueryInformationProcess)(
	IN HANDLE           ProcessHandle,
	IN PROCESSINFOCLASS ProcessInformationClass,
	OUT PVOID           ProcessInformation,
	IN ULONG            ProcessInformationLength,
	OUT PULONG          ReturnLength
);

typedef struct PEB_LDR_DATA_INTERNAL {
	ULONG Length;
	BOOLEAN Initialized;
	BYTE Reserved[3];
	ULONG_PTR SsHandle;
	LIST_ENTRY InLoadOrderModuleList;
	LIST_ENTRY InMemoryOrderModuleList;
	LIST_ENTRY InInitializationOrderModuleList;
} PEB_LDR_DATA_INTERNAL, *PPEB_LDR_DATA_INTERNAL;

typedef struct LDR_DATA_TABLE_ENTRY_INTERNAL {
	LIST_ENTRY InLoadOrderLinks;
	LIST_ENTRY InMemoryOrderLinks;
	LIST_ENTRY InInitializationOrderLinks;
	PVOID DllBase;
	PVOID EntryPoint;
	ULONG SizeOfImage;
	UNICODE_STRING FullDllName;
	UNICODE_STRING BaseDllName;
} LDR_DATA_TABLE_ENTRY_INTERNAL, *PLDR_DATA_TABLE_ENTRY_INTERNAL;

VOID GetErrorMsg(
	VOID
) {
	WCHAR szBuffer[256] = { 0 };
	DWORD dwError = GetLastError();
	if (dwError == ERROR_SUCCESS) {
		return;
	}

	FormatMessage(
		FORMAT_MESSAGE_FROM_SYSTEM,
		NULL,
		GetLastError(),
		LANG_SYSTEM_DEFAULT,
		szBuffer,
		255,
		NULL
	);

	wprintf(L"%s\n", szBuffer);
}

_Success_(return != FALSE)
BOOL CreateAndAwaitProcess(
	_In_ LPCWSTR lpApplicationName, 
	_In_ LPCWSTR lpCmdLine
) {
	STARTUPINFO si;
	ZeroMemory(&si, sizeof(si));
	si.cb = sizeof(si);
	
	PROCESS_INFORMATION pi;
	ZeroMemory(&pi, sizeof(pi));

	if (!CreateProcess(lpApplicationName, (LPWSTR)lpCmdLine, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
		return FALSE;
	}

	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD dwExitCode = -1;
	GetExitCodeProcess(pi.hProcess, &dwExitCode);
	wprintf(L"Процесс завершился с кодом %d\n", dwExitCode);

	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	return TRUE;
}

DWORD WINAPI ThreadRoutine(
	_In_opt_ LPVOID lpParam
) {
	HANDLE hStdout = GetStdHandle(STD_OUTPUT_HANDLE);
	if (hStdout == INVALID_HANDLE_VALUE) {
		return 1;
	}

	DWORD dwChars;
	WCHAR aMsg1[64] = { 0 };
	WCHAR aBuf[32] = { 0 };
	wcscat(aMsg1, L"Thread: ");
	wcscat(aMsg1, _itow(GetCurrentThreadId(), aBuf, 10));
	wcscat(aMsg1, L" meow\n");

	WCHAR aMsg2[64] = { 0 };
	wcscat(aMsg2, L"Thread: ");
	wcscat(aMsg2, _itow(GetCurrentThreadId(), aBuf, 10));
	wcscat(aMsg2, L" meow\n");

	WriteConsole(hStdout, aMsg1, (DWORD)wcslen(aMsg1), &dwChars, NULL);
	WriteConsole(hStdout, aMsg2, (DWORD)wcslen(aMsg2), &dwChars, NULL);

	return 0;
}

_Success_(return != FALSE)
BOOL GetProcessInfo(
	_In_ LPCWSTR lpProcessName
) {
	DWORD aProcesses[1024], cbNeeded, cProcesses;

	if (!EnumProcesses(aProcesses, sizeof(aProcesses), &cbNeeded)) {
		return FALSE;
	}

	// HMODULE hNTDLL = LoadLibrary(L"ntdll.dll");
	// PNtQueryInformationProcess pfnNtQueryInformationProcess = GetProcAddress(hNTDLL, "NtQueryInformationProcess");

	cProcesses = cbNeeded / sizeof(DWORD);
	for (DWORD i = 0; i < cProcesses; ++i) {
		HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, aProcesses[i]);
		if (hProcess == NULL) {
			// GetErrorMsg();
			continue;
		}

		PROCESS_BASIC_INFORMATION BasicInfo;
		
		// if (!NT_SUCCESS((*pfnNtQueryInformationProcess)(hProcess, ProcessBasicInformation, &BasicInfo, sizeof(BasicInfo), NULL))) {
		if (!NT_SUCCESS(NtQueryInformationProcess(hProcess, ProcessBasicInformation, &BasicInfo, sizeof(BasicInfo), NULL))) {
			//GetErrorMsg();
			CloseHandle(hProcess);
			continue;
		}

		PEB Peb = { 0 };
		if(!ReadProcessMemory(hProcess, BasicInfo.PebBaseAddress, &Peb, sizeof(Peb), NULL)) {
			CloseHandle(hProcess);
			continue;
		}

		PEB_LDR_DATA_INTERNAL Ldr = { 0 };
		if (!ReadProcessMemory(hProcess, Peb.Ldr, &Ldr, sizeof(Ldr), NULL)) {
			CloseHandle(hProcess);
			continue;
		}


		PLIST_ENTRY pHead = &Ldr.InLoadOrderModuleList;
		PLIST_ENTRY pCurrent = Ldr.InLoadOrderModuleList.Flink;

		LDR_DATA_TABLE_ENTRY_INTERNAL LdrEntry = { 0 };
		if (!ReadProcessMemory(hProcess, pCurrent, &LdrEntry, sizeof(LdrEntry), NULL)) {
			CloseHandle(hProcess);
			break;
		}

		WCHAR szExecutableName[MAX_PATH] = { 0 };
		if (LdrEntry.BaseDllName.Buffer != NULL) {
			ReadProcessMemory(hProcess, LdrEntry.BaseDllName.Buffer, szExecutableName, LdrEntry.BaseDllName.Length, NULL);

			if (wcslen(lpProcessName) == 0) {
				wprintf(L"%-48s\t(%u)\n", szExecutableName, aProcesses[i]);
			}
			else {
				if (!_wcsicmp(szExecutableName, lpProcessName)) {
					wprintf(L"|\t%-48s|\t%-18s\t|\n", L"Имя модуля", L"Базовый адрес");
					pHead = Ldr.InLoadOrderModuleList.Flink;
					pCurrent = pHead;

					do {
						ZeroMemory(&LdrEntry, sizeof(LdrEntry));
						if (!ReadProcessMemory(hProcess, pCurrent, &LdrEntry, sizeof(LdrEntry), NULL)) {
							break;
						}
						WCHAR szDllName[MAX_PATH] = { 0 };
						if (!ReadProcessMemory(hProcess, LdrEntry.BaseDllName.Buffer, szDllName, LdrEntry.BaseDllName.Length, NULL)) {
							break;
						}

						wprintf(L"|\t%-48s|\t0x%p\t|\n", szDllName, LdrEntry.DllBase);
						pCurrent = LdrEntry.InLoadOrderLinks.Flink;

					} while (pCurrent && pCurrent != pHead);
				}
			}
		}
		
		CloseHandle(hProcess);
	}

	// FreeLibrary(hNTDLL);
	return TRUE;
}

int wmain(int argc, WCHAR** argv) {
	_setmode(_fileno(stdout), _O_U16TEXT);

	wprintf(L"Задание 1\n");
	if (!CreateAndAwaitProcess(L"C:\\Windows\\System32\\cmd.exe", L"/c \"timeout 3 && calc\"")) {
		GetErrorMsg();
		return 1;
	}

	wprintf(L"\nЗадание 2\n");
	if (!GetProcessInfo(L"")) {
		GetErrorMsg();
		return 1;
	}

	wprintf(L"\nЗадание 3\n");
	HANDLE hThreadArray[MAX_THREADS] = { 0 };
	DWORD dwThreadIdArray[MAX_THREADS] = { 0 };

	for (int i = 0; i < MAX_THREADS; ++i) {
		hThreadArray[i] = CreateThread(NULL, 0, ThreadRoutine, NULL, 0, &dwThreadIdArray[i]);
		if (hThreadArray[i] == NULL) {
			goto cleanup;
		}
	}

	WaitForMultipleObjects(MAX_THREADS, hThreadArray, TRUE, INFINITE);

cleanup:
	for (int i = 0; i < MAX_THREADS; ++i) {
		if (hThreadArray[i] != NULL) {
			TerminateThread(hThreadArray[i], 0);
			CloseHandle(hThreadArray[i]);
		}
	}

	wprintf(L"\nЗадание 4\n");
	GetProcessInfo(L"foobar2000.exe");
	return 0;
}
