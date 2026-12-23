#include "app.h"

#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>

namespace tetris {

namespace {

constexpr wchar_t kWindowClassName[] = L"MinimalTetrisWindowClass";
constexpr wchar_t kWindowTitle[] = L"Tetris";

constexpr double kDasDelay = 0.145;
constexpr double kArrInterval = 0.042;

void enablePerMonitorDpiAwareness() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using SetCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto fn = reinterpret_cast<SetCtxFn>(reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
        if (fn && fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
            return;
        }
    }
    SetProcessDPIAware();
}

float queryWindowDpiScale(HWND hwnd) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32 && hwnd) {
        using GetDpiFn = UINT(WINAPI*)(HWND);
        auto fn = reinterpret_cast<GetDpiFn>(reinterpret_cast<void*>(GetProcAddress(user32, "GetDpiForWindow")));
        if (fn) {
            UINT dpi = fn(hwnd);
            if (dpi >= 96) {
                return static_cast<float>(dpi) / 96.0f;
            }
        }
    }
    HDC hdc = GetDC(hwnd);
    int dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) ReleaseDC(hwnd, hdc);
    return std::max(1.0f, static_cast<float>(dpi) / 96.0f);
}

void configureLightTitleBar(HWND hwnd) {
    BOOL dark = FALSE;
    constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE_VAL = 20;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_VAL, &dark, sizeof(dark));
    // Match native Windows 11 caption color to #F8F9FA seamlessly
    COLORREF captionColor = RGB(248, 249, 250);
    constexpr DWORD DWMWA_CAPTION_COLOR_VAL = 35;
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR_VAL, &captionColor, sizeof(captionColor));
}

}  // namespace

TetrisApp::TetrisApp()
    : storage_(L"data") {}

TetrisApp::~TetrisApp() {
    audio_.shutdown();
    renderer_.shutdown();
}

bool TetrisApp::init(HINSTANCE hInstance, const std::filesystem::path& baseDir) {
    hInstance_ = hInstance;
    baseDir_ = baseDir;

    enablePerMonitorDpiAwareness();

    storage_ = StorageManager(baseDir_ / L"data");
    storage_.loadAll();

    if (!renderer_.init(baseDir_ / L"assets" / L"images")) {
        return false;
    }

    audio_.init(baseDir_ / L"assets" / L"sounds",
                storage_.settings().bgmEnabled,
                storage_.settings().sfxEnabled);

    return true;
}

void TetrisApp::syncWindowDpi() {
    dpiScale_ = queryWindowDpiScale(hwnd_);
    clientW_ = static_cast<int>(std::lround(LOGICAL_WIDTH * dpiScale_));
    clientH_ = static_cast<int>(std::lround(LOGICAL_HEIGHT * dpiScale_));

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc = {0, 0, clientW_, clientH_};
    AdjustWindowRectEx(&rc, style, FALSE, 0);

    const int winW = rc.right - rc.left;
    const int winH = rc.bottom - rc.top;

    // Fit safely within work area if DPI is very high
    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const int maxW = workArea.right - workArea.left;
    const int maxH = workArea.bottom - workArea.top;
    if (winW > maxW || winH > maxH) {
        float fit = std::min(static_cast<float>(maxW - 24) / LOGICAL_WIDTH,
                             static_cast<float>(maxH - 48) / LOGICAL_HEIGHT);
        dpiScale_ = std::max(0.75f, fit);
        clientW_ = static_cast<int>(std::lround(LOGICAL_WIDTH * dpiScale_));
        clientH_ = static_cast<int>(std::lround(LOGICAL_HEIGHT * dpiScale_));
        rc = {0, 0, clientW_, clientH_};
        AdjustWindowRectEx(&rc, style, FALSE, 0);
    }

    const int finalW = rc.right - rc.left;
    const int finalH = rc.bottom - rc.top;
    const int posX = workArea.left + (maxW - finalW) / 2;
    const int posY = workArea.top + (maxH - finalH) / 2;

    SetWindowPos(hwnd_, nullptr, posX, posY, finalW, finalH, SWP_NOZORDER | SWP_NOACTIVATE);
}

int TetrisApp::run() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &TetrisApp::WndProc;
    wc.hInstance = hInstance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kWindowClassName;

    if (!RegisterClassExW(&wc)) {
        return 1;
    }

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    hwnd_ = CreateWindowExW(
        0, kWindowClassName, kWindowTitle, style,
        CW_USEDEFAULT, CW_USEDEFAULT, LOGICAL_WIDTH, LOGICAL_HEIGHT,
        nullptr, nullptr, hInstance_, this);

    if (!hwnd_) {
        return 1;
    }

    configureLightTitleBar(hwnd_);
    syncWindowDpi();
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);

    running_ = true;

    LARGE_INTEGER freq{}, prev{}, now{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);

    MSG msg{};
    while (running_) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running_ = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running_) break;

        QueryPerformanceCounter(&now);
        double dt = static_cast<double>(now.QuadPart - prev.QuadPart) / static_cast<double>(freq.QuadPart);
        prev = now;

        update(dt);
        render();

        // Cap smoothly around ~60-120 FPS without burning CPU
        LARGE_INTEGER after{};
        QueryPerformanceCounter(&after);
        double frameMs = static_cast<double>(after.QuadPart - now.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
        if (frameMs < 14.0) {
            Sleep(static_cast<DWORD>(14.0 - frameMs));
        }
    }

    return 0;
}

bool TetrisApp::capturePreviewScreens(const std::filesystem::path& outDir) {
    RenderContext ctx{};
    ctx.storage = &storage_;
    ctx.skinIndex = storage_.settings().skinIndex;
    ctx.bgmEnabled = true;
    ctx.sfxEnabled = true;

    // 1. Menu
    ctx.screen = AppScreen::Menu;
    if (!renderer_.renderToPng(outDir / L"01_menu.png", ctx)) return false;

    // 2. Human Playing (simulate a few moves for a realistic screenshot)
    game_.startNewGame(GameMode::Human, 2400, AIWeightPreset::Stable474W, AISpeed::Normal);
    for (int i = 0; i < 4; ++i) {
        if (i % 2 == 0) game_.moveLeft();
        else game_.moveRight();
        game_.hardDrop();
        game_.update(0.2);
    }
    game_.holdPiece();
    game_.update(0.25);
    ctx.screen = AppScreen::Playing;
    ctx.game = &game_;
    if (!renderer_.renderToPng(outDir / L"02_human.png", ctx)) return false;

    // 3. AI Playing (simulate 40 pieces in Turbo, then pause on Normal so target preview shows!)
    game_.startNewGame(GameMode::AI, 15800, AIWeightPreset::Stable474W, AISpeed::Turbo);
    for (int i = 0; i < 4; ++i) {
        game_.update(0.016);
    }
    game_.setAISpeed(AISpeed::Normal);
    game_.update(0.016);
    ctx.skinIndex = 1;  // Showcase Glacier Glass skin
    ctx.game = &game_;
    if (!renderer_.renderToPng(outDir / L"03_ai.png", ctx)) return false;

    // 4. Leaderboard (with sample records)
    storage_.addRecord(GameMode::AI, 48200, 312, 780);
    storage_.addRecord(GameMode::Human, 6400, 42, 118);
    storage_.addRecord(GameMode::Human, 3200, 21, 64);
    ctx.screen = AppScreen::Leaderboard;
    ctx.game = nullptr;
    ctx.leaderboardFilter = -1;
    if (!renderer_.renderToPng(outDir / L"04_leaderboard.png", ctx)) return false;
    storage_.clearLeaderboard();  // Don't leave fake sample records in user's data dir

    // 5. Rules
    ctx.screen = AppScreen::Rules;
    if (!renderer_.renderToPng(outDir / L"05_rules.png", ctx)) return false;

    // 6. Settings modal over Menu
    ctx.screen = AppScreen::Menu;
    ctx.settingsOpen = true;
    ctx.aiPreset = AIWeightPreset::Stable474W;
    if (!renderer_.renderToPng(outDir / L"06_settings.png", ctx)) return false;

    return true;
}

LRESULT CALLBACK TetrisApp::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    TetrisApp* app = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<TetrisApp*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        app->hwnd_ = hwnd;
    } else {
        app = reinterpret_cast<TetrisApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (app) {
        return app->handleMessage(hwnd, msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT TetrisApp::handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            render();
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
            handleMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_LBUTTONDOWN:
            SetCapture(hwnd);
            handleMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_LBUTTONUP:
            ReleaseCapture();
            handleMouseUp(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_MOUSEWHEEL:
            handleMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam));
            return 0;
        case WM_KEYDOWN: {
            const bool isRepeat = (lParam & (1 << 30)) != 0;
            handleKeyDown(wParam, isRepeat);
            return 0;
        }
        case WM_KEYUP:
            handleKeyUp(wParam);
            return 0;
        case WM_KILLFOCUS:
            heldMoveDir_ = 0;
            game_.setSoftDropHeld(false);
            if (screen_ == AppScreen::Playing && game_.mode() == GameMode::Human && !game_.isGameOver()) {
                game_.setPaused(true);
            }
            return 0;
        case WM_DPICHANGED:
            syncWindowDpi();
            return 0;
        case WM_CLOSE:
            if (screen_ == AppScreen::Playing && !scoreRecordedForCurrentGame_ && game_.score() > 0) {
                storage_.addRecord(game_.mode(), game_.score(), game_.linesCleared(), game_.piecesPlaced());
                scoreRecordedForCurrentGame_ = true;
            }
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            running_ = false;
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

void TetrisApp::handleGameEvents(const GameEvents& ev, bool suppressFastDropSfx) {
    if (ev.gameOverTriggered) {
        if (!scoreRecordedForCurrentGame_) {
            storage_.addRecord(game_.mode(), game_.score(), game_.linesCleared(), game_.piecesPlaced());
            scoreRecordedForCurrentGame_ = true;
        }
        audio_.playSfx(SoundEffect::GameOver);
        return;
    }

    if (ev.linesCleared > 0) {
        if (!suppressFastDropSfx) {
            audio_.playSfx(SoundEffect::Clear);
        }
    } else if (ev.locked) {
        if (!suppressFastDropSfx) {
            audio_.playSfx(SoundEffect::Drop);
        }
    }
}

void TetrisApp::handleAction(UIAction action, int param) {
    if (action == UIAction::None) return;
    audio_.playSfx(SoundEffect::Click);

    switch (action) {
        case UIAction::StartHuman:
            screen_ = AppScreen::Playing;
            scoreRecordedForCurrentGame_ = false;
            heldMoveDir_ = 0;
            game_.startNewGame(GameMode::Human,
                               storage_.highScore(GameMode::Human),
                               storage_.settings().aiPreset,
                               storage_.settings().aiSpeed);
            audio_.playSfx(SoundEffect::Start);
            break;

        case UIAction::StartAI:
            screen_ = AppScreen::Playing;
            scoreRecordedForCurrentGame_ = false;
            heldMoveDir_ = 0;
            game_.startNewGame(GameMode::AI,
                               storage_.highScore(GameMode::AI),
                               storage_.settings().aiPreset,
                               storage_.settings().aiSpeed);
            audio_.playSfx(SoundEffect::Start);
            break;

        case UIAction::OpenLeaderboard:
            if (screen_ == AppScreen::Playing && !scoreRecordedForCurrentGame_ && game_.score() > 0) {
                storage_.addRecord(game_.mode(), game_.score(), game_.linesCleared(), game_.piecesPlaced());
                scoreRecordedForCurrentGame_ = true;
            }
            leaderboardScroll_ = 0;
            screen_ = AppScreen::Leaderboard;
            break;

        case UIAction::OpenRules:
            screen_ = AppScreen::Rules;
            break;

        case UIAction::OpenSettings:
            if (!settingsOpen_) {
                settingsOpen_ = true;
                if (screen_ == AppScreen::Playing) {
                    pausedBeforeSettings_ = game_.isPaused();
                    game_.setPaused(true);
                    heldMoveDir_ = 0;
                    game_.setSoftDropHeld(false);
                }
            }
            break;

        case UIAction::CloseSettings:
            if (settingsOpen_) {
                settingsOpen_ = false;
                if (screen_ == AppScreen::Playing && !pausedBeforeSettings_ && !game_.isGameOver()) {
                    game_.setPaused(false);
                }
            }
            break;

        case UIAction::BackToMenu:
            if (screen_ == AppScreen::Playing && !scoreRecordedForCurrentGame_ && game_.score() > 0) {
                storage_.addRecord(game_.mode(), game_.score(), game_.linesCleared(), game_.piecesPlaced());
                scoreRecordedForCurrentGame_ = true;
            }
            heldMoveDir_ = 0;
            game_.setSoftDropHeld(false);
            screen_ = AppScreen::Menu;
            break;

        case UIAction::ExitApp:
            PostMessageW(hwnd_, WM_CLOSE, 0, 0);
            break;

        case UIAction::ToggleBgm:
            storage_.settings().bgmEnabled = !storage_.settings().bgmEnabled;
            audio_.setBgmEnabled(storage_.settings().bgmEnabled);
            storage_.saveSettings();
            break;

        case UIAction::ToggleSfx:
            storage_.settings().sfxEnabled = !storage_.settings().sfxEnabled;
            audio_.setSfxEnabled(storage_.settings().sfxEnabled);
            storage_.saveSettings();
            break;

        case UIAction::TogglePause:
            if (screen_ == AppScreen::Playing) {
                game_.togglePause();
                heldMoveDir_ = 0;
                game_.setSoftDropHeld(false);
            }
            break;

        case UIAction::RestartGame:
            if (screen_ == AppScreen::Playing) {
                if (!scoreRecordedForCurrentGame_ && game_.score() > 0) {
                    storage_.addRecord(game_.mode(), game_.score(), game_.linesCleared(), game_.piecesPlaced());
                }
                scoreRecordedForCurrentGame_ = false;
                heldMoveDir_ = 0;
                game_.startNewGame(game_.mode(),
                                   storage_.highScore(game_.mode()),
                                   storage_.settings().aiPreset,
                                   storage_.settings().aiSpeed);
                audio_.playSfx(SoundEffect::Start);
            }
            break;

        case UIAction::AIStepOnce:
            if (screen_ == AppScreen::Playing && game_.mode() == GameMode::AI && !game_.isGameOver()) {
                game_.setPaused(true);
                auto ev = game_.aiSingleStep();
                handleGameEvents(ev, false);
            }
            break;

        case UIAction::SetAISpeed:
            if (param >= 0 && param < static_cast<int>(AISpeed::Count)) {
                auto spd = static_cast<AISpeed>(param);
                storage_.settings().aiSpeed = spd;
                storage_.saveSettings();
                game_.setAISpeed(spd);
            }
            break;

        case UIAction::SetAIPreset:
            if (param >= 0 && param < static_cast<int>(AIWeightPreset::Count)) {
                auto preset = static_cast<AIWeightPreset>(param);
                storage_.settings().aiPreset = preset;
                storage_.saveSettings();
                game_.setAIPreset(preset);
            }
            break;

        case UIAction::SelectSkin:
            if (param >= 0 && param < static_cast<int>(SKINS.size())) {
                storage_.settings().skinIndex = param;
                storage_.saveSettings();
            }
            break;

        case UIAction::LeaderboardFilter:
            leaderboardFilter_ = param;
            leaderboardScroll_ = 0;
            break;

        case UIAction::ClearLeaderboard:
            storage_.clearLeaderboard();
            leaderboardScroll_ = 0;
            break;

        case UIAction::None:
            break;
    }
}

void TetrisApp::handleKeyDown(WPARAM vk, bool isRepeat) {
    if (settingsOpen_) {
        if (vk == VK_ESCAPE) {
            handleAction(UIAction::CloseSettings, 0);
        }
        return;
    }

    if (vk == VK_ESCAPE) {
        if (screen_ == AppScreen::Playing || screen_ == AppScreen::Leaderboard || screen_ == AppScreen::Rules) {
            handleAction(UIAction::BackToMenu, 0);
        }
        return;
    }

    if (screen_ != AppScreen::Playing) {
        return;
    }

    if (!isRepeat) {
        if (vk == 'P') {
            handleAction(UIAction::TogglePause, 0);
            return;
        }
        if (vk == 'R') {
            handleAction(UIAction::RestartGame, 0);
            return;
        }
    }

    if (game_.mode() == GameMode::AI) {
        if (!isRepeat) {
            if (vk == VK_SPACE) {
                handleAction(UIAction::AIStepOnce, 0);
            } else if (vk == '1') {
                handleAction(UIAction::SetAISpeed, 0);
            } else if (vk == '2') {
                handleAction(UIAction::SetAISpeed, 1);
            } else if (vk == '3') {
                handleAction(UIAction::SetAISpeed, 2);
            } else if (vk == '4') {
                handleAction(UIAction::SetAISpeed, 3);
            }
        }
        return;
    }

    // Human mode controls
    if (game_.isPaused() || game_.isGameOver()) return;

    switch (vk) {
        case 'A':
        case VK_LEFT:
            if (!isRepeat) {
                heldMoveDir_ = -1;
                dasTimer_ = 0.0;
                arrTimer_ = 0.0;
                handleGameEvents(game_.moveLeft());
            }
            break;
        case 'D':
        case VK_RIGHT:
            if (!isRepeat) {
                heldMoveDir_ = 1;
                dasTimer_ = 0.0;
                arrTimer_ = 0.0;
                handleGameEvents(game_.moveRight());
            }
            break;
        case 'W':
        case VK_UP:
        case 'X':
            if (!isRepeat) {
                handleGameEvents(game_.rotateCW());
            }
            break;
        case 'Z':
            if (!isRepeat) {
                handleGameEvents(game_.rotateCCW());
            }
            break;
        case 'S':
        case VK_DOWN:
            game_.setSoftDropHeld(true);
            if (!isRepeat) {
                handleGameEvents(game_.softDropStep());
            }
            break;
        case VK_SPACE:
            if (!isRepeat) {
                handleGameEvents(game_.hardDrop());
            }
            break;
        case 'C':
        case VK_SHIFT:
            if (!isRepeat) {
                handleGameEvents(game_.holdPiece());
            }
            break;
        default:
            break;
    }
}

void TetrisApp::handleKeyUp(WPARAM vk) {
    if ((vk == 'A' || vk == VK_LEFT) && heldMoveDir_ == -1) {
        heldMoveDir_ = 0;
    } else if ((vk == 'D' || vk == VK_RIGHT) && heldMoveDir_ == 1) {
        heldMoveDir_ = 0;
    } else if (vk == 'S' || vk == VK_DOWN) {
        game_.setSoftDropHeld(false);
    }
}

void TetrisApp::handleMouseMove(int px, int py) {
    mouseX_ = static_cast<float>(px) / dpiScale_;
    mouseY_ = static_cast<float>(py) / dpiScale_;
}

void TetrisApp::handleMouseDown(int px, int py) {
    handleMouseMove(px, py);
    mouseDown_ = true;
}

void TetrisApp::handleMouseUp(int px, int py) {
    handleMouseMove(px, py);
    const bool wasDown = mouseDown_;
    mouseDown_ = false;
    if (!wasDown) return;

    // Hit-test in reverse order so top-most overlay targets match first
    for (auto it = hitTargets_.rbegin(); it != hitTargets_.rend(); ++it) {
        if (it->rect.Contains(mouseX_, mouseY_)) {
            handleAction(it->action, it->param);
            return;
        }
    }
}

void TetrisApp::handleMouseWheel(int delta) {
    if (screen_ != AppScreen::Leaderboard) return;
    const auto list = storage_.records(leaderboardFilter_);
    const int maxScroll = std::max(0, static_cast<int>(list.size()) - 10);
    if (delta < 0) {
        leaderboardScroll_ = std::min(maxScroll, leaderboardScroll_ + 2);
    } else if (delta > 0) {
        leaderboardScroll_ = std::max(0, leaderboardScroll_ - 2);
    }
}

void TetrisApp::updateHorizontalRepeat(double dt) {
    if (screen_ != AppScreen::Playing || game_.mode() != GameMode::Human ||
        game_.isPaused() || game_.isGameOver() || heldMoveDir_ == 0) {
        return;
    }
    dasTimer_ += dt;
    if (dasTimer_ >= kDasDelay) {
        arrTimer_ += dt;
        while (arrTimer_ >= kArrInterval) {
            arrTimer_ -= kArrInterval;
            if (heldMoveDir_ < 0) {
                handleGameEvents(game_.moveLeft());
            } else {
                handleGameEvents(game_.moveRight());
            }
        }
    }
}

void TetrisApp::update(double dt) {
    animTime_ += dt;
    if (screen_ == AppScreen::Playing) {
        updateHorizontalRepeat(dt);
        auto ev = game_.update(dt);
        const bool suppressFastSfx =
            (game_.mode() == GameMode::AI) &&
            (game_.aiSpeed() == AISpeed::Fast || game_.aiSpeed() == AISpeed::Turbo);
        handleGameEvents(ev, suppressFastSfx);
    }
}

void TetrisApp::render() {
    if (!hwnd_) return;
    HDC hdc = GetDC(hwnd_);
    if (!hdc) return;

    RenderContext ctx{};
    ctx.screen = screen_;
    ctx.game = (screen_ == AppScreen::Playing) ? &game_ : nullptr;
    ctx.storage = &storage_;
    ctx.skinIndex = storage_.settings().skinIndex;
    ctx.bgmEnabled = storage_.settings().bgmEnabled;
    ctx.sfxEnabled = storage_.settings().sfxEnabled;
    ctx.aiPreset = storage_.settings().aiPreset;
    ctx.settingsOpen = settingsOpen_;
    ctx.leaderboardFilter = leaderboardFilter_;
    ctx.leaderboardScroll = leaderboardScroll_;
    ctx.mouseX = mouseX_;
    ctx.mouseY = mouseY_;
    ctx.mouseDown = mouseDown_;
    ctx.animTime = animTime_;

    renderer_.renderToDC(hdc, clientW_, clientH_, dpiScale_, ctx, hitTargets_);
    ReleaseDC(hwnd_, hdc);
}

}  // namespace tetris
