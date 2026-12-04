#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <string>
#include <vector>
#include "title_profile.hpp"

namespace {
struct Handle {
    HANDLE value;
    explicit Handle(HANDLE h) : value(h) {}
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    explicit operator bool() const { return value && value != INVALID_HANDLE_VALUE; }
};
std::vector<MODULEENTRY32W> modules(DWORD pid);
bool containsTitle(HANDLE process, DWORD pid) {
    for (auto& m : modules(pid)) {
        if (m.modBaseSize != title_profile::imageSize) continue;
        unsigned char header[4096]{};
        SIZE_T read = 0;
        if (ReadProcessMemory(process, m.modBaseAddr, header, sizeof(header), &read) &&
            title_profile::matches(header, read, m.modBaseSize)) return true;
    }
    return false;
}
std::vector<PROCESSENTRY32W> processes() {
    std::vector<PROCESSENTRY32W> result;
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    PROCESSENTRY32W p{}; p.dwSize = sizeof(p);
    if (snapshot && Process32FirstW(snapshot.value, &p)) do {
        if (!p.th32ProcessID || p.th32ProcessID == GetCurrentProcessId()) continue;
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, p.th32ProcessID));
        if (process && containsTitle(process.value, p.th32ProcessID)) result.push_back(p);
    } while (Process32NextW(snapshot.value, &p));
    return result;
}
std::vector<MODULEENTRY32W> modules(DWORD pid) {
    std::vector<MODULEENTRY32W> result;
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid));
    MODULEENTRY32W m{}; m.dwSize = sizeof(m);
    if (snapshot && Module32FirstW(snapshot.value, &m)) do { result.push_back(m); }
    while (Module32NextW(snapshot.value, &m));
    return result;
}
int error(const wchar_t* action) {
    fwprintf(stderr, L"%ls failed (Windows error %lu).\n", action, GetLastError());
    return 1;
}
void usage() {
    wprintf(L"TitleMenu 0.1.0 / Windows x64 / The Title\n"
        L"TitleAttach.exe              attach to the only compatible instance of The Title\n"
        L"TitleAttach.exe --list       list compatible instances of The Title\n"
        L"TitleAttach.exe --pid <PID>  choose one compatible instance\n"
        L"TitleAttach.exe --probe      inspect without loading anything\n"
        L"After attaching: F6 menu, F8 camera, F10 restore + stop.\n");
}
}
int wmain(int argc, wchar_t** argv) {
    DWORD pid = 0;
    bool list = false, probe = false;
    for (int i = 1; i < argc; ++i) {
        if (wcscmp(argv[i], L"--list") == 0) list = true;
        else if (wcscmp(argv[i], L"--probe") == 0) probe = true;
        else if (wcscmp(argv[i], L"--help") == 0) { usage(); return 0; }
        else if (wcscmp(argv[i], L"--pid") == 0 && i+1 < argc) {
            wchar_t* end = nullptr; errno = 0;
            unsigned long value = wcstoul(argv[++i], &end, 10);
            if (errno || !value || *end != 0) { fwprintf(stderr, L"Invalid PID.\n"); return 2; }
            pid = value;
        } else { usage(); return 2; }
    }
    auto running = processes();
    if (list) {
        for (auto& p : running) wprintf(L"%lu  The Title\n", p.th32ProcessID);
        if (running.empty()) wprintf(L"No compatible instance of The Title is running.\n");
        return 0;
    }
    if (!pid) {
        if (running.size() != 1) {
            fwprintf(stderr, L"Found %zu compatible instances. Load The Title, then use --list and --pid if needed.\n", running.size());
            return 2;
        }
        pid = running[0].th32ProcessID;
    }
    if (std::none_of(running.begin(), running.end(), [&](const auto& p) { return p.th32ProcessID == pid; })) {
        fwprintf(stderr, L"PID %lu does not contain a compatible image of The Title.\n", pid);
        return 2;
    }
    DWORD rights = PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ;
    if (!probe) rights |= PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE;
    Handle process(OpenProcess(rights, FALSE, pid));
    if (!process) return error(L"Opening The Title");
    if (!containsTitle(process.value, pid)) { fwprintf(stderr, L"The Title image is no longer available.\n"); return 2; }
    USHORT processMachine = 0, nativeMachine = 0;
    if (!IsWow64Process2(process.value, &processMachine, &nativeMachine)) return error(L"Checking process architecture");
    if (processMachine != IMAGE_FILE_MACHINE_UNKNOWN || nativeMachine != IMAGE_FILE_MACHINE_AMD64) {
        fwprintf(stderr, L"The target must be an x64 Windows process.\n"); return 2;
    }
    auto loaded = modules(pid);
    if (loaded.empty()) return error(L"Listing The Title modules");
    wprintf(L"Target: The Title (PID %lu); compatible image mapped.\n", pid);
    if (probe) return 0;
    wchar_t program[32768];
    DWORD length = GetModuleFileNameW(nullptr, program, 32768);
    if (!length || length >= 32768) return error(L"Locating the mod folder");
    auto folder = std::filesystem::path(program).parent_path();
    auto dll = folder / L"TitleHook.dll";
    if (!std::filesystem::is_regular_file(dll) ||
        !std::filesystem::is_regular_file(folder / L"TitleMenu.asi")) {
        fwprintf(stderr, L"Keep TitleAttach.exe, TitleHook.dll and TitleMenu.asi in the same folder.\n"); return 2;
    }
    for (auto& m : loaded) if (_wcsicmp(m.szModule, L"TitleHook.dll") == 0) {
        if (_wcsicmp(m.szExePath, dll.c_str()) == 0) {
            wprintf(L"This mod host is already loaded. Use F6, or Insert to reload plugins.\n"); return 0;
        }
        fwprintf(stderr, L"Another TitleHook.dll is already loaded. Restart The Title before using this package.\n");
        return 2;
    }
    // LoadLibraryW may be forwarded to KernelBase. Resolve the actual owner
    // and its RVA, then use that module's base in the target (ASLR aware).
    auto load = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HMODULE owner = nullptr;
    if (!load || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(load), &owner))
        return error(L"Resolving the Windows loader");
    wchar_t ownerFile[32768];
    if (!GetModuleFileNameW(owner, ownerFile, 32768)) return error(L"Resolving the loader module");
    auto ownerName = std::filesystem::path(ownerFile).filename().wstring();
    uintptr_t remoteLoad = 0;
    for (auto& m : loaded) if (_wcsicmp(m.szModule, ownerName.c_str()) == 0)
        remoteLoad = reinterpret_cast<uintptr_t>(m.modBaseAddr) +
            (reinterpret_cast<uintptr_t>(load) - reinterpret_cast<uintptr_t>(owner));
    if (!remoteLoad) { fwprintf(stderr, L"Loader module not found in the target.\n"); return 1; }
    std::wstring path = dll.wstring();
    SIZE_T bytes = (path.size()+1) * sizeof(wchar_t), written = 0;
    void* remotePath = VirtualAllocEx(process.value, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remotePath) return error(L"Allocating the library path");
    if (!WriteProcessMemory(process.value, remotePath, path.c_str(), bytes, &written) || written != bytes) {
        DWORD code = GetLastError(); VirtualFreeEx(process.value, remotePath, 0, MEM_RELEASE);
        SetLastError(code); return error(L"Copying the library path");
    }
    Handle thread(CreateRemoteThread(process.value, nullptr, 0,
        reinterpret_cast<LPTHREAD_START_ROUTINE>(remoteLoad), remotePath, 0, nullptr));
    if (!thread) {
        DWORD code = GetLastError(); VirtualFreeEx(process.value, remotePath, 0, MEM_RELEASE);
        SetLastError(code); return error(L"Loading the mod host");
    }
    DWORD wait = WaitForSingleObject(thread.value, 15000);
    if (wait != WAIT_OBJECT_0) {
        // The target may still read this buffer; retain it until process exit.
        fwprintf(stderr, L"Loading has not completed. Do not retry until you check TitleHook.log or restart the game.\n");
        return 3;
    }
    VirtualFreeEx(process.value, remotePath, 0, MEM_RELEASE);
    for (auto& m : modules(pid)) if (_wcsicmp(m.szExePath, dll.c_str()) == 0) {
        wprintf(L"Mod host loaded. Its log is beside this program: TitleHook.log\n"
            L"Wait for the in-game ready message. F6: menu; F8: camera.\n"
            L"Xbox: click both sticks (L3 + R3): menu; R3 + D-pad Right: camera.\n"); return 0;
    }
    fwprintf(stderr, L"Windows did not load TitleHook.dll. Check that the full package was extracted.\n");
    return 1;
}
