#include "app.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

#include <filesystem>
#include <string>

namespace {

std::filesystem::path resolveBaseDir() {
    wchar_t exePath[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::filesystem::path dir = (len > 0)
        ? std::filesystem::path(exePath).parent_path()
        : std::filesystem::current_path();

    // Check executable directory first, then parent directory (e.g. build/Tetris.exe)
    if (std::filesystem::exists(dir / L"assets")) {
        return dir;
    }
    if (std::filesystem::exists(dir.parent_path() / L"assets")) {
        return dir.parent_path();
    }
    if (std::filesystem::exists(std::filesystem::current_path() / L"assets")) {
        return std::filesystem::current_path();
    }
    return dir;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    const auto baseDir = resolveBaseDir();

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::filesystem::path captureDir;
    if (argv) {
        for (int i = 1; i + 1 < argc; ++i) {
            if (std::wstring(argv[i]) == L"--capture-preview") {
                captureDir = argv[i + 1];
            }
        }
        LocalFree(argv);
    }

    tetris::TetrisApp app;
    if (!app.init(hInstance, baseDir)) {
        MessageBoxW(nullptr, L"初始化图形或资源失败，请确认 assets 目录存在。",
                    L"Tetris 初始化错误", MB_OK | MB_ICONERROR);
        return 1;
    }

    if (!captureDir.empty()) {
        return app.capturePreviewScreens(captureDir) ? 0 : 2;
    }

    return app.run();
}
