#include "renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

namespace tetris {

namespace {

using namespace Gdiplus;

// Google Material 3 Light Palette
const Color kCanvasBg(255, 248, 249, 250);       // #F8F9FA
const Color kSurfaceWhite(255, 255, 255, 255);   // #FFFFFF
const Color kSurfaceTonal(255, 241, 243, 244);   // #F1F3F4
const Color kWellBg(255, 238, 242, 246);         // #EEF2F6
const Color kWellGrid(255, 224, 230, 237);       // #E0E6ED

const Color kBorderSubtle(255, 232, 234, 237);   // #E8EAED
const Color kBorderMedium(255, 218, 220, 224);   // #DADCE0

const Color kInkPrimary(255, 32, 33, 36);        // #202124
const Color kInkSecondary(255, 95, 99, 104);     // #5F6368
const Color kInkTertiary(255, 128, 134, 139);    // #80868B

const Color kGoogleBlue(255, 26, 115, 232);      // #1A73E8
const Color kGoogleBlueHover(255, 23, 101, 204); // #1765CC
const Color kGoogleBlueTint(255, 232, 240, 254); // #E8F0FE
const Color kGoogleBlueTintHov(255, 210, 227, 252);
const Color kGoogleBlueDark(255, 25, 103, 210);  // #1967D2

const Color kGoogleRed(255, 217, 48, 37);        // #D93025
const Color kGoogleRedTint(255, 252, 232, 230);  // #FCE8E6
const Color kGoogleAmberText(255, 176, 96, 0);   // #B06000
const Color kGoogleYellowTint(255, 254, 247, 224);
const Color kGoogleGreen(255, 30, 142, 62);      // #1E8E3E
const Color kGoogleGreenTint(255, 230, 244, 234);// #E6F4EA

const Color kBrandBlue(255, 66, 133, 244);       // #4285F4
const Color kBrandRed(255, 234, 67, 53);         // #EA4335
const Color kBrandYellow(255, 251, 188, 4);      // #FBBC04
const Color kBrandGreen(255, 52, 168, 83);       // #34A853

std::wstring formatNumber(int n) {
    std::wstring s = std::to_wstring(n);
    int insertPos = static_cast<int>(s.length()) - 3;
    while (insertPos > 0) {
        if (s[insertPos - 1] == L'-') break;
        s.insert(insertPos, L",");
        insertPos -= 3;
    }
    return s;
}

std::wstring formatTimestamp(std::time_t ts) {
    std::tm tmBuf{};
    localtime_s(&tmBuf, &ts);
    wchar_t buf[32];
    std::wcsftime(buf, 32, L"%Y-%m-%d %H:%M", &tmBuf);
    return buf;
}

std::wstring formatDouble(double v, int decimals) {
    wchar_t fmt[16];
    wchar_t buf[64];
    std::swprintf(fmt, 16, L"%%.%df", decimals);
    std::swprintf(buf, 64, fmt, v);
    return buf;
}

bool getPngEncoderClsid(CLSID* outClsid) {
    UINT num = 0;
    UINT size = 0;
    GetImageEncodersSize(&num, &size);
    if (size == 0) return false;
    std::vector<BYTE> buffer(size);
    auto* codecs = reinterpret_cast<ImageCodecInfo*>(buffer.data());
    GetImageEncoders(num, size, codecs);
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(codecs[i].MimeType, L"image/png") == 0) {
            *outClsid = codecs[i].Clsid;
            return true;
        }
    }
    return false;
}

std::unique_ptr<Bitmap> loadBitmapFromFile(const std::filesystem::path& path) {
    if (!std::filesystem::exists(path)) return nullptr;
    auto bmp = std::make_unique<Bitmap>(path.c_str());
    if (bmp->GetLastStatus() != Ok) return nullptr;
    return bmp;
}

}  // namespace

Renderer::Renderer() = default;

Renderer::~Renderer() {
    shutdown();
}

bool Renderer::init(const std::filesystem::path& imageDir) {
    if (initialized_) return true;

    GdiplusStartupInput input;
    if (GdiplusStartup(&gdiplusToken_, &input, nullptr) != Ok) {
        return false;
    }
    initialized_ = true;

    fontFamily_ = std::make_unique<FontFamily>(L"Microsoft YaHei UI");
    if (fontFamily_->GetLastStatus() != Ok) {
        fontFamily_ = std::make_unique<FontFamily>(L"Microsoft YaHei");
    }
    if (fontFamily_->GetLastStatus() != Ok) {
        fontFamily_.reset(FontFamily::GenericSansSerif()->Clone());
    }

    displayFontFamily_ = std::make_unique<FontFamily>(L"Segoe UI");
    if (displayFontFamily_->GetLastStatus() != Ok) {
        displayFontFamily_.reset(fontFamily_->Clone());
    }

    for (size_t i = 0; i < SKINS.size(); ++i) {
        skinBitmaps_[i] = loadBitmapFromFile(imageDir / SKINS[i].filename);
    }

    return true;
}

void Renderer::shutdown() {
    releaseBackbuffer();
    for (auto& bmp : skinBitmaps_) {
        bmp.reset();
    }
    fontFamily_.reset();
    displayFontFamily_.reset();
    if (initialized_) {
        GdiplusShutdown(gdiplusToken_);
        gdiplusToken_ = 0;
        initialized_ = false;
    }
}

void Renderer::releaseBackbuffer() {
    if (memDC_) {
        if (oldBitmap_) {
            SelectObject(memDC_, oldBitmap_);
            oldBitmap_ = nullptr;
        }
        if (memBitmap_) {
            DeleteObject(memBitmap_);
            memBitmap_ = nullptr;
        }
        DeleteDC(memDC_);
        memDC_ = nullptr;
    }
    bufW_ = 0;
    bufH_ = 0;
}

void Renderer::ensureBackbuffer(HDC refDC, int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (memDC_ && bufW_ == w && bufH_ == h) return;

    releaseBackbuffer();
    memDC_ = CreateCompatibleDC(refDC);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    memBitmap_ = CreateDIBSection(refDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    oldBitmap_ = static_cast<HBITMAP>(SelectObject(memDC_, memBitmap_));
    bufW_ = w;
    bufH_ = h;
}

void Renderer::addRoundedRectPath(GraphicsPath& path, const RectF& r, float radius) {
    const float d = std::min(radius * 2.0f, std::min(r.Width, r.Height));
    if (d <= 0.5f) {
        path.AddRectangle(r);
        return;
    }
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void Renderer::drawSurfaceCard(Graphics& g, const RectF& r, float radius, bool elevated) {
    if (elevated) {
        GraphicsPath s1;
        addRoundedRectPath(s1, RectF(r.X - 1.0f, r.Y + 3.0f, r.Width + 2.0f, r.Height + 1.0f), radius + 1.0f);
        SolidBrush sb1(Color(10, 60, 64, 67));
        g.FillPath(&sb1, &s1);

        GraphicsPath s2;
        addRoundedRectPath(s2, RectF(r.X, r.Y + 1.5f, r.Width, r.Height), radius);
        SolidBrush sb2(Color(15, 60, 64, 67));
        g.FillPath(&sb2, &s2);
    }

    GraphicsPath path;
    addRoundedRectPath(path, r, radius);
    SolidBrush fill(kSurfaceWhite);
    g.FillPath(&fill, &path);

    Pen border(kBorderSubtle, 1.0f);
    g.DrawPath(&border, &path);
}

void Renderer::drawText(Graphics& g, const std::wstring& text, const RectF& r,
                        float size, bool bold, Color color,
                        StringAlignment hAlign, StringAlignment vAlign) {
    Font font(fontFamily_.get(), size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    SolidBrush brush(color);
    StringFormat fmt;
    fmt.SetAlignment(hAlign);
    fmt.SetLineAlignment(vAlign);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    g.DrawString(text.c_str(), -1, &font, r, &fmt, &brush);
}

void Renderer::drawPillButton(Graphics& g, const RectF& r, const std::wstring& text,
                              ButtonStyle style, bool active, const RenderContext& ctx,
                              UIAction action, int param, std::vector<HitTarget>& targets, float fontSize) {
    if (action != UIAction::None) {
        targets.push_back({r, action, param});
    }

    const bool hovered = r.Contains(ctx.mouseX, ctx.mouseY);
    const bool pressed = hovered && ctx.mouseDown;
    const float radius = r.Height * 0.5f;

    Color fillCol(0, 0, 0, 0);
    Color borderCol(0, 0, 0, 0);
    Color textCol = kInkPrimary;
    bool drawBorder = false;
    bool drawShadow = false;

    switch (style) {
        case ButtonStyle::Filled:
            fillCol = pressed ? Color(255, 21, 88, 176)
                              : (hovered ? kGoogleBlueHover : kGoogleBlue);
            textCol = kSurfaceWhite;
            drawShadow = hovered && !pressed;
            break;

        case ButtonStyle::Tonal:
            if (active) {
                fillCol = hovered ? kGoogleBlueTintHov : kGoogleBlueTint;
                textCol = kGoogleBlueDark;
            } else {
                fillCol = pressed ? Color(255, 218, 222, 227)
                                  : (hovered ? Color(255, 232, 234, 237) : kSurfaceTonal);
                textCol = kInkPrimary;
            }
            break;

        case ButtonStyle::Outlined:
            fillCol = pressed ? Color(255, 232, 240, 254)
                              : (hovered ? Color(255, 244, 248, 254) : kSurfaceWhite);
            borderCol = hovered || active ? kGoogleBlue : kBorderMedium;
            textCol = active ? kGoogleBlueDark : kInkPrimary;
            drawBorder = true;
            break;

        case ButtonStyle::Text:
            fillCol = pressed ? Color(255, 232, 234, 237)
                              : (hovered ? Color(255, 241, 243, 244) : Color(0, 0, 0, 0));
            textCol = active ? kGoogleBlueDark : kInkSecondary;
            break;

        case ButtonStyle::DangerText:
            fillCol = pressed ? Color(255, 246, 216, 213)
                              : (hovered ? kGoogleRedTint : Color(0, 0, 0, 0));
            textCol = hovered ? kGoogleRed : kInkSecondary;
            break;
    }

    if (drawShadow) {
        GraphicsPath sp;
        addRoundedRectPath(sp, RectF(r.X, r.Y + 2.0f, r.Width, r.Height), radius);
        SolidBrush sb(Color(38, 26, 115, 232));
        g.FillPath(&sb, &sp);
    }

    GraphicsPath path;
    addRoundedRectPath(path, r, radius);
    if (fillCol.GetA() > 0) {
        SolidBrush fill(fillCol);
        g.FillPath(&fill, &path);
    }
    if (drawBorder) {
        Pen pen(borderCol, active ? 1.4f : 1.0f);
        g.DrawPath(&pen, &path);
    }

    const bool bold = (style == ButtonStyle::Filled || active);
    drawText(g, text, r, fontSize, bold, textCol, StringAlignmentCenter, StringAlignmentCenter);
}

void Renderer::drawSegmentedControl(Graphics& g, const RectF& r,
                                    const std::vector<std::wstring>& labels, int selectedIdx,
                                    const RenderContext& ctx, UIAction action,
                                    const std::vector<int>& params, std::vector<HitTarget>& targets,
                                    float fontSize) {
    if (labels.empty()) return;

    const float radius = r.Height * 0.5f;
    GraphicsPath trackPath;
    addRoundedRectPath(trackPath, r, radius);
    SolidBrush trackBrush(kSurfaceTonal);
    g.FillPath(&trackBrush, &trackPath);

    const float pad = 3.0f;
    const float innerW = r.Width - pad * 2.0f;
    const float segW = innerW / static_cast<float>(labels.size());
    const float segH = r.Height - pad * 2.0f;

    for (size_t i = 0; i < labels.size(); ++i) {
        const RectF sr(r.X + pad + segW * static_cast<float>(i), r.Y + pad, segW, segH);
        const int param = (i < params.size()) ? params[i] : static_cast<int>(i);
        targets.push_back({sr, action, param});

        const bool isSelected = (static_cast<int>(i) == selectedIdx);
        const bool isHovered = sr.Contains(ctx.mouseX, ctx.mouseY);

        if (isSelected) {
            GraphicsPath sh;
            addRoundedRectPath(sh, RectF(sr.X, sr.Y + 1.0f, sr.Width, sr.Height), segH * 0.5f);
            SolidBrush shb(Color(18, 60, 64, 67));
            g.FillPath(&shb, &sh);

            GraphicsPath sp;
            addRoundedRectPath(sp, sr, segH * 0.5f);
            SolidBrush sb(kSurfaceWhite);
            g.FillPath(&sb, &sp);
        } else if (isHovered) {
            GraphicsPath sp;
            addRoundedRectPath(sp, sr, segH * 0.5f);
            SolidBrush sb(Color(120, 255, 255, 255));
            g.FillPath(&sb, &sp);
        }

        drawText(g, labels[i], sr, fontSize, isSelected,
                 isSelected ? kGoogleBlueDark : kInkSecondary,
                 StringAlignmentCenter, StringAlignmentCenter);
    }
}

void Renderer::drawToggleSwitch(Graphics& g, float rightX, float centerY, bool on,
                                const RenderContext& ctx, UIAction action, std::vector<HitTarget>& targets) {
    const float w = 44.0f;
    const float h = 24.0f;
    const RectF track(rightX - w, centerY - h * 0.5f, w, h);
    targets.push_back({RectF(track.X - 6.0f, track.Y - 6.0f, w + 12.0f, h + 12.0f), action, 0});

    const bool hovered = track.Contains(ctx.mouseX, ctx.mouseY);

    GraphicsPath tp;
    addRoundedRectPath(tp, track, h * 0.5f);
    SolidBrush tb(on ? (hovered ? kGoogleBlueHover : kGoogleBlue)
                     : (hovered ? Color(255, 189, 193, 198) : Color(255, 218, 220, 224)));
    g.FillPath(&tb, &tp);

    const float thumbD = 18.0f;
    const float thumbX = on ? (track.X + w - thumbD - 3.0f) : (track.X + 3.0f);
    const float thumbY = track.Y + 3.0f;
    SolidBrush shadow(Color(35, 0, 0, 0));
    g.FillEllipse(&shadow, thumbX, thumbY + 1.0f, thumbD, thumbD);
    SolidBrush thumb(kSurfaceWhite);
    g.FillEllipse(&thumb, thumbX, thumbY, thumbD, thumbD);
}

void Renderer::drawKeyValue(Graphics& g, float x, float y, float w,
                            const std::wstring& label, const std::wstring& value, Color valueColor) {
    drawText(g, label, RectF(x, y, w * 0.54f, 22.0f), 13.0f, false, kInkSecondary,
             StringAlignmentNear, StringAlignmentCenter);
    drawText(g, value, RectF(x + w * 0.42f, y, w * 0.58f, 22.0f), 13.5f, true, valueColor,
             StringAlignmentFar, StringAlignmentCenter);
}

void Renderer::drawMinimalLogo(Graphics& g, float centerX, float topY) {
    const float u = 20.0f;
    const float gap = 4.5f;
    const float stride = u + gap;
    const float startX = centerX - (3.0f * u + 2.0f * gap) * 0.5f;

    struct Tile { int col; int row; Color colr; };
    const Tile tiles[4] = {
        {1, 0, kBrandBlue},
        {0, 1, kBrandRed},
        {1, 1, kBrandYellow},
        {2, 1, kBrandGreen},
    };
    for (const auto& t : tiles) {
        GraphicsPath p;
        addRoundedRectPath(p, RectF(startX + t.col * stride, topY + t.row * stride, u, u), 5.5f);
        SolidBrush b(t.colr);
        g.FillPath(&b, &p);
    }
}

void Renderer::drawSkinBlock(Graphics& g, int skinIndex, int colorIndex,
                             float x, float y, float size, float alpha) {
    if (skinIndex < 0 || skinIndex >= static_cast<int>(skinBitmaps_.size())) {
        skinIndex = 0;
    }
    Bitmap* sheet = skinBitmaps_[skinIndex].get();
    if (sheet) {
        const int sx = (colorIndex % 8) * 30;
        const int sy = (colorIndex / 8) * 30;
        if (alpha < 0.99f) {
            ImageAttributes attrs;
            ColorMatrix cm = {{
                {1, 0, 0, 0, 0},
                {0, 1, 0, 0, 0},
                {0, 0, 1, 0, 0},
                {0, 0, 0, alpha, 0},
                {0, 0, 0, 0, 1},
            }};
            attrs.SetColorMatrix(&cm, ColorMatrixFlagsDefault, ColorAdjustTypeBitmap);
            g.DrawImage(sheet, RectF(x, y, size, size),
                        static_cast<float>(sx), static_cast<float>(sy), 30.0f, 30.0f,
                        UnitPixel, &attrs);
        } else {
            g.DrawImage(sheet, RectF(x, y, size, size),
                        static_cast<float>(sx), static_cast<float>(sy), 30.0f, 30.0f,
                        UnitPixel);
        }
    } else {
        SolidBrush b(Color(static_cast<BYTE>(alpha * 255), 66, 133, 244));
        g.FillRectangle(&b, x + 1.0f, y + 1.0f, size - 2.0f, size - 2.0f);
    }
}

void Renderer::drawMiniPiece(Graphics& g, PieceType type, int skinIndex,
                             const RectF& box, float cellSize, float alpha) {
    const auto& def = getTetrominoDef(type);
    const float pw = def.width[0] * cellSize;
    const float ph = def.height[0] * cellSize;
    const float ox = box.X + (box.Width - pw) * 0.5f;
    const float oy = box.Y + (box.Height - ph) * 0.5f;

    for (int dy = 0; dy < 4; ++dy) {
        for (int dx = 0; dx < 4; ++dx) {
            if (def.shape[0][dy][dx]) {
                drawSkinBlock(g, skinIndex, def.colorIndex,
                              ox + dx * cellSize, oy + dy * cellSize, cellSize, alpha);
            }
        }
    }
}

void Renderer::drawMenuScreen(Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets) {
    // Serene, uncluttered Google-style homepage
    SolidBrush bg(kCanvasBg);
    g.FillRectangle(&bg, 0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT);

    const float cx = LOGICAL_WIDTH * 0.5f;

    // Centered Hero: Emblem + Wordmark
    drawMinimalLogo(g, cx, 178.0f);

    {
        Font titleFont(displayFontFamily_.get(), 60.0f, FontStyleBold, UnitPixel);
        SolidBrush brush(kInkPrimary);
        StringFormat fmt;
        fmt.SetAlignment(StringAlignmentCenter);
        fmt.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(L"Tetris", -1, &titleFont, RectF(cx - 220.0f, 244.0f, 440.0f, 76.0f), &fmt, &brush);
    }

    // Two clear primary actions
    drawPillButton(g, RectF(cx - 188.0f, 358.0f, 180.0f, 48.0f), L"开始游戏",
                   ButtonStyle::Filled, false, ctx, UIAction::StartHuman, 0, targets, 15.5f);
    drawPillButton(g, RectF(cx + 8.0f, 358.0f, 180.0f, 48.0f), L"AI 演示",
                   ButtonStyle::Tonal, true, ctx, UIAction::StartAI, 0, targets, 15.5f);

    // Quiet secondary navigation links
    drawPillButton(g, RectF(cx - 196.0f, 434.0f, 92.0f, 38.0f), L"排行榜",
                   ButtonStyle::Text, false, ctx, UIAction::OpenLeaderboard, 0, targets, 14.0f);
    drawPillButton(g, RectF(cx - 98.0f, 434.0f, 92.0f, 38.0f), L"规则",
                   ButtonStyle::Text, false, ctx, UIAction::OpenRules, 0, targets, 14.0f);
    drawPillButton(g, RectF(cx + 0.0f, 434.0f, 92.0f, 38.0f), L"设置",
                   ButtonStyle::Text, false, ctx, UIAction::OpenSettings, 0, targets, 14.0f);
    drawPillButton(g, RectF(cx + 98.0f, 434.0f, 92.0f, 38.0f), L"退出",
                   ButtonStyle::DangerText, false, ctx, UIAction::ExitApp, 0, targets, 14.0f);
}

void Renderer::drawBoard(Graphics& g, const GameState& game, int skinIndex) {
    constexpr float boardX = 260.0f;
    constexpr float boardY = 70.0f;
    constexpr float cell = 30.0f;
    constexpr float boardW = BOARD_WIDTH * cell;   // 300
    constexpr float boardH = BOARD_HEIGHT * cell;  // 600

    drawSurfaceCard(g, RectF(boardX - 8.0f, boardY - 8.0f, boardW + 16.0f, boardH + 16.0f), 16.0f, true);

    GraphicsPath wellClip;
    addRoundedRectPath(wellClip, RectF(boardX, boardY, boardW, boardH), 8.0f);
    SolidBrush wellBrush(kWellBg);
    g.FillPath(&wellBrush, &wellClip);

    GraphicsState saved = g.Save();
    g.SetClip(&wellClip);

    Pen gridPen(kWellGrid, 1.0f);
    for (int col = 1; col < BOARD_WIDTH; ++col) {
        g.DrawLine(&gridPen, boardX + col * cell, boardY, boardX + col * cell, boardY + boardH);
    }
    for (int row = 1; row < BOARD_HEIGHT; ++row) {
        g.DrawLine(&gridPen, boardX, boardY + row * cell, boardX + boardW, boardY + row * cell);
    }

    Pen warnPen(Color(90, 217, 48, 37), 1.0f);
    warnPen.SetDashStyle(DashStyleDash);
    const float warnY = boardY + AI_OVERFLOW_ROWS * cell;
    g.DrawLine(&warnPen, boardX, warnY, boardX + boardW, warnY);

    const auto& board = game.board();
    for (int row = 0; row < BOARD_HEIGHT; ++row) {
        for (int col = 0; col < BOARD_WIDTH; ++col) {
            const int val = board.cells[row][col];
            if (val > 0) {
                drawSkinBlock(g, skinIndex, val - 1,
                              boardX + col * cell, boardY + row * cell, cell);
            }
        }
    }

    const double lfAlpha = game.lockFlashAlpha();
    if (lfAlpha > 0.01) {
        SolidBrush flashBrush(Color(static_cast<BYTE>(lfAlpha * 95), 255, 255, 255));
        for (const auto& c : game.lockFlashCells()) {
            g.FillRectangle(&flashBrush, boardX + c.x * cell, boardY + c.y * cell, cell, cell);
        }
    }

    if (!game.isClearingLines() && !game.isGameOver()) {
        const auto& cur = game.current();
        const auto& def = getTetrominoDef(cur.type);

        if (game.mode() == GameMode::Human) {
            const int gy = game.ghostY();
            if (gy > cur.y) {
                for (int dy = 0; dy < 4; ++dy) {
                    for (int dx = 0; dx < 4; ++dx) {
                        if (def.shape[cur.angle][dy][dx]) {
                            const float gx = boardX + (cur.x + dx) * cell;
                            const float gyPx = boardY + (gy + dy) * cell;
                            drawSkinBlock(g, skinIndex, cur.colorIndex, gx, gyPx, cell, 0.22f);
                            Pen ghostPen(Color(115, 95, 99, 104), 1.2f);
                            g.DrawRectangle(&ghostPen, gx + 1.0f, gyPx + 1.0f, cell - 2.0f, cell - 2.0f);
                        }
                    }
                }
            }
        } else if (game.hasAIPlan() &&
                   (game.aiSpeed() == AISpeed::Slow || game.aiSpeed() == AISpeed::Normal)) {
            const auto& plan = game.aiPlan();
            Pen targetPen(Color(180, 26, 115, 232), 1.8f);
            SolidBrush targetFill(Color(34, 26, 115, 232));
            for (int dy = 0; dy < 4; ++dy) {
                for (int dx = 0; dx < 4; ++dx) {
                    if (def.shape[plan.angle][dy][dx]) {
                        const float tx = boardX + (plan.x + dx) * cell;
                        const float ty = boardY + (plan.y + dy) * cell;
                        g.FillRectangle(&targetFill, tx + 1.0f, ty + 1.0f, cell - 2.0f, cell - 2.0f);
                        g.DrawRectangle(&targetPen, tx + 1.5f, ty + 1.5f, cell - 3.0f, cell - 3.0f);
                    }
                }
            }
        }

        for (int dy = 0; dy < 4; ++dy) {
            for (int dx = 0; dx < 4; ++dx) {
                if (def.shape[cur.angle][dy][dx]) {
                    const int py = cur.y + dy;
                    if (py >= 0) {
                        drawSkinBlock(g, skinIndex, cur.colorIndex,
                                      boardX + (cur.x + dx) * cell, boardY + py * cell, cell);
                    }
                }
            }
        }
    }

    if (game.isClearingLines()) {
        const double p = game.clearProgress();
        const BYTE alpha = static_cast<BYTE>((1.0 - p * 0.45) * 235);
        SolidBrush sweep(Color(alpha, 255, 255, 255));
        for (int row : game.clearingRows()) {
            g.FillRectangle(&sweep, boardX, boardY + row * cell, boardW, cell);
        }
    }

    g.Restore(saved);

    Pen wellBorder(kBorderMedium, 1.0f);
    g.DrawPath(&wellBorder, &wellClip);

    const double tAlpha = game.toastAlpha();
    if (tAlpha > 0.02 && !game.toastText().empty()) {
        const BYTE a = static_cast<BYTE>(tAlpha * 255);
        const RectF badge(boardX + 52.0f, boardY + 132.0f, boardW - 104.0f, 36.0f);
        GraphicsPath bp;
        addRoundedRectPath(bp, badge, 18.0f);
        SolidBrush bg(Color(static_cast<BYTE>(tAlpha * 245), 255, 255, 255));
        Pen border(Color(a, 218, 220, 224), 1.0f);
        g.FillPath(&bg, &bp);
        g.DrawPath(&border, &bp);
        drawText(g, game.toastText(), badge, 14.5f, true, Color(a, 26, 115, 232),
                 StringAlignmentCenter, StringAlignmentCenter);
    }
}

void Renderer::drawPlayingScreen(Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets) {
    SolidBrush bg(kCanvasBg);
    g.FillRectangle(&bg, 0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT);

    if (!ctx.game) return;
    const GameState& game = *ctx.game;
    const bool isAI = (game.mode() == GameMode::AI);

    // Ultra-clean top bar: only Back + Mode on left, Pause / Restart / Settings on right
    SolidBrush headerBg(kSurfaceWhite);
    g.FillRectangle(&headerBg, 0, 0, LOGICAL_WIDTH, 50);
    Pen headerLine(kBorderSubtle, 1.0f);
    g.DrawLine(&headerLine, 0.0f, 50.0f, static_cast<float>(LOGICAL_WIDTH), 50.0f);

    drawPillButton(g, RectF(14.0f, 8.0f, 74.0f, 34.0f), L"← 返回",
                   ButtonStyle::Text, false, ctx, UIAction::BackToMenu, 0, targets, 13.5f);

    SolidBrush dotBrush(isAI ? kBrandBlue : kBrandGreen);
    g.FillEllipse(&dotBrush, 102.0f, 21.0f, 8.0f, 8.0f);
    drawText(g, isAI ? L"AI 演示" : L"经典模式", RectF(118.0f, 0.0f, 180.0f, 50.0f),
             14.5f, true, kInkPrimary);

    drawPillButton(g, RectF(584.0f, 8.0f, 68.0f, 34.0f),
                   game.isPaused() ? L"继续" : L"暂停",
                   ButtonStyle::Text, game.isPaused(), ctx, UIAction::TogglePause, 0, targets, 13.0f);
    drawPillButton(g, RectF(658.0f, 8.0f, 68.0f, 34.0f), L"重开",
                   ButtonStyle::Text, false, ctx, UIAction::RestartGame, 0, targets, 13.0f);
    drawPillButton(g, RectF(732.0f, 8.0f, 72.0f, 34.0f), L"设置",
                   ButtonStyle::Tonal, false, ctx, UIAction::OpenSettings, 0, targets, 13.0f);

    // ==================== CENTER HERO PLAYFIELD (x=260..560) ====================
    drawBoard(g, game, ctx.skinIndex);

    // ==================== LEFT COLUMN (Calm, Focused Essentials) ====================
    if (!isAI) {
        // Symmetric Hold card (matches Next card on the right)
        const RectF holdCard(48.0f, 70.0f, 178.0f, 124.0f);
        drawSurfaceCard(g, holdCard, 16.0f, true);
        drawText(g, L"暂存", RectF(64.0f, 82.0f, 146.0f, 18.0f), 12.5f, true, kInkTertiary);

        const RectF holdWell(64.0f, 108.0f, 146.0f, 70.0f);
        GraphicsPath hp;
        addRoundedRectPath(hp, holdWell, 10.0f);
        SolidBrush hw(kWellBg);
        g.FillPath(&hw, &hp);
        if (game.held().has_value()) {
            drawMiniPiece(g, *game.held(), ctx.skinIndex, holdWell, 21.0f,
                          game.holdUsed() ? 0.35f : 1.0f);
        } else {
            drawText(g, L"—", holdWell, 14.0f, false, kInkTertiary,
                     StringAlignmentCenter, StringAlignmentCenter);
        }

        // Open, quiet Score & Key Stats (no heavy extra card border, generous whitespace)
        const float sx = 54.0f;
        const float sw = 166.0f;
        drawText(g, L"得分", RectF(sx, 224.0f, sw, 18.0f), 12.5f, false, kInkTertiary);
        drawText(g, formatNumber(game.score()), RectF(sx, 244.0f, sw, 44.0f), 34.0f, true, kInkPrimary);

        Pen div(kBorderSubtle, 1.0f);
        g.DrawLine(&div, sx, 302.0f, sx + sw, 302.0f);

        drawKeyValue(g, sx, 318.0f, sw, L"最高", formatNumber(game.highScore()), kGoogleBlue);
        drawKeyValue(g, sx, 354.0f, sw, L"等级", L"Lv. " + std::to_wstring(game.level()));
        drawKeyValue(g, sx, 390.0f, sw, L"消行", std::to_wstring(game.linesCleared()));

        if (game.combo() >= 2) {
            const RectF chip(sx, 438.0f, 96.0f, 28.0f);
            GraphicsPath cp;
            addRoundedRectPath(cp, chip, 14.0f);
            SolidBrush cb(kGoogleYellowTint);
            g.FillPath(&cb, &cp);
            drawText(g, std::to_wstring(game.combo()) + L"x 连击", chip, 12.5f, true, kGoogleAmberText,
                     StringAlignmentCenter, StringAlignmentCenter);
        }
    } else {
        // AI Mode Left Column: Speed + Step + Clean Score Metrics (no cluttered 6-feature dump)
        const float ax = 36.0f;
        const float aw = 194.0f;

        drawText(g, L"速度", RectF(ax + 4.0f, 74.0f, aw, 18.0f), 12.5f, false, kInkTertiary);
        drawSegmentedControl(g, RectF(ax, 98.0f, aw, 34.0f),
                             {L"慢", L"常规", L"快", L"极速"},
                             static_cast<int>(game.aiSpeed()),
                             ctx, UIAction::SetAISpeed, {0, 1, 2, 3}, targets, 12.0f);

        drawPillButton(g, RectF(ax, 144.0f, 92.0f, 34.0f),
                       game.isPaused() ? L"继续" : L"暂停",
                       ButtonStyle::Tonal, game.isPaused(), ctx, UIAction::TogglePause, 0, targets, 12.5f);
        drawPillButton(g, RectF(ax + 102.0f, 144.0f, 92.0f, 34.0f), L"单步",
                       ButtonStyle::Outlined, false, ctx, UIAction::AIStepOnce, 0, targets, 12.5f);

        drawText(g, L"得分", RectF(ax + 4.0f, 214.0f, aw, 18.0f), 12.5f, false, kInkTertiary);
        drawText(g, formatNumber(game.score()), RectF(ax + 4.0f, 234.0f, aw, 44.0f), 34.0f, true, kInkPrimary);

        Pen div(kBorderSubtle, 1.0f);
        g.DrawLine(&div, ax + 4.0f, 292.0f, ax + aw - 4.0f, 292.0f);

        drawKeyValue(g, ax + 4.0f, 308.0f, aw - 8.0f, L"最高", formatNumber(game.highScore()), kGoogleBlue);
        drawKeyValue(g, ax + 4.0f, 344.0f, aw - 8.0f, L"消行", formatNumber(game.linesCleared()));
        drawKeyValue(g, ax + 4.0f, 380.0f, aw - 8.0f, L"落块", formatNumber(game.piecesPlaced()));
        drawKeyValue(g, ax + 4.0f, 416.0f, aw - 8.0f, L"速率",
                     formatDouble(game.piecesPerSecond(), 1) + L" /s", kInkSecondary);
    }

    // ==================== RIGHT COLUMN (Symmetric Next Card ONLY!) ====================
    const RectF nextCard(594.0f, 70.0f, 178.0f, 124.0f);
    drawSurfaceCard(g, nextCard, 16.0f, true);
    drawText(g, L"下一个", RectF(610.0f, 82.0f, 146.0f, 18.0f), 12.5f, true, kInkTertiary);

    const RectF nextWell(610.0f, 108.0f, 146.0f, 70.0f);
    GraphicsPath np;
    addRoundedRectPath(np, nextWell, 10.0f);
    SolidBrush nw(kWellBg);
    g.FillPath(&nw, &np);
    drawMiniPiece(g, game.next().type, ctx.skinIndex, nextWell, 21.0f, 1.0f);

    // Overlays (Settings takes priority when open)
    if (ctx.settingsOpen) {
        return;  // Drawn uniformly at top level by drawFrame
    }
    if (game.isGameOver()) {
        drawGameOverOverlay(g, ctx, targets);
    } else if (game.isPaused()) {
        drawPauseOverlay(g, ctx, targets);
    }
}

void Renderer::drawSettingsModal(Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets) {
    SolidBrush scrim(Color(102, 32, 33, 36));
    g.FillRectangle(&scrim, 0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT);
    targets.clear();

    // Click outside dialog closes settings
    targets.push_back({RectF(0.0f, 0.0f, static_cast<float>(LOGICAL_WIDTH), static_cast<float>(LOGICAL_HEIGHT)),
                       UIAction::CloseSettings, 0});

    const RectF dialog(166.0f, 34.0f, 488.0f, 620.0f);
    targets.push_back({dialog, UIAction::None, 0});
    drawSurfaceCard(g, dialog, 24.0f, true);

    const float padX = 28.0f;
    const float ix = dialog.X + padX;
    const float iw = dialog.Width - padX * 2.0f;  // 432

    // Header
    drawText(g, L"设置", RectF(ix, dialog.Y + 16.0f, 200.0f, 32.0f), 20.0f, true, kInkPrimary);
    drawPillButton(g, RectF(dialog.X + dialog.Width - 58.0f, dialog.Y + 14.0f, 36.0f, 36.0f), L"✕",
                   ButtonStyle::Text, false, ctx, UIAction::CloseSettings, 0, targets, 15.0f);

    Pen div(kBorderSubtle, 1.0f);
    g.DrawLine(&div, dialog.X, dialog.Y + 58.0f, dialog.X + dialog.Width, dialog.Y + 58.0f);

    // Section 1: Audio Toggles (clean compact single row)
    drawText(g, L"声音", RectF(ix, dialog.Y + 70.0f, iw, 18.0f), 12.0f, true, kInkTertiary);

    const float audioY = dialog.Y + 96.0f;
    drawText(g, L"背景音乐", RectF(ix, audioY, 96.0f, 28.0f), 13.5f, false, kInkPrimary);
    drawToggleSwitch(g, ix + 188.0f, audioY + 14.0f, ctx.bgmEnabled, ctx, UIAction::ToggleBgm, targets);

    drawText(g, L"操作音效", RectF(ix + 236.0f, audioY, 96.0f, 28.0f), 13.5f, false, kInkPrimary);
    drawToggleSwitch(g, ix + iw, audioY + 14.0f, ctx.sfxEnabled, ctx, UIAction::ToggleSfx, targets);

    g.DrawLine(&div, ix, dialog.Y + 138.0f, ix + iw, dialog.Y + 138.0f);

    // Section 2: Block Material with LIVE 1:1 (30x30) Full-Scale Board Preview + Hover-to-Preview
    const float gap = 8.0f;
    const float itemW = (iw - gap * 2.0f) / 3.0f;
    const float itemH = 44.0f;
    const float gridY = dialog.Y + 324.0f;

    // Detect if user is hovering any skin option to preview it live before clicking
    int hoveredSkin = -1;
    for (int i = 0; i < static_cast<int>(SKINS.size()); ++i) {
        const RectF cellRect(ix + (i % 3) * (itemW + gap), gridY + (i / 3) * (itemH + gap), itemW, itemH);
        if (cellRect.Contains(ctx.mouseX, ctx.mouseY)) {
            hoveredSkin = i;
            break;
        }
    }
    const int previewSkin = (hoveredSkin >= 0) ? hoveredSkin : ctx.skinIndex;
    const bool isHoverPreview = (hoveredSkin >= 0 && hoveredSkin != ctx.skinIndex);

    drawText(g, L"方块材质", RectF(ix, dialog.Y + 150.0f, 120.0f, 20.0f), 12.0f, true, kInkTertiary);
    const std::wstring previewLabel = std::wstring(SKINS[previewSkin].displayName) +
                                      (isHoverPreview ? L" · 悬停预览" : L" · 当前使用");
    drawText(g, previewLabel, RectF(ix + 140.0f, dialog.Y + 150.0f, iw - 140.0f, 20.0f),
             12.0f, isHoverPreview, isHoverPreview ? kGoogleBlue : kInkSecondary,
             StringAlignmentFar, StringAlignmentCenter);

    // 1:1 Real-Scale (30x30px cells) 10x4 Mini-Board Showcase displaying all 7 tetromino colors
    constexpr float pCell = 30.0f;
    constexpr int pCols = 10;
    constexpr int pRows = 4;
    const float pBoardW = pCols * pCell;  // 300
    const float pBoardH = pRows * pCell;  // 120
    const float previewBoxY = dialog.Y + 178.0f;
    const RectF previewStage(ix, previewBoxY, iw, 134.0f);

    GraphicsPath stagePath;
    addRoundedRectPath(stagePath, previewStage, 12.0f);
    SolidBrush stageBg(kCanvasBg);
    Pen stageBorder(kBorderSubtle, 1.0f);
    g.FillPath(&stageBg, &stagePath);
    g.DrawPath(&stageBorder, &stagePath);

    const float bx = previewStage.X + (previewStage.Width - pBoardW) * 0.5f;
    const float by = previewStage.Y + (previewStage.Height - pBoardH) * 0.5f;

    GraphicsPath wellClip;
    addRoundedRectPath(wellClip, RectF(bx, by, pBoardW, pBoardH), 6.0f);
    SolidBrush wellFill(kWellBg);
    g.FillPath(&wellFill, &wellClip);

    {
        GraphicsState saved = g.Save();
        g.SetClip(&wellClip);

        Pen gridPen(kWellGrid, 1.0f);
        for (int c = 1; c < pCols; ++c) {
            g.DrawLine(&gridPen, bx + c * pCell, by, bx + c * pCell, by + pBoardH);
        }
        for (int r = 1; r < pRows; ++r) {
            g.DrawLine(&gridPen, bx, by + r * pCell, bx + pBoardW, by + r * pCell);
        }

        // Exact 7-tetromino showcase mosaic (0=empty, >0 = colorIndex+1)
        // Colors: Z=0(1), L=2(3), O=3(4), S=5(6), I=8(9), J=10(11), T=13(14)
        static constexpr int kShowcase[pRows][pCols] = {
            { 0,  0,  0,  6,  6,  0,  0,  0,  0,  0},  // S top
            { 1,  1,  6,  6,  0,  0, 14,  0,  3,  3},  // Z, S, T, L
            {11,  1,  1,  4,  4, 14, 14, 14,  0,  3},  // J, Z, O, T, L
            {11, 11, 11,  4,  4,  9,  9,  9,  9,  3},  // J, O, I, L
        };
        for (int r = 0; r < pRows; ++r) {
            for (int c = 0; c < pCols; ++c) {
                const int v = kShowcase[r][c];
                if (v > 0) {
                    drawSkinBlock(g, previewSkin, v - 1, bx + c * pCell, by + r * pCell, pCell);
                }
            }
        }
        g.Restore(saved);
    }
    Pen wellBorder(kBorderMedium, 1.0f);
    g.DrawPath(&wellBorder, &wellClip);

    // 3x3 Material Selector Grid
    for (int i = 0; i < static_cast<int>(SKINS.size()); ++i) {
        const int row = i / 3;
        const int col = i % 3;
        const RectF cellRect(ix + col * (itemW + gap), gridY + row * (itemH + gap), itemW, itemH);
        targets.push_back({cellRect, UIAction::SelectSkin, i});

        const bool selected = (ctx.skinIndex == i);
        const bool hovered = (hoveredSkin == i);

        GraphicsPath p;
        addRoundedRectPath(p, cellRect, 10.0f);
        SolidBrush bg(selected ? kGoogleBlueTint : (hovered ? kSurfaceTonal : kCanvasBg));
        Pen border(selected ? kGoogleBlue : (hovered ? kBorderMedium : kBorderSubtle),
                   selected ? 1.8f : 1.0f);
        g.FillPath(&bg, &p);
        g.DrawPath(&border, &p);

        const float tile = 18.0f;
        const float tx = cellRect.X + 12.0f;
        const float ty = cellRect.Y + (cellRect.Height - tile) * 0.5f;
        drawSkinBlock(g, i, 8, tx, ty, tile);
        drawSkinBlock(g, i, 2, tx + tile + 3.0f, ty, tile);

        drawText(g, SKINS[i].displayName,
                 RectF(tx + tile * 2.0f + 12.0f, cellRect.Y, cellRect.Width - (tile * 2.0f + 26.0f), cellRect.Height),
                 13.0f, selected, selected ? kGoogleBlueDark : kInkPrimary,
                 StringAlignmentNear, StringAlignmentCenter);
    }

    g.DrawLine(&div, ix, dialog.Y + 486.0f, ix + iw, dialog.Y + 486.0f);

    // Section 3: AI Weights
    drawText(g, L"AI 权重参数", RectF(ix, dialog.Y + 498.0f, iw, 18.0f), 12.0f, true, kInkTertiary);
    drawSegmentedControl(g, RectF(ix, dialog.Y + 522.0f, iw, 34.0f),
                         {L"474W 稳定版 (Tetris.c)", L"CMA-ES 100代 (final.cpp)"},
                         static_cast<int>(ctx.aiPreset),
                         ctx, UIAction::SetAIPreset, {0, 1}, targets, 12.5f);

    // Done button
    drawPillButton(g, RectF(dialog.X + dialog.Width - padX - 96.0f, dialog.Y + 570.0f, 96.0f, 34.0f), L"完成",
                   ButtonStyle::Filled, false, ctx, UIAction::CloseSettings, 0, targets, 13.5f);
}

void Renderer::drawPauseOverlay(Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets) {
    if (ctx.game && ctx.game->mode() == GameMode::AI) {
        const RectF modal(278.0f, 286.0f, 264.0f, 160.0f);
        drawSurfaceCard(g, modal, 20.0f, true);
        drawText(g, L"AI 已暂停", RectF(294.0f, 304.0f, 232.0f, 28.0f),
                 18.5f, true, kInkPrimary, StringAlignmentCenter, StringAlignmentCenter);
        drawPillButton(g, RectF(316.0f, 346.0f, 188.0f, 38.0f), L"继续",
                       ButtonStyle::Filled, false, ctx, UIAction::TogglePause, 0, targets, 14.0f);
        drawPillButton(g, RectF(316.0f, 392.0f, 188.0f, 34.0f), L"单步执行",
                       ButtonStyle::Text, true, ctx, UIAction::AIStepOnce, 0, targets, 13.5f);
        return;
    }

    SolidBrush scrim(Color(96, 32, 33, 36));
    g.FillRectangle(&scrim, 0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT);
    targets.clear();

    const RectF dialog(250.0f, 204.0f, 320.0f, 268.0f);
    drawSurfaceCard(g, dialog, 24.0f, true);

    drawText(g, L"已暂停", RectF(274.0f, 228.0f, 272.0f, 34.0f),
             23.0f, true, kInkPrimary, StringAlignmentCenter, StringAlignmentCenter);

    drawPillButton(g, RectF(294.0f, 282.0f, 232.0f, 42.0f), L"继续游戏",
                   ButtonStyle::Filled, false, ctx, UIAction::TogglePause, 0, targets, 14.5f);
    drawPillButton(g, RectF(294.0f, 336.0f, 232.0f, 40.0f), L"重新开始",
                   ButtonStyle::Tonal, false, ctx, UIAction::RestartGame, 0, targets, 14.0f);
    drawPillButton(g, RectF(294.0f, 388.0f, 232.0f, 38.0f), L"返回主菜单",
                   ButtonStyle::Text, false, ctx, UIAction::BackToMenu, 0, targets, 14.0f);
}

void Renderer::drawGameOverOverlay(Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets) {
    SolidBrush scrim(Color(108, 32, 33, 36));
    g.FillRectangle(&scrim, 0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT);
    targets.clear();

    const GameState& game = *ctx.game;
    const RectF dialog(220.0f, 150.0f, 380.0f, 386.0f);
    drawSurfaceCard(g, dialog, 24.0f, true);

    drawText(g, L"游戏结束", RectF(244.0f, 174.0f, 332.0f, 34.0f),
             24.0f, true, kInkPrimary, StringAlignmentCenter, StringAlignmentCenter);

    if (game.isNewRecord() && game.score() > 0) {
        const RectF pill(344.0f, 214.0f, 132.0f, 26.0f);
        GraphicsPath pp;
        addRoundedRectPath(pp, pill, 13.0f);
        SolidBrush pb(kGoogleYellowTint);
        g.FillPath(&pb, &pp);
        drawText(g, L"新纪录达成", pill, 12.5f, true, kGoogleAmberText,
                 StringAlignmentCenter, StringAlignmentCenter);
    }

    const RectF box(248.0f, 254.0f, 324.0f, 94.0f);
    GraphicsPath bp;
    addRoundedRectPath(bp, box, 14.0f);
    SolidBrush bb(kCanvasBg);
    g.FillPath(&bb, &bp);

    drawText(g, formatNumber(game.score()), RectF(248.0f, 262.0f, 324.0f, 44.0f),
             34.0f, true, kGoogleBlue, StringAlignmentCenter, StringAlignmentCenter);
    drawText(g, L"消行 " + std::to_wstring(game.linesCleared()) + L"   ·   落块 " +
                    std::to_wstring(game.piecesPlaced()) + L"   ·   最高 " + formatNumber(game.highScore()),
             RectF(248.0f, 310.0f, 324.0f, 26.0f), 12.5f, false, kInkSecondary,
             StringAlignmentCenter, StringAlignmentCenter);

    drawPillButton(g, RectF(268.0f, 368.0f, 284.0f, 44.0f), L"再来一局",
                   ButtonStyle::Filled, false, ctx, UIAction::RestartGame, 0, targets, 15.0f);
    drawPillButton(g, RectF(268.0f, 422.0f, 284.0f, 40.0f), L"查看排行榜",
                   ButtonStyle::Tonal, true, ctx, UIAction::OpenLeaderboard, 0, targets, 14.0f);
    drawPillButton(g, RectF(268.0f, 472.0f, 284.0f, 38.0f), L"返回主菜单",
                   ButtonStyle::Text, false, ctx, UIAction::BackToMenu, 0, targets, 14.0f);
}

void Renderer::drawLeaderboardScreen(Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets) {
    SolidBrush bg(kCanvasBg);
    g.FillRectangle(&bg, 0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT);

    SolidBrush headerBg(kSurfaceWhite);
    g.FillRectangle(&headerBg, 0, 0, LOGICAL_WIDTH, 54);
    Pen headerLine(kBorderSubtle, 1.0f);
    g.DrawLine(&headerLine, 0.0f, 54.0f, static_cast<float>(LOGICAL_WIDTH), 54.0f);

    drawPillButton(g, RectF(14.0f, 10.0f, 74.0f, 34.0f), L"← 返回",
                   ButtonStyle::Text, false, ctx, UIAction::BackToMenu, 0, targets, 13.5f);
    drawText(g, L"排行榜", RectF(102.0f, 0.0f, 140.0f, 54.0f), 17.5f, true, kInkPrimary);

    const int segIdx = (ctx.leaderboardFilter == -1) ? 0 : (ctx.leaderboardFilter == 0 ? 1 : 2);
    drawSegmentedControl(g, RectF(290.0f, 10.0f, 240.0f, 34.0f),
                         {L"全部", L"玩家", L"AI 演示"}, segIdx,
                         ctx, UIAction::LeaderboardFilter, {-1, 0, 1}, targets, 13.0f);

    drawPillButton(g, RectF(718.0f, 10.0f, 84.0f, 34.0f), L"清空记录",
                   ButtonStyle::DangerText, false, ctx, UIAction::ClearLeaderboard, 0, targets, 13.0f);

    const RectF card(48.0f, 78.0f, 724.0f, 578.0f);
    drawSurfaceCard(g, card, 16.0f, true);

    const float tx = card.X + 26.0f;
    const float tw = card.Width - 52.0f;
    const float hy = card.Y + 18.0f;

    drawText(g, L"排名", RectF(tx, hy, 56.0f, 28.0f), 12.5f, true, kInkTertiary);
    drawText(g, L"模式", RectF(tx + 68.0f, hy, 92.0f, 28.0f), 12.5f, true, kInkTertiary);
    drawText(g, L"得分", RectF(tx + 172.0f, hy, 136.0f, 28.0f), 12.5f, true, kInkTertiary);
    drawText(g, L"消行", RectF(tx + 320.0f, hy, 76.0f, 28.0f), 12.5f, true, kInkTertiary);
    drawText(g, L"落块", RectF(tx + 406.0f, hy, 76.0f, 28.0f), 12.5f, true, kInkTertiary);
    drawText(g, L"时间", RectF(tx + 492.0f, hy, 180.0f, 28.0f), 12.5f, true, kInkTertiary,
             StringAlignmentFar, StringAlignmentCenter);

    Pen div(kBorderSubtle, 1.0f);
    g.DrawLine(&div, card.X, card.Y + 54.0f, card.X + card.Width, card.Y + 54.0f);

    const auto list = ctx.storage ? ctx.storage->records(ctx.leaderboardFilter) : std::vector<ScoreRecord>{};
    if (list.empty()) {
        drawText(g, L"暂无游戏记录", RectF(card.X, card.Y + 236.0f, card.Width, 34.0f),
                 16.5f, true, kInkSecondary, StringAlignmentCenter, StringAlignmentCenter);
        return;
    }

    constexpr int kVisibleRows = 10;
    const int maxScroll = std::max(0, static_cast<int>(list.size()) - kVisibleRows);
    const int startIdx = std::clamp(ctx.leaderboardScroll, 0, maxScroll);
    const int endIdx = std::min(static_cast<int>(list.size()), startIdx + kVisibleRows);

    for (int idx = startIdx; idx < endIdx; ++idx) {
        const int vis = idx - startIdx;
        const float ry = card.Y + 62.0f + vis * 48.0f;

        if (vis > 0) {
            g.DrawLine(&div, tx, ry, tx + tw, ry);
        }

        const auto& rec = list[idx];
        wchar_t rankBuf[16];
        std::swprintf(rankBuf, 16, L"%d", idx + 1);

        if (idx < 3) {
            Color bgC = (idx == 0) ? kGoogleYellowTint : (idx == 1 ? kSurfaceTonal : Color(255, 253, 238, 228));
            Color fgC = (idx == 0) ? kGoogleAmberText : (idx == 1 ? kInkSecondary : Color(255, 166, 92, 36));
            SolidBrush rb(bgC);
            g.FillEllipse(&rb, tx + 2.0f, ry + 11.0f, 26.0f, 26.0f);
            drawText(g, rankBuf, RectF(tx + 2.0f, ry + 11.0f, 26.0f, 26.0f), 12.5f, true, fgC,
                     StringAlignmentCenter, StringAlignmentCenter);
        } else {
            drawText(g, rankBuf, RectF(tx + 2.0f, ry, 28.0f, 48.0f), 13.5f, false, kInkTertiary,
                     StringAlignmentCenter, StringAlignmentCenter);
        }

        const bool recAI = (rec.mode == GameMode::AI);
        const RectF chip(tx + 68.0f, ry + 12.0f, 66.0f, 24.0f);
        GraphicsPath cp;
        addRoundedRectPath(cp, chip, 12.0f);
        SolidBrush cb(recAI ? kGoogleBlueTint : kGoogleGreenTint);
        g.FillPath(&cb, &cp);
        drawText(g, recAI ? L"AI 演示" : L"玩家", chip, 11.5f, true,
                 recAI ? kGoogleBlueDark : kGoogleGreen,
                 StringAlignmentCenter, StringAlignmentCenter);

        drawText(g, formatNumber(rec.score), RectF(tx + 172.0f, ry, 136.0f, 48.0f), 15.5f, true, kInkPrimary);
        drawText(g, std::to_wstring(rec.lines), RectF(tx + 320.0f, ry, 76.0f, 48.0f), 13.5f, false, kInkSecondary);
        drawText(g, std::to_wstring(rec.pieces), RectF(tx + 406.0f, ry, 76.0f, 48.0f), 13.5f, false, kInkSecondary);
        drawText(g, formatTimestamp(rec.timestamp), RectF(tx + 492.0f, ry, 180.0f, 48.0f),
                 12.5f, false, kInkTertiary, StringAlignmentFar, StringAlignmentCenter);
    }

    if (maxScroll > 0) {
        drawText(g, L"滚轮查看更多 (" + std::to_wstring(startIdx + 1) + L"–" +
                        std::to_wstring(endIdx) + L" / " + std::to_wstring(list.size()) + L")",
                 RectF(card.X, card.Y + card.Height - 32.0f, card.Width, 22.0f),
                 11.5f, false, kInkTertiary, StringAlignmentCenter, StringAlignmentCenter);
    }
}

void Renderer::drawRulesScreen(Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets) {
    SolidBrush bg(kCanvasBg);
    g.FillRectangle(&bg, 0, 0, LOGICAL_WIDTH, LOGICAL_HEIGHT);

    SolidBrush headerBg(kSurfaceWhite);
    g.FillRectangle(&headerBg, 0, 0, LOGICAL_WIDTH, 54);
    Pen headerLine(kBorderSubtle, 1.0f);
    g.DrawLine(&headerLine, 0.0f, 54.0f, static_cast<float>(LOGICAL_WIDTH), 54.0f);

    drawPillButton(g, RectF(14.0f, 10.0f, 74.0f, 34.0f), L"← 返回",
                   ButtonStyle::Text, false, ctx, UIAction::BackToMenu, 0, targets, 13.5f);
    drawText(g, L"游戏规则与说明", RectF(102.0f, 0.0f, 240.0f, 54.0f), 17.5f, true, kInkPrimary);

    // Left Card: Controls
    const RectF leftCard(48.0f, 80.0f, 352.0f, 574.0f);
    drawSurfaceCard(g, leftCard, 16.0f, true);
    drawText(g, L"操控方式", RectF(74.0f, 102.0f, 300.0f, 26.0f), 16.0f, true, kInkPrimary);

    static const std::pair<const wchar_t*, const wchar_t*> kControls[] = {
        {L"A / D  或  ← / →", L"左右移动"},
        {L"W / ↑ / X",         L"顺时针旋转"},
        {L"Z",                 L"逆时针旋转"},
        {L"S  或  ↓",          L"加速软降"},
        {L"Space",             L"一键硬降"},
        {L"C  或  Shift",      L"暂存与交换"},
        {L"P",                 L"暂停 / 继续"},
        {L"R",                 L"重新开始"},
        {L"Esc",               L"返回主菜单"},
    };
    Pen div(kBorderSubtle, 1.0f);
    float cy = 144.0f;
    for (int i = 0; i < 9; ++i) {
        if (i > 0) {
            g.DrawLine(&div, 74.0f, cy - 6.0f, 374.0f, cy - 6.0f);
        }
        drawText(g, kControls[i].first, RectF(74.0f, cy, 160.0f, 42.0f), 13.0f, true, kInkPrimary);
        drawText(g, kControls[i].second, RectF(234.0f, cy, 140.0f, 42.0f), 12.5f, false, kInkSecondary,
                 StringAlignmentFar, StringAlignmentCenter);
        cy += 54.0f;
    }

    // Right Top Card: Scoring
    const RectF rtCard(420.0f, 80.0f, 352.0f, 246.0f);
    drawSurfaceCard(g, rtCard, 16.0f, true);
    drawText(g, L"消行得分与升级", RectF(446.0f, 102.0f, 300.0f, 26.0f), 16.0f, true, kInkPrimary);

    drawKeyValue(g, 446.0f, 144.0f, 300.0f, L"单行消除", L"+100 分");
    drawKeyValue(g, 446.0f, 176.0f, 300.0f, L"双行消除", L"+300 分");
    drawKeyValue(g, 446.0f, 208.0f, 300.0f, L"三行消除", L"+500 分", kGoogleBlue);
    drawKeyValue(g, 446.0f, 240.0f, 300.0f, L"四行消除", L"+800 分", kGoogleAmberText);
    drawText(g, L"每消除 10 行提升 1 级，下落速度逐步加快。",
             RectF(446.0f, 282.0f, 300.0f, 26.0f), 12.0f, false, kInkTertiary);

    // Right Bottom Card: AI & Customization
    const RectF rbCard(420.0f, 346.0f, 352.0f, 308.0f);
    drawSurfaceCard(g, rbCard, 16.0f, true);
    drawText(g, L"AI 与个性化", RectF(446.0f, 368.0f, 300.0f, 26.0f), 16.0f, true, kInkPrimary);

    const std::wstring desc =
        L"• 保留原版 Pierre Dellacherie 六特征启发式算法与两套 CMA-ES 训练权重。\n\n"
        L"• AI 模式支持 4 档速度调节、随时暂停以及单步落块观察。\n\n"
        L"• 点击「设置」可切换 9 款方块材质、调整音频开关与切换 AI 权重参数。";
    drawText(g, desc, RectF(446.0f, 408.0f, 300.0f, 224.0f), 13.0f, false, kInkSecondary,
             StringAlignmentNear, StringAlignmentNear);
}

void Renderer::drawFrame(Graphics& g, const RenderContext& ctx, std::vector<HitTarget>& targets) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);

    targets.clear();
    switch (ctx.screen) {
        case AppScreen::Menu:
            drawMenuScreen(g, ctx, targets);
            break;
        case AppScreen::Playing:
            drawPlayingScreen(g, ctx, targets);
            break;
        case AppScreen::Leaderboard:
            drawLeaderboardScreen(g, ctx, targets);
            break;
        case AppScreen::Rules:
            drawRulesScreen(g, ctx, targets);
            break;
    }

    if (ctx.settingsOpen) {
        drawSettingsModal(g, ctx, targets);
    }
}

void Renderer::renderToDC(HDC targetDC, int clientW, int clientH, float dpiScale,
                          const RenderContext& ctx, std::vector<HitTarget>& outTargets) {
    if (!initialized_ || clientW <= 0 || clientH <= 0) return;
    ensureBackbuffer(targetDC, clientW, clientH);

    Graphics g(memDC_);
    g.ScaleTransform(dpiScale, dpiScale);
    drawFrame(g, ctx, outTargets);

    BitBlt(targetDC, 0, 0, clientW, clientH, memDC_, 0, 0, SRCCOPY);
}

bool Renderer::renderToPng(const std::filesystem::path& outPath, const RenderContext& ctx) {
    if (!initialized_) return false;
    Bitmap bmp(LOGICAL_WIDTH, LOGICAL_HEIGHT, PixelFormat32bppPARGB);
    Graphics g(&bmp);
    std::vector<HitTarget> dummy;
    drawFrame(g, ctx, dummy);

    CLSID pngClsid{};
    if (!getPngEncoderClsid(&pngClsid)) return false;
    std::error_code ec;
    std::filesystem::create_directories(outPath.parent_path(), ec);
    return bmp.Save(outPath.c_str(), &pngClsid, nullptr) == Ok;
}

}  // namespace tetris
