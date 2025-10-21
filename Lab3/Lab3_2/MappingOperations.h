#pragma once
#include <windows.h>
#include <wchar.h>

_Success_(return != FALSE)
BOOL SortLettersAlphabetically(
	_In_ LPCWSTR lpwFilePath
);

_Success_(return != FALSE)
BOOL CountLowerUpper(
	_In_ LPCWSTR lpwFilePath, 
	_Out_ LPDWORD lpdwLower, 
	_Out_ LPDWORD lpdwUpper
);

_Success_(return != FALSE)
BOOL RemoveLetterAAppendCount(
	_In_ LPCWSTR lpwFilePath
);

_Success_(return != FALSE)
BOOL SortNumbersDescending(
	_In_ LPCWSTR lpwFilePath
);
