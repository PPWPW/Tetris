#pragma once

#include <array>
#include <cstdint>

namespace tetris {

constexpr int BOARD_WIDTH = 10;
constexpr int BOARD_HEIGHT = 20;
constexpr int AI_OVERFLOW_ROWS = 4;  // Rows 0..3 match Tetris.c check()

constexpr std::array<int, 5> LINE_SCORES = {0, 100, 300, 500, 800};

enum class PieceType : int {
    I = 0,
    J = 1,
    L = 2,
    O = 3,
    S = 4,
    T = 5,
    Z = 6,
    Count = 7
};

struct TetrominoDef {
    char symbol;
    int colorIndex;  // Canonical slot in 8x3 Techmino block skin sheet
    int shape[4][4][4];
    int width[4];
    int height[4];
};

// Exact tetromino matrices and bounding boxes from original Tetris.c / final.cpp
inline constexpr std::array<TetrominoDef, 7> TETROMINO_DEFS = {{
    // I (Cyan -> slot 8)
    {
        'I', 8,
        {
            {{1, 1, 1, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}},
            {{1, 1, 1, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}},
        },
        {4, 1, 4, 1},
        {1, 4, 1, 4},
    },
    // J (Blue -> slot 10)
    {
        'J', 10,
        {
            {{1, 0, 0, 0}, {1, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 1, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 1, 1, 0}, {0, 0, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{0, 1, 0, 0}, {0, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}},
        },
        {3, 2, 3, 2},
        {2, 3, 2, 3},
    },
    // L (Orange -> slot 2)
    {
        'L', 2,
        {
            {{0, 0, 1, 0}, {1, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}},
            {{1, 1, 1, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 1, 0, 0}, {0, 1, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}},
        },
        {3, 2, 3, 2},
        {2, 3, 2, 3},
    },
    // O (Yellow -> slot 3)
    {
        'O', 3,
        {
            {{1, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
        },
        {2, 2, 2, 2},
        {2, 2, 2, 2},
    },
    // S (Green -> slot 5)
    {
        'S', 5,
        {
            {{0, 1, 1, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}},
            {{0, 1, 1, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}},
        },
        {3, 2, 3, 2},
        {2, 3, 2, 3},
    },
    // T (Purple -> slot 13)
    {
        'T', 13,
        {
            {{0, 1, 0, 0}, {1, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 0, 0, 0}, {1, 1, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 1, 1, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{0, 1, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}},
        },
        {3, 2, 3, 2},
        {2, 3, 2, 3},
    },
    // Z (Red -> slot 0)
    {
        'Z', 0,
        {
            {{1, 1, 0, 0}, {0, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{0, 1, 0, 0}, {1, 1, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}},
            {{1, 1, 0, 0}, {0, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {{0, 1, 0, 0}, {1, 1, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}},
        },
        {3, 2, 3, 2},
        {2, 3, 2, 3},
    },
}};

inline const TetrominoDef& getTetrominoDef(PieceType type) {
    return TETROMINO_DEFS[static_cast<int>(type)];
}

inline PieceType charToPieceType(char c) {
    switch (c) {
        case 'I': return PieceType::I;
        case 'J': return PieceType::J;
        case 'L': return PieceType::L;
        case 'O': return PieceType::O;
        case 'S': return PieceType::S;
        case 'T': return PieceType::T;
        case 'Z': return PieceType::Z;
        default:  return PieceType::I;
    }
}

struct ActivePiece {
    PieceType type = PieceType::I;
    int angle = 0;
    int x = 3;
    int y = 0;
    int colorIndex = 8;
};

struct Board {
    std::array<std::array<int, BOARD_WIDTH>, BOARD_HEIGHT> cells{};

    void clear() {
        for (auto& row : cells) {
            row.fill(0);
        }
    }
};

enum class GameMode : int {
    Human = 0,
    AI = 1
};

enum class AppScreen : int {
    Menu = 0,
    Playing = 1,
    Leaderboard = 2,
    Rules = 3
};

enum class AISpeed : int {
    Slow = 0,
    Normal = 1,
    Fast = 2,
    Turbo = 3,
    Count = 4
};

enum class AIWeightPreset : int {
    Stable474W = 0,  // Tetris/Tetris.c & oj.c final trained weights (474w, high stability)
    Cmaes100 = 1,    // UITetris/final.cpp CMA-ES 100-gen weights
    Count = 2
};

struct SkinInfo {
    const wchar_t* id;
    const wchar_t* displayName;
    const wchar_t* filename;
};

inline constexpr std::array<SkinInfo, 9> SKINS = {{
    {L"bright",    L"亮彩", L"bright.png"},
    {L"glass",     L"冰晶", L"glass.png"},
    {L"jelly",     L"果冻", L"jelly.png"},
    {L"plastic",   L"质感", L"plastic.png"},
    {L"toy",       L"积木", L"toy.png"},
    {L"yinyang",   L"太极", L"yinyang.png"},
    {L"pure",      L"纯色", L"pure.png"},
    {L"contrast",  L"撞色", L"contrast.png"},
    {L"cardboard", L"纸板", L"cardboard.png"},
}};

}  // namespace tetris
