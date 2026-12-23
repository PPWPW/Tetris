#pragma once

#include "game_state.h"
#include "leaderboard.h"
#include "types.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <gdiplus.h>

#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace tetris {

constexpr int LOGICAL_WIDTH = 820;
constexpr int LOGICAL_HEIGHT = 688;

enum class UIAction {
    None,
    StartHuman,
    StartAI,
    OpenLeaderboard,
    OpenRules,
    OpenSettings,
    CloseSettings,
    BackToMenu,
    ExitApp,
    ToggleBgm,
    ToggleSfx,
    TogglePause,
    RestartGame,
    AIStepOnce,
    SetAISpeed,
    SetAIPreset,
    SelectSkin,
    LeaderboardFilter,
    ClearLeaderboard
};

struct HitTarget {
    Gdiplus::RectF rect;
    UIAction action = UIAction::None;
    int param = 0;
};

struct RenderContext {
    AppScreen screen = AppScreen::Menu;
    const GameState* game = nullptr;
    const StorageManager* storage = nullptr;
    int skinIndex = 0;
    bool bgmEnabled = true;
    bool sfxEnabled = true;
    AIWeightPreset aiPreset = AIWeightPreset::Stable474W;
    bool settingsOpen = false;
    int leaderboardFilter = -1;  // -1=All, 0=Human, 1=AI
    int leaderboardScroll = 0;
    float mouseX = -1000.0f;
    float mouseY = -1000.0f;
    bool mouseDown = false;
    double animTime = 0.0;
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool init(const std::filesystem::path& imageDir);
    void shutdown();

    void renderToDC(HDC targetDC, int clientW, int clientH, float dpiScale,
                    const RenderContext& ctx, std::vector<HitTarget>& outTargets);

    bool renderToPng(const std::filesystem::path& outPath, const RenderContext& ctx);

private:
    enum class ButtonStyle { Filled, Tonal, Outlined, Text, DangerText };

    void ensureBackbuffer(HDC refDC, int w, int h);
    void releaseBackbuffer();

    void drawFrame(Gdiplus::Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets);
    void drawMenuScreen(Gdiplus::Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets);
    void drawPlayingScreen(Gdiplus::Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets);
    void drawLeaderboardScreen(Gdiplus::Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets);
    void drawRulesScreen(Gdiplus::Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets);

    void drawMinimalLogo(Gdiplus::Graphics& g, float centerX, float topY);
    void drawBoard(Gdiplus::Graphics& g, const GameState& game, int skinIndex);
    void drawSkinBlock(Gdiplus::Graphics& g, int skinIndex, int colorIndex, float x, float y, float size, float alpha = 1.0f);
    void drawMiniPiece(Gdiplus::Graphics& g, PieceType type, int skinIndex, const Gdiplus::RectF& box, float cellSize, float alpha = 1.0f);
    void drawSettingsModal(Gdiplus::Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets);
    void drawPauseOverlay(Gdiplus::Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets);
    void drawGameOverOverlay(Gdiplus::Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets);

    // Material 3 UI primitives
    static void addRoundedRectPath(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float radius);
    void drawSurfaceCard(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float radius = 16.0f, bool elevated = true);
    void drawPillButton(Gdiplus::Graphics& g, const Gdiplus::RectF& r, const std::wstring& text,
                        ButtonStyle style, bool active, const RenderContext& ctx,
                        UIAction action, int param, std::vector<HitTarget>& targets, float fontSize = 14.0f);
    void drawSegmentedControl(Gdiplus::Graphics& g, const Gdiplus::RectF& r,
                              const std::vector<std::wstring>& labels, int selectedIdx,
                              const RenderContext& ctx, UIAction action,
                              const std::vector<int>& params, std::vector<HitTarget>& targets,
                              float fontSize = 12.5f);
    void drawToggleSwitch(Gdiplus::Graphics& g, float rightX, float centerY, bool on,
                          const RenderContext& ctx, UIAction action, std::vector<HitTarget>& targets);
    void drawText(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::RectF& r,
                  float size, bool bold, Gdiplus::Color color,
                  Gdiplus::StringAlignment hAlign = Gdiplus::StringAlignmentNear,
                  Gdiplus::StringAlignment vAlign = Gdiplus::StringAlignmentCenter);
    void drawKeyValue(Gdiplus::Graphics& g, float x, float y, float w,
                      const std::wstring& label, const std::wstring& value,
                      Gdiplus::Color valueColor = Gdiplus::Color(255, 32, 33, 36));

    ULONG_PTR gdiplusToken_ = 0;
    bool initialized_ = false;

    std::array<std::unique_ptr<Gdiplus::Bitmap>, 9> skinBitmaps_;
    std::unique_ptr<Gdiplus::FontFamily> fontFamily_;
    std::unique_ptr<Gdiplus::FontFamily> displayFontFamily_;

    HDC memDC_ = nullptr;
    HBITMAP memBitmap_ = nullptr;
    HBITMAP oldBitmap_ = nullptr;
    int bufW_ = 0;
    int bufH_ = 0;
};

}  // namespace tetris
