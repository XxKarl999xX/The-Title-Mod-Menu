// A hook may be entered immediately when EnableHook resumes other threads.
// Invoke its call-through at that exact boundary, without relying on timing.
#include "../third_party/titlehook/src/input.cpp"
#include <cstdio>

namespace {
PadFn* observed = nullptr;
bool missingAtEnable = false, failEnable = false, removed = false;
int forwarded = 0;
DWORD WINAPI originalPad(DWORD, XINPUT_STATE*) { return 12; }
DWORD WINAPI trampolinePad(DWORD, XINPUT_STATE*) { ++forwarded; return 34; }
DWORD WINAPI detourPad(DWORD, XINPUT_STATE*) { return 56; }
}
void vhLog(const char*, ...) {}
extern "C" MH_STATUS WINAPI MH_CreateHook(LPVOID, LPVOID, LPVOID* output) {
    *output = reinterpret_cast<void*>(&trampolinePad);
    return MH_OK;
}
extern "C" MH_STATUS WINAPI MH_EnableHook(LPVOID) {
    if (failEnable) return MH_ERROR_MEMORY_PROTECT;
    if (!observed || *observed != &trampolinePad) missingAtEnable = true;
    else { XINPUT_STATE state{}; (*observed)(0, &state); }
    return MH_OK;
}
extern "C" MH_STATUS WINAPI MH_RemoveHook(LPVOID) { removed = true; return MH_OK; }
int main() {
    PadFn original = nullptr;
    observed = &original;
    bool installed = hook(reinterpret_cast<void*>(&originalPad), reinterpret_cast<void*>(&detourPad), &original);
    if (!installed || missingAtEnable || forwarded != 1) {
        std::puts("FAIL: hook became callable before its original callback was published");
        return 1;
    }
    failEnable = true; removed = false; original = nullptr;
    installed = hook(reinterpret_cast<void*>(&originalPad), reinterpret_cast<void*>(&detourPad), &original);
    if (installed || !removed || original != &originalPad) {
        std::puts("FAIL: enable failure retained a removed trampoline");
        return 1;
    }
    std::puts("PASS: callback published before activation; failed activation restores the target");
    return 0;
}
