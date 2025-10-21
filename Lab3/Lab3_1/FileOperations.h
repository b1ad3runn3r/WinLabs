#pragma once
#include <windows.h>
#include <wchar.h>

_Success_(return != FALSE)
BOOL CreateAndWriteFile(
	_In_ LPCWSTR lpwFilePath, 
	_In_ LPCWSTR lpwContent
);

_Success_(return != FALSE)
BOOL ReadFileAndPrint(
	_In_ LPCWSTR lpwFilePath
);

_Success_(return != FALSE)
BOOL MyDeleteFile2(
	_In_ LPCWSTR lpwFilePath
);

_Success_(return != FALSE)
BOOL RenameFile(
	_In_ LPCWSTR lpwOldPath, 
	_In_ LPCWSTR lpwNewPath
);

_Success_(return != FALSE)
BOOL MyCopyFile2(
	_In_ LPCWSTR lpwExisting, 
	_In_ LPCWSTR lpwNew
);

_Success_(return != FALSE)
BOOL PrintFileSize(
	_In_ LPCWSTR lpwFilePath
);

_Success_(return != FALSE)
BOOL PrintFileAttributes(
	_In_ LPCWSTR lpwFilePath
);

_Success_(return != FALSE)
BOOL SetFileReadOnly(
	_In_ LPCWSTR lpwFilePath
);

_Success_(return != FALSE)
BOOL SetFileHidden(
	_In_ LPCWSTR lpwFilePath
);

_Success_(return != FALSE)
BOOL ListDirectoryContents(
	_In_ LPCWSTR lpwDirPath
);

