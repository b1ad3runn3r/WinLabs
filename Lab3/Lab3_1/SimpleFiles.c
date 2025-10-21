#include <windows.h>
#include <wchar.h>
#include <stdio.h>
#include <fcntl.h>
#include <io.h>
#include "FileOperations.h"

HANDLE ghHeap;

void PrintHelp(
	VOID
) {
	wprintf(L"Usage:\n");
	wprintf(L"\tcreate <file> <content>\n");
	wprintf(L"\tread <file>\n");
	wprintf(L"\tdelete <file>\n");
	wprintf(L"\trename <old> <new>\n");
	wprintf(L"\tcopy <src> <dst>\n");
	wprintf(L"\tsize <file>\n");
	wprintf(L"\tattrs <file>\n");
	wprintf(L"\treadonly <file>\n");
	wprintf(L"\thidden <file>\n");
	wprintf(L"\tlist <dir>\n");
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

int wmain(int argc, wchar_t** argv)
{
	_setmode(_fileno(stdout), _O_U16TEXT);
	ghHeap = GetProcessHeap();
	if (argc == 1) {
		while (1) {
			wprintf(L"File> "); 
			WCHAR line[512]; 
			if (!fgetws(line, 512, stdin)) {
				break;
			}
			WCHAR* p = wcschr(line, L'\n'); 
			if (p) {
				*p = 0;
			}
			if (lstrcmp(line, L"exit") == 0) {
				break;
			}
			if (lstrcmp(line, L"help") == 0) { 
				PrintHelp(); 
				continue; 
			}

			BOOL bRet = FALSE;

			LPWSTR context = NULL; 
			LPWSTR token = wcstok(line, L" ", &context); 
			if (!token) {
				continue;
			}

			if (lstrcmp(token, L"create") == 0) {
				LPWSTR f = wcstok(NULL, L" ", &context);
				LPWSTR c = wcstok(NULL, L"", &context);
				if (f && c) {
					bRet = CreateAndWriteFile(f, c);
				}
			}

			else if (lstrcmp(token, L"read") == 0) {
				LPWSTR f = wcstok(NULL, L" ", &context);
				if (f) {
					bRet = ReadFileAndPrint(f);
				}
			}

			else if (lstrcmp(token, L"delete") == 0) {
				LPWSTR f = wcstok(NULL, L" ", &context);
				if (f) {
					bRet = MyDeleteFile2(f);
				}
			}

			else if (lstrcmp(token, L"rename") == 0) {
				LPWSTR o = wcstok(NULL, L" ", &context);
				LPWSTR n = wcstok(NULL, L" ", &context);
				if (o && n) {
					bRet = RenameFile(o, n);
				}
			}

			else if (lstrcmp(token, L"copy") == 0) {
				LPWSTR s = wcstok(NULL, L" ", &context);
				LPWSTR d = wcstok(NULL, L" ", &context);
				if (s && d) {
					bRet = MyCopyFile2(s, d);
				}
			}
			else if (lstrcmp(token, L"size") == 0) {
				LPWSTR f = wcstok(NULL, L" ", &context);
				if (f) {
					PrintFileSize(f);
				}
			}

			else if (lstrcmp(token, L"attrs") == 0) {
				LPWSTR f = wcstok(NULL, L" ", &context);
				if (f) {
					bRet = PrintFileAttributes(f);
				}
			}

			else if (lstrcmp(token, L"readonly") == 0) {
				LPWSTR f = wcstok(NULL, L" ", &context);
				if (f) {
					bRet = SetFileReadOnly(f);
				}
			}

			else if (lstrcmp(token, L"hidden") == 0) {
				LPWSTR f = wcstok(NULL, L" ", &context);
				if (f) {
					bRet = SetFileHidden(f);
				}
			}

			else if (lstrcmp(token, L"list") == 0) {
				LPWSTR d = wcstok(NULL, L" ", &context);
				if (d) {
					bRet = ListDirectoryContents(d);
				}
			}

			else {
				wprintf(L"Unknown\n");
				bRet = TRUE;
			}

			if (bRet == FALSE) {
				GetErrorMessage();
			}
		}
		return 0;
	}
	if (argc >= 2) {
		if (lstrcmp(argv[1], L"help") == 0) { 
			PrintHelp(); 
			return 0; 
		}

		BOOL bRet = FALSE;

		if (lstrcmp(argv[1], L"create") == 0 && argc >= 4) {
			bRet = CreateAndWriteFile(argv[2], argv[3]);
		}

		else if (lstrcmp(argv[1], L"read") == 0 && argc >= 3) {
			bRet = ReadFileAndPrint(argv[2]);
		}

		else if (lstrcmp(argv[1], L"delete") == 0 && argc >= 3) {
			bRet = MyDeleteFile2(argv[2]);
		}

		else if (lstrcmp(argv[1], L"rename") == 0 && argc >= 4) {
			bRet = RenameFile(argv[2], argv[3]);
		}

		else if (lstrcmp(argv[1], L"copy") == 0 && argc >= 4) {
			bRet = MyCopyFile2(argv[2], argv[3]);
		}

		else if (lstrcmp(argv[1], L"size") == 0 && argc >= 3) {
			bRet = PrintFileSize(argv[2]);
		}

		else if (lstrcmp(argv[1], L"attrs") == 0 && argc >= 3) {
			bRet = PrintFileAttributes(argv[2]);
		}

		else if (lstrcmp(argv[1], L"readonly") == 0 && argc >= 3) {
			bRet = SetFileReadOnly(argv[2]);
		}

		else if (lstrcmp(argv[1], L"hidden") == 0 && argc >= 3) {
			bRet = SetFileHidden(argv[2]);
		}

		else if (lstrcmp(argv[1], L"list") == 0 && argc >= 3) {
			bRet = ListDirectoryContents(argv[2]);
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