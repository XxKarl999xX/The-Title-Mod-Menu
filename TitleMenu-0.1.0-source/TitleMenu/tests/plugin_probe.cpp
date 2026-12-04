#include <windows.h>
#include <cstdio>
#include <filesystem>
int wmain() {
    wchar_t exe[32768];
    if (!GetModuleFileNameW(nullptr, exe, 32768)) return 1;
    auto dir = std::filesystem::path(exe).parent_path();
    HMODULE host = LoadLibraryW((dir / L"TitleHook.dll").c_str());
    if (!host) { std::printf("FAIL loading host: %lu\n", GetLastError()); return 1; }
    HMODULE plugin = LoadLibraryW((dir / L"TitleMenu.asi").c_str());
    if (!plugin) { std::printf("FAIL loading plugin: %lu\n", GetLastError()); return 1; }
    auto shutdown = reinterpret_cast<void(*)()>(GetProcAddress(plugin, "TitleHookPluginShutdown"));
    if (!shutdown) return 1;
    shutdown(); // No camera exists yet; cleanup must be harmless.
    if (!FreeLibrary(plugin)) return 1;
    // The host waits on its own thread for a game image. Process exit reclaims it.
    std::printf("PASS: actual host + plugin import loading, registration, shutdown export and detach\n");
    return 0;
}
