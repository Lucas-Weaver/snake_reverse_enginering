#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <iostream>
DWORD find_pid(const wchar_t *  exe_name) {
    // 1. Explicitly use the Wide (W) version of the struct
    PROCESSENTRY32W pew;
    pew.dwSize = sizeof(PROCESSENTRY32W);

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    // 2. Explicitly use the Wide (W) versions of the API functions
    if (Process32FirstW(snap, &pew)) {
        do {
            // 3. Use _wcsicmp for case-insensitive comparison. No casting needed!
            if (_wcsicmp(pew.szExeFile, exe_name) == 0) {
                CloseHandle(snap);
                return pew.th32ProcessID;
            }
        } while (Process32NextW(snap, &pew));
    }

    CloseHandle(snap);
    return 0; // Process not found
}

int main(void) {
    const WCHAR * path = L"snake_original.exe";
    DWORD pid = find_pid(path);
    if (!pid) { puts("Process not found"); return 1; }

    HANDLE proc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);

    // Write DLL path into target process memory
    const char* dll_path = "C:\\Users\\infin\\source\\repos\\sre_semester_project\\sre_semester_project\\hook.dll";
    size_t path_len = strlen(dll_path) + 1;

    void* remote_buf = VirtualAllocEx(proc, NULL, path_len,
        MEM_COMMIT | MEM_RESERVE,
        PAGE_READWRITE);

    if (!WriteProcessMemory(proc, remote_buf, dll_path, path_len, NULL)) puts("failed to write memory");

    // Make the target process call LoadLibraryA(dll_path)
    HANDLE thread = CreateRemoteThread(
        proc, NULL, 0,
        (LPTHREAD_START_ROUTINE)GetProcAddress(
            GetModuleHandleA("kernel32.dll"), "LoadLibraryA"),
        remote_buf, 0, NULL
    );

    WaitForSingleObject(thread, INFINITE);

    CloseHandle(thread);
    VirtualFreeEx(proc, remote_buf, 0, MEM_RELEASE);
    CloseHandle(proc);
    return 0;
}