#include "MappingOperations.h"
#include <stdlib.h>
#include <wchar.h>
#include <ctype.h>

extern HANDLE ghHeap;

_Success_(return != FALSE)
static BOOL MapFile(
	_In_ LPCWSTR lpwFilePath, 
	_Outptr_ LPVOID* lplpBase, 
	_Out_ SIZE_T* lpSize, 
	_Out_ HANDLE* lphMap, 
	_Out_ HANDLE* lphFile, 
	_In_ BOOL bWrite
) {
	HANDLE hFile = CreateFile(
		lpwFilePath, 
		bWrite ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ, 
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

	SIZE_T size = (SIZE_T)li.QuadPart;
	HANDLE hMap = CreateFileMapping(hFile, NULL, bWrite ? PAGE_READWRITE : PAGE_READONLY, 0, 0, NULL);

	if (!hMap) { 
		CloseHandle(hFile); 
		return FALSE; 
	}

	LPVOID base = MapViewOfFile(hMap, bWrite ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0, 0);

	if (!base) { 
		CloseHandle(hMap); 
		CloseHandle(hFile); 
		return FALSE; 
	}

	*lplpBase = base; 
	*lpSize = size; 
	*lphMap = hMap; 
	*lphFile = hFile; 
	
	return TRUE;
}

static int CompareLetters(const void* a, const void* b) {
	char ca = *(const char*)a;
	char cb = *(const char*)b;
	int la = tolower(ca);
	int lb = tolower(cb);
	if (la < lb) {
		return -1;
	}

	if (la > lb) {
		return 1;
	}

	return (ca < cb) ? -1 : (ca > cb);
}

_Success_(return != FALSE)
BOOL SortLettersAlphabetically(
	_In_ LPCWSTR lpwFilePath
) {
	LPVOID base; 
	SIZE_T size; 
	HANDLE hMap, hFile; 
	
	if (!MapFile(lpwFilePath, &base, &size, &hMap, &hFile, TRUE)) {
		return FALSE;
	}
		
	char* p = (char*)base; 
	SIZE_T i; 
	SIZE_T count = 0;

	for (i = 0; i < size; i++) {
		if ((p[i] >= 'A' && p[i] <= 'Z') || (p[i] >= 'a' && p[i] <= 'z')) {
			count++;
		}
	}

	char* arr = HeapAlloc(ghHeap, 0, count);
	if (!arr) { 
		UnmapViewOfFile(base); 
		CloseHandle(hMap); 
		CloseHandle(hFile); 
		return FALSE; 
	}

	SIZE_T idx = 0;
	for (i = 0; i < size; i++) {
		if ((p[i] >= 'A' && p[i] <= 'Z') || (p[i] >= 'a' && p[i] <= 'z')) {
			arr[idx++] = p[i];
		}
	}

	qsort(arr, count, sizeof(char), CompareLetters);
	idx = 0;

	for (i = 0; i < size; i++) {
		if ((p[i] >= 'A' && p[i] <= 'Z') || (p[i] >= 'a' && p[i] <= 'z')) {
			p[i] = arr[idx++];
		}
	}

	HeapFree(ghHeap, 0, arr);
	UnmapViewOfFile(base); CloseHandle(hMap); CloseHandle(hFile); return TRUE;
}

_Success_(return != FALSE)
BOOL CountLowerUpper(
	_In_ LPCWSTR lpwFilePath, 
	_Out_ LPDWORD lpdwLower, 
	_Out_ LPDWORD lpdwUpper
) {
	LPVOID base; 
	SIZE_T size; 
	HANDLE hMap, hFile; 
	
	if (!MapFile(lpwFilePath, &base, &size, &hMap, &hFile, FALSE)) {
		return FALSE;
	}

	char* p = (char*)base; 
	SIZE_T i; 
	DWORD dwLower = 0, dwUpper = 0;

	for (i = 0; i < size; i++) { 
		if (p[i] >= 'a' && p[i] <= 'z') {
			dwLower++;
		}
		else if (p[i] >= 'A' && p[i] <= 'Z') {
			dwUpper++;
		}
	}

	*lpdwLower = dwLower; 
	*lpdwUpper = dwUpper;

	UnmapViewOfFile(base); 
	CloseHandle(hMap); 
	CloseHandle(hFile); 

	return TRUE;
}

_Success_(return != FALSE)
BOOL RemoveLetterAAppendCount(
	_In_ LPCWSTR lpwFilePath
) {
	LPVOID base; 
	SIZE_T size; 
	HANDLE hMap, hFile; 
	if (!MapFile(lpwFilePath, &base, &size, &hMap, &hFile, TRUE)) {
		return FALSE;
	}

	char* p = (char*)base; 
	SIZE_T i, write = 0; 
	DWORD removed = 0;

	for (i = 0; i < size; i++) { 
		if (p[i] == 'a' || p[i] == 'A') { 
			removed++; 
		} 
		else { 
			p[write++] = p[i]; 
		} 
	}

	DWORD newSize = (DWORD)(write);

	SetFilePointer(hFile, newSize, NULL, FILE_BEGIN);
	SetEndOfFile(hFile);
	UnmapViewOfFile(base);

	CloseHandle(hMap);
	CloseHandle(hFile);

	HANDLE hFile2 = CreateFile(lpwFilePath, 
		FILE_APPEND_DATA, 
		0, 
		NULL, 
		OPEN_EXISTING, 
		FILE_ATTRIBUTE_NORMAL, 
		NULL
	);

	if (hFile2 == INVALID_HANDLE_VALUE) {
		return FALSE;
	}

	char buf[64]; 
	int n = wsprintfA(buf, "%u", removed);
	DWORD dwW; 
	BOOL b = WriteFile(hFile2, buf, n, &dwW, NULL);
	CloseHandle(hFile2);

	return b;
}

static int CompareDesc(const void* a, const void* b) { 
	long va = *(long*)a; 
	long vb = *(long*)b; 
	
	if (va > vb) {
		return -1;
	}
	
	if (va < vb) {
		return 1;
	}
	
	return 0;
}

_Success_(return != FALSE)
BOOL SortNumbersDescending(
	_In_ LPCWSTR lpwFilePath
) {
	LPVOID base; 
	SIZE_T size; 
	HANDLE hMap, hFile; 
	if (!MapFile(lpwFilePath, &base, &size, &hMap, &hFile, TRUE)) {
		return FALSE;
	}

	char* p = (char*)base; 
	char* copy = HeapAlloc(ghHeap, 0, size + 1); 
	if (!copy) { 
		UnmapViewOfFile(base); 
		CloseHandle(hMap); 
		CloseHandle(hFile); 
		return FALSE; 
	}

	memcpy(copy, p, size); 
	copy[size] = 0;
	char* ctx = NULL; 
	char* tok = strtok_s(copy, " \r\n\t", &ctx);
	SIZE_T cap = 64; 
	SIZE_T cnt = 0; 
	long* arr = HeapAlloc(ghHeap, 0, cap * sizeof(long)); 
	if (!arr) { 
		HeapFree(ghHeap, 0, copy); 
		UnmapViewOfFile(base); 
		CloseHandle(hMap); 
		CloseHandle(hFile); 
		return FALSE; 
	}

	while (tok) {
		if (cnt >= cap) { 
			cap *= 2; 
			long* tmp = NULL;
			tmp = HeapReAlloc(ghHeap, 0, arr, cap * sizeof(long));
			if (tmp == NULL) {
				HeapFree(ghHeap, 0, arr);
				UnmapViewOfFile(base);
				CloseHandle(hMap);
				CloseHandle(hFile);
				return FALSE;
			}

			arr = tmp;
		}

		arr[cnt++] = strtol(tok, NULL, 10); tok = strtok_s(NULL, " \r\n\t", &ctx);
	}

	qsort(arr, cnt, sizeof(long), CompareDesc);
	
	SIZE_T pos = 0; 
	SIZE_T i; 
	for (i = 0; i < cnt; i++) { 
		int n = wsprintfA((char*)(p + pos), "%ld", arr[i]); 
		pos += n; 
		if (i + 1 < cnt) { 
			p[pos++] = '\n'; 
		} 
	}

	if (pos < size) { 
		p[pos] = 0; 
		SetFilePointer(hFile, (LONG)pos, NULL, FILE_BEGIN); 
		SetEndOfFile(hFile); 
	}

	HeapFree(ghHeap, 0, arr); 
	HeapFree(ghHeap, 0, copy);

	UnmapViewOfFile(base); 
	CloseHandle(hMap); 
	CloseHandle(hFile); 
	return TRUE;
}
