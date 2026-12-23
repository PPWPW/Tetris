#pragma once

#include "audio.h"
#include "game_state.h"
#include "leaderboard.h"
#include "renderer.h"
#include "types.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <filesystem>
#include <vector>

namespace tetris {

class TetrisApp {
public:
    TetrisApp();
    ~TetrisApp();

    bool init(HINSTANCE hInstance, const std::filesystem::path& baseDir);
    int run();
    bool capturePreviewScreens(const std::filesystem::path& outDir);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void update(double dt);
    void render();
    void handleGameEvents(const GameEvents& ev, bool suppressFastDropSfx = false);
    void handleAction(UIAction action, int param);
    void handleKeyDown(WPARAM vk, bool isRepeat);
    void handleKeyUp(WPARAM vk);
    void handleMouseMove(int px, int py);
    void handleMouseDown(int px, int py);
    void handleMouseUp(int px, int py);
    void handleMouseWheel(int delta);
    void updateHorizontalRepeat(double dt);
    void syncWindowDpi();

    HINSTANCE hInstance_ = nullptr;
    HWND hwnd_ = nullptr;
    float dpiScale_ = 1.0f;
    int clientW_ = LOGICAL_WIDTH;
    int clientH_ = LOGICAL_HEIGHT;
    bool running_ = false;

    std::filesystem::path baseDir_;
    AppScreen screen_ = AppScreen::Menu;
    GameState game_;
    StorageManager storage_;
    AudioManager audio_;
    Renderer renderer_;

    std::vector<HitTarget> hitTargets_;
    float mouseX_ = -1000.0f;
    float mouseY_ = -1000.0f;
    bool mouseDown_ = false;
    bool scoreRecordedForCurrentGame_ = false;
    bool settingsOpen_ = false;
    bool pausedBeforeSettings_ = false;

    int leaderboardFilter_ = -1;
    int leaderboardScroll_ = 0;
    double animTime_ = 0.0;

    // Smooth DAS / ARR horizontal movement repeat for Human mode
    int heldMoveDir_ = 0;   // -1 left, 0 none, +1 right
    double dasTimer_ = 0.0;
    double arrTimer_ = 0.0;
};

}  // namespace tetris
