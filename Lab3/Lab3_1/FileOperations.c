#include "FileOperations.h"
#include <stdio.h>

extern HANDLE ghHeap;

_Success_(return != FALSE)
BOOL CreateAndWriteFile(
	_In_ LPCWSTR lpwFilePath, 
	_In_ LPCWSTR lpwContent
) {
	HANDLE hFile = CreateFile(
		lpwFilePath, 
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

	DWORD dwWritten; 
	BOOL b = WriteFile(hFile, lpwContent, lstrlenW(lpwContent) * sizeof(WCHAR), &dwWritten, NULL);
	CloseHandle(hFile); 
	return b;
}

_Success_(return != FALSE)
BOOL ReadFileAndPrint(
	_In_ LPCWSTR lpwFilePath
) {
	HANDLE hFile = CreateFile(
		lpwFilePath, 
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
		
	LARGE_INTEGER li; 
	if (!GetFileSizeEx(hFile, &li)) { 
		CloseHandle(hFile); 
		return FALSE; 
	}

	DWORD dwSize = (DWORD)li.QuadPart;
	LPWSTR lpBuf = HeapAlloc(ghHeap, 0, dwSize + sizeof(WCHAR));
	if (!lpBuf) { 
		CloseHandle(hFile); 
		return FALSE; 
	}

	DWORD dwRead; 
	BOOL b = ReadFile(hFile, lpBuf, dwSize, &dwRead, NULL);
	lpBuf[dwRead / sizeof(WCHAR)] = 0;
	if (b) {
		wprintf(L"%s\n", lpBuf);
	}

	HeapFree(ghHeap, 0, lpBuf);
	CloseHandle(hFile);
	return b;
}

_Success_(return != FALSE)
BOOL MyDeleteFile2(
	_In_ LPCWSTR lpwFilePath
) {
	return DeleteFile(lpwFilePath); 
}

_Success_(return != FALSE)
BOOL RenameFile(
	_In_ LPCWSTR lpwOldPath,
	_In_ LPCWSTR lpwNewPath
) {
	return MoveFile(lpwOldPath, lpwNewPath); 
}

_Success_(return != FALSE)
BOOL MyCopyFile2(
	_In_ LPCWSTR lpwExisting, 
	_In_ LPCWSTR lpwNew
) {
	return CopyFile(lpwExisting, lpwNew, FALSE); 
}

_Success_(return != FALSE)
BOOL PrintFileSize(
	_In_ LPCWSTR lpwFilePath
) {
	HANDLE hFile = CreateFile(
		lpwFilePath, 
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

	LARGE_INTEGER li; 
	BOOL b = GetFileSizeEx(hFile, &li);
	if (b) {
		wprintf(L"Size: %lld bytes\n", li.QuadPart);
	}

	CloseHandle(hFile); 
	return b;
}

_Success_(return != FALSE)
BOOL PrintFileAttributes(
	_In_ LPCWSTR lpwFilePath
) {
	DWORD dwAttr = GetFileAttributes(lpwFilePath);
	if (dwAttr == INVALID_FILE_ATTRIBUTES) {
		return FALSE;
	}

	wprintf(L"Attributes: ");
	if (dwAttr & FILE_ATTRIBUTE_READONLY) {
		wprintf(L"READONLY ");
	}
	if (dwAttr & FILE_ATTRIBUTE_HIDDEN) {
		wprintf(L"HIDDEN ");
	}
	if (dwAttr & FILE_ATTRIBUTE_SYSTEM) {
		wprintf(L"SYSTEM ");
	}
	if (dwAttr & FILE_ATTRIBUTE_DIRECTORY) {
		wprintf(L"DIRECTORY ");
	}
	if (dwAttr & FILE_ATTRIBUTE_ARCHIVE) {
		wprintf(L"ARCHIVE ");
	}

	wprintf(L"\n");
	return TRUE;
}

_Success_(return != FALSE)
BOOL SetFileReadOnly(
	_In_ LPCWSTR lpwFilePath
) {
	DWORD dwAttr = GetFileAttributes(lpwFilePath);
	if (dwAttr == INVALID_FILE_ATTRIBUTES) return FALSE;
	return SetFileAttributesW(lpwFilePath, dwAttr | FILE_ATTRIBUTE_READONLY);
}

_Success_(return != FALSE)
BOOL SetFileHidden(
	_In_ LPCWSTR lpwFilePath
) {
	DWORD dwAttr = GetFileAttributes(lpwFilePath);
	if (dwAttr == INVALID_FILE_ATTRIBUTES) {
		return FALSE;
	}

	return SetFileAttributes(lpwFilePath, dwAttr | FILE_ATTRIBUTE_HIDDEN);
}

_Success_(return != FALSE)
BOOL ListDirectoryContents(
	_In_ LPCWSTR lpwDirPath
) {
	WIN32_FIND_DATAW ffd;
	WCHAR szPath[MAX_PATH];
	wsprintf(szPath, L"%s\\*", lpwDirPath);
	HANDLE hFind = FindFirstFile(szPath, &ffd);
	if (hFind == INVALID_HANDLE_VALUE) {
		return FALSE;
	}

	do {
		if (lstrcmp(ffd.cFileName, L".") == 0 || lstrcmp(ffd.cFileName, L"..") == 0) {
			continue;
		}

		wprintf(L"%s\n", ffd.cFileName);
		if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
			WCHAR szSub[MAX_PATH]; 
			wsprintf(szSub, L"%s\\%s", lpwDirPath, ffd.cFileName);
			ListDirectoryContents(szSub);
		}
	} while (FindNextFile(hFind, &ffd) != 0);

	FindClose(hFind);
	return TRUE;
}
