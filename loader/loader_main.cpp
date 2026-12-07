// Arctic loader - remote LoadLibraryW injection (Arctic-Icarus loader contract).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cwchar>

static DWORD FindPid(const wchar_t* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do { if (_wcsicmp(pe.szExeFile, exe) == 0) { pid = pe.th32ProcessID; break; } }
        while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

int wmain(int argc, wchar_t** argv) {
    const wchar_t* exe = argc > 1 ? argv[1] : L"left4dead2.exe";
    DWORD pid = FindPid(exe);
    if (!pid) { fwprintf(stderr, L"[arctic] %s not running - launch the game first.\n", exe); return 1; }

    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION |
                           PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
                           PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
    if (!h) { fwprintf(stderr, L"[arctic] OpenProcess failed - run as admin?\n"); return 2; }

    BOOL wow = FALSE; IsWow64Process(h, &wow);
    const wchar_t* arch = wow ? L"win32" : L"win64";

    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    wchar_t dir[MAX_PATH];
    wcsncpy(dir, self, MAX_PATH);
    dir[MAX_PATH - 1] = 0;
    wchar_t* s = dir + wcslen(dir);
    while (s > dir && *s != L'\\') --s;
    *s = 0;                                  // ...\dist

    wchar_t dll[MAX_PATH];
    swprintf(dll, MAX_PATH, L"%s\\%s L4D2InGame.dll", dir, arch);
    if (GetFileAttributesW(dll) == INVALID_FILE_ATTRIBUTES) {
        fwprintf(stderr, L"[arctic] missing %s\n", dll);
        CloseHandle(h); return 3;
    }
    fwprintf(stdout, L"[arctic] pid=%lu -> %s\n", pid, dll);

    SIZE_T bytes = (wcslen(dll) + 1) * sizeof(wchar_t);
    void* mem = VirtualAllocEx(h, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!mem || !WriteProcessMemory(h, mem, dll, bytes, nullptr)) {
        fwprintf(stderr, L"[arctic] write failed\n"); CloseHandle(h); return 4;
    }
    auto pLoad = (LPTHREAD_START_ROUTINE)GetProcAddress(
        GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HANDLE th = CreateRemoteThread(h, nullptr, 0, pLoad, mem, 0, nullptr);
    if (!th) { fwprintf(stderr, L"[arctic] remote thread failed\n"); CloseHandle(h); return 5; }
    WaitForSingleObject(th, 8000);
    DWORD base = 0; GetExitCodeThread(th, &base);
    CloseHandle(th); VirtualFreeEx(h, mem, 0, MEM_RELEASE); CloseHandle(h);
    if (!base) { fwprintf(stderr, L"[arctic] LoadLibrary returned 0\n"); return 6; }
    fwprintf(stdout, L"[arctic] injected @ 0x%08lX  |  INSERT = menu, END = unload\n", base);
    return 0;
}
