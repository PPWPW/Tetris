#include "ai_engine.h"

namespace tetris {

namespace {

// Preserved verbatim from user's original Tetris/Tetris.c & UITetris/final.cpp
constexpr std::array<AIWeightConfig, 2> kWeightConfigs = {{
    {
        L"474W 稳定版",
        L"Tetris.c 最终参数",
        {-1.916171, 0.08339, -1.248728, -6.663971, -1.153079, -1.732872},
    },
    {
        L"CMA-ES 100代",
        L"final.cpp 参数",
        {-1.600106, 0.188183, -0.998474, -3.515813, -2.263374, -1.462610},
    },
}};

constexpr double kOverflowPenalty = -10000000.0;

}  // namespace

AIEngine::AIEngine(AIWeightPreset preset) : preset_(preset) {}

void AIEngine::setPreset(AIWeightPreset preset) {
    preset_ = preset;
}

const AIWeightConfig& AIEngine::config() const {
    return configFor(preset_);
}

const AIWeightConfig& AIEngine::configFor(AIWeightPreset preset) {
    int idx = static_cast<int>(preset);
    if (idx < 0 || idx >= static_cast<int>(kWeightConfigs.size())) {
        idx = 0;
    }
    return kWeightConfigs[idx];
}

bool AIEngine::isRowFull(const Grid& grid, int row) {
    for (int col = 0; col < BOARD_WIDTH; ++col) {
        if (grid[row][col] == 0) {
            return false;
        }
    }
    return true;
}

bool AIEngine::isRowOccupied(const Grid& grid, int row) {
    for (int col = 0; col < BOARD_WIDTH; ++col) {
        if (grid[row][col] != 0) {
            return true;
        }
    }
    return false;
}

bool AIEngine::canPlace(const Grid& grid, PieceType type, int angle, int x, int y) {
    const auto& def = getTetrominoDef(type);
    const int w = def.width[angle];
    const int h = def.height[angle];
    if (x < 0 || x + w > BOARD_WIDTH || y < 0 || y + h > BOARD_HEIGHT) {
        return false;
    }
    for (int dy = 0; dy < h; ++dy) {
        for (int dx = 0; dx < w; ++dx) {
            if (def.shape[angle][dy][dx] == 1 && grid[y + dy][x + dx] != 0) {
                return false;
            }
        }
    }
    return true;
}

void AIEngine::placeOnGrid(Grid& grid, PieceType type, int angle, int x, int y) {
    const auto& def = getTetrominoDef(type);
    const int w = def.width[angle];
    const int h = def.height[angle];
    for (int dy = 0; dy < h; ++dy) {
        for (int dx = 0; dx < w; ++dx) {
            if (def.shape[angle][dy][dx] == 1) {
                grid[y + dy][x + dx] = 1;
            }
        }
    }
}

int AIEngine::eliminateRows(Grid& grid) {
    int cleared = 0;
    for (int row = BOARD_HEIGHT - 1; row >= 0; --row) {
        if (isRowFull(grid, row)) {
            for (int r = row; r > 0; --r) {
                grid[r] = grid[r - 1];
            }
            grid[0].fill(0);
            ++cleared;
            ++row;  // Re-check the shifted row
        }
    }
    return cleared;
}

bool AIEngine::checkOverflow(const Grid& grid, int topRows) {
    for (int row = 0; row < topRows; ++row) {
        if (isRowOccupied(grid, row)) {
            return true;
        }
    }
    return false;
}

// Exact port of geterosionnumber(): lines_cleared * piece_cells_in_cleared_rows
int AIEngine::calcErosion(const Grid& before, const Grid& afterPlace) {
    int lines = 0;
    int cubes = 0;
    for (int row = 0; row < BOARD_HEIGHT; ++row) {
        if (isRowFull(afterPlace, row)) {
            ++lines;
            for (int col = 0; col < BOARD_WIDTH; ++col) {
                if (before[row][col] != afterPlace[row][col]) {
                    ++cubes;
                }
            }
        }
    }
    return lines * cubes;
}

// Exact port of getrowtransitions()
int AIEngine::calcRowTransitions(const Grid& grid) {
    int times = 0;
    for (int row = 0; row < BOARD_HEIGHT; ++row) {
        if (!isRowOccupied(grid, row)) {
            times += 2;
            continue;
        }
        int prev = 1;
        for (int col = 0; col < BOARD_WIDTH; ++col) {
            if (prev != grid[row][col]) {
                ++times;
            }
            prev = grid[row][col];
        }
        if (prev != 1) {
            ++times;
        }
    }
    return times;
}

// Exact port of getcoltransitions()
int AIEngine::calcColTransitions(const Grid& grid) {
    int times = 0;
    for (int col = 0; col < BOARD_WIDTH; ++col) {
        int prev = 1;
        for (int row = 0; row < BOARD_HEIGHT; ++row) {
            if (prev != grid[row][col]) {
                ++times;
            }
            prev = grid[row][col];
        }
        if (prev != 1) {
            ++times;
        }
    }
    return times;
}

// Exact port of getholes()
int AIEngine::calcHoles(const Grid& grid) {
    int holes = 0;
    for (int col = 0; col < BOARD_WIDTH; ++col) {
        bool seenBlock = false;
        for (int row = 0; row < BOARD_HEIGHT; ++row) {
            if (grid[row][col] == 1) {
                seenBlock = true;
            } else if (seenBlock) {
                ++holes;
            }
        }
    }
    return holes;
}

// Exact port of getwells()
int AIEngine::calcWells(const Grid& grid) {
    int wells = 0;
    for (int row = 0; row < BOARD_HEIGHT; ++row) {
        for (int col = 0; col < BOARD_WIDTH; ++col) {
            const int center = grid[row][col];
            const int left = (col == 0) ? 1 : grid[row][col - 1];
            const int right = (col == BOARD_WIDTH - 1) ? 1 : grid[row][col + 1];
            if (left && right && !center) {
                for (int r = row; r < BOARD_HEIGHT; ++r) {
                    if (grid[r][col] == 0) {
                        ++wells;
                    } else {
                        break;
                    }
                }
            }
        }
    }
    return wells;
}

AIPlan AIEngine::findBestPlan(const Board& board, PieceType type, bool strictOverflow) const {
    Grid grid{};
    for (int row = 0; row < BOARD_HEIGHT; ++row) {
        for (int col = 0; col < BOARD_WIDTH; ++col) {
            grid[row][col] = (board.cells[row][col] != 0) ? 1 : 0;
        }
    }
    return findBestPlan(grid, type, strictOverflow);
}

AIPlan AIEngine::findBestPlan(const Grid& grid, PieceType type, bool strictOverflow) const {
    const auto& def = getTetrominoDef(type);
    const auto& w = config().weights;

    AIPlan bestSafe{};
    bestSafe.value = kOverflowPenalty;
    bestSafe.valid = false;
    bestSafe.safeOverflow = true;

    AIPlan bestEmergency{};
    bestEmergency.value = -1e18;
    bestEmergency.valid = false;
    bestEmergency.safeOverflow = false;

    for (int angle = 0; angle < 4; ++angle) {
        const int maxX = BOARD_WIDTH - def.width[angle];
        const int maxY = BOARD_HEIGHT - def.height[angle];

        for (int x = 0; x <= maxX; ++x) {
            // Drop from y = 0 downward until collision (matches original Tetris.c)
            int landingY = -1;
            for (int y = 0; y <= maxY; ++y) {
                if (!canPlace(grid, type, angle, x, y)) {
                    break;
                }
                landingY = y;
            }
            if (landingY < 0) {
                continue;  // Column blocked at row 0; skip safely (fixes old buffer[-1] OOB!)
            }

            Grid buffer = grid;
            placeOnGrid(buffer, type, angle, x, landingY);

            const int erosion = calcErosion(grid, buffer);
            const int cleared = eliminateRows(buffer);
            const int landingHeight = (BOARD_HEIGHT - landingY) - cleared;
            const bool overflow = checkOverflow(buffer, AI_OVERFLOW_ROWS);

            if (overflow) {
                if (!strictOverflow) {
                    const int rowTrans = calcRowTransitions(buffer);
                    const int colTrans = calcColTransitions(buffer);
                    const int holes = calcHoles(buffer);
                    const int wells = calcWells(buffer);
                    const double val =
                        w[0] * landingHeight +
                        w[1] * erosion +
                        w[2] * rowTrans +
                        w[3] * colTrans +
                        w[4] * holes +
                        w[5] * wells;
                    if (!bestEmergency.valid || val > bestEmergency.value) {
                        bestEmergency.angle = angle;
                        bestEmergency.x = x;
                        bestEmergency.y = landingY;
                        bestEmergency.value = val;
                        bestEmergency.valid = true;
                        bestEmergency.safeOverflow = false;
                        bestEmergency.landingHeight = landingHeight;
                        bestEmergency.erosion = erosion;
                        bestEmergency.rowTransitions = rowTrans;
                        bestEmergency.colTransitions = colTrans;
                        bestEmergency.holes = holes;
                        bestEmergency.wells = wells;
                        bestEmergency.clearedLines = cleared;
                    }
                }
                continue;
            }

            const int rowTrans = calcRowTransitions(buffer);
            const int colTrans = calcColTransitions(buffer);
            const int holes = calcHoles(buffer);
            const int wells = calcWells(buffer);
            const double val =
                w[0] * landingHeight +
                w[1] * erosion +
                w[2] * rowTrans +
                w[3] * colTrans +
                w[4] * holes +
                w[5] * wells;

            if (val > bestSafe.value) {
                bestSafe.angle = angle;
                bestSafe.x = x;
                bestSafe.y = landingY;
                bestSafe.value = val;
                bestSafe.valid = true;
                bestSafe.safeOverflow = true;
                bestSafe.landingHeight = landingHeight;
                bestSafe.erosion = erosion;
                bestSafe.rowTransitions = rowTrans;
                bestSafe.colTransitions = colTrans;
                bestSafe.holes = holes;
                bestSafe.wells = wells;
                bestSafe.clearedLines = cleared;
            }
        }
    }

    if (bestSafe.valid) {
        return bestSafe;
    }
    if (!strictOverflow && bestEmergency.valid) {
        return bestEmergency;
    }
    return bestSafe;
}

}  // namespace tetris
