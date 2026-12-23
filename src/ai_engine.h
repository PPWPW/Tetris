#pragma once

#include "types.h"

#include <array>

namespace tetris {

struct AIWeightConfig {
    const wchar_t* name;
    const wchar_t* subtitle;
    std::array<double, 6> weights;
};

struct AIPlan {
    int angle = 0;
    int x = 0;
    int y = 0;
    double value = -10000000.0;
    bool valid = false;
    bool safeOverflow = true;

    // Telemetry breakdown of the chosen move (exact 6 heuristic features)
    int landingHeight = 0;
    int erosion = 0;
    int rowTransitions = 0;
    int colTransitions = 0;
    int holes = 0;
    int wells = 0;
    int clearedLines = 0;
};

class AIEngine {
public:
    using Grid = std::array<std::array<int, BOARD_WIDTH>, BOARD_HEIGHT>;

    explicit AIEngine(AIWeightPreset preset = AIWeightPreset::Stable474W);

    void setPreset(AIWeightPreset preset);
    AIWeightPreset preset() const { return preset_; }
    const AIWeightConfig& config() const;
    static const AIWeightConfig& configFor(AIWeightPreset preset);

    // Evaluates all (angle, x) drop placements on the given board using the exact
    // Dellacherie + CMA-ES 6-feature heuristic from Tetris.c / final.cpp.
    // When strictOverflow == true, behaves identically to Tetris.c (for benchmark verification).
    // When strictOverflow == false, prefers safe moves (rows 0..3 empty) and falls back
    // to the best non-colliding placement if every move touches rows 0..3.
    AIPlan findBestPlan(const Board& board, PieceType type, bool strictOverflow = false) const;

    // Raw binary grid overload (used by unit tests / OJ verification)
    AIPlan findBestPlan(const Grid& grid, PieceType type, bool strictOverflow = false) const;

    // Helper operations (exposed for deterministic simulation tests)
    static bool canPlace(const Grid& grid, PieceType type, int angle, int x, int y);
    static void placeOnGrid(Grid& grid, PieceType type, int angle, int x, int y);
    static int eliminateRows(Grid& grid);
    static bool checkOverflow(const Grid& grid, int topRows = AI_OVERFLOW_ROWS);

private:
    static bool isRowFull(const Grid& grid, int row);
    static bool isRowOccupied(const Grid& grid, int row);
    static int calcErosion(const Grid& before, const Grid& afterPlace);
    static int calcRowTransitions(const Grid& grid);
    static int calcColTransitions(const Grid& grid);
    static int calcHoles(const Grid& grid);
    static int calcWells(const Grid& grid);

    AIWeightPreset preset_ = AIWeightPreset::Stable474W;
};

}  // namespace tetris
