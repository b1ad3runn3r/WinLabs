#include <windows.h>
#include <wchar.h>
#include <stdio.h>
#include <fcntl.h>
#include <io.h>
#include "MappingOperations.h"

HANDLE ghHeap;

void PrintHelp() {
	wprintf(L"Usage:\n");
	wprintf(L"\tsortletters <file>\n");
	wprintf(L"\tcountletters <file>\n");
	wprintf(L"\tremovea <file>\n");
	wprintf(L"\tsortnums <file>\n");
}

static VOID GetErrorMessage(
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

int wmain(int argc, wchar_t** argv) {
	_setmode(_fileno(stdout), _O_U16TEXT);
	ghHeap = GetProcessHeap();

	if (argc == 1) {
		while (1) {
			wprintf(L"Mapping> "); 

			WCHAR line[512];
			if (!fgetws(line, 512, stdin)) {
				break;
			}
			
			WCHAR* p = wcschr(line, L'\n'); 
			if (p) {
				*p = 0;
			}
			
			BOOL bRet = FALSE;

			if (lstrcmpW(line, L"exit") == 0) {
				break;
			}

			if (lstrcmpW(line, L"help") == 0) { 
				PrintHelp(); 
				continue; 
			}

			WCHAR* lpContext = NULL;
			LPWSTR token = wcstok(line, L" ", &lpContext);
			if (!token) {
				continue;
			}


			if (lstrcmp(token, L"sortletters") == 0) { 
				LPWSTR arg = wcstok(NULL, L" ", &lpContext);
				if (arg) {
					bRet = SortLettersAlphabetically(arg);
				}
			}

			else if (lstrcmp(token, L"countletters") == 0) { 
				LPWSTR arg = wcstok(NULL, L" ", &lpContext);
				if (arg) { 
					DWORD l, u; 
					bRet = CountLowerUpper(arg, &l, &u);
					if (bRet) {
						wprintf(L"Lower: %u Upper: %u\n", l, u);
					}
				} 
			}

			else if (lstrcmp(token, L"removea") == 0) { 
				LPWSTR arg = wcstok(NULL, L" ", &lpContext);
				if (arg) {
					bRet = RemoveLetterAAppendCount(arg);
				}
			}

			else if (lstrcmp(token, L"sortnums") == 0) { 
				LPWSTR arg = wcstok(NULL, L" ", &lpContext);
				if (arg) {
					bRet = SortNumbersDescending(arg);
				}
			}

			else {
				wprintf(L"Unknown\n");
			}

			if (bRet == FALSE) {
				GetErrorMessage();
			}
		}
		return 0;
	}
	if (argc >= 2) {
		BOOL bRet = FALSE;
		if (lstrcmp(argv[1], L"help") == 0) { 
			PrintHelp(); 
			return 0; 
		}

		if (lstrcmp(argv[1], L"sortletters") == 0 && argc >= 3) {
			SortLettersAlphabetically(argv[2]);
		}

		else if (lstrcmp(argv[1], L"countletters") == 0 && argc >= 3) { 
			DWORD l, u; 
			bRet = CountLowerUpper(argv[2], &l, &u);
			if (bRet) {
				wprintf(L"Lower: %u Upper: %u\n", l, u);
			}
		}

		else if (lstrcmp(argv[1], L"removea") == 0 && argc >= 3) {
			bRet = RemoveLetterAAppendCount(argv[2]);
		}

		else if (lstrcmp(argv[1], L"sortnums") == 0 && argc >= 3) {
			bRet = SortNumbersDescending(argv[2]);
		}

		else {
			PrintHelp();
		}

		if (bRet == FALSE) {
			GetErrorMessage();
		}
	}
	return 0;
}