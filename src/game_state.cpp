#include "game_state.h"

#include <algorithm>
#include <cmath>

namespace tetris {

namespace {

constexpr double kLockDelaySeconds = 0.38;
constexpr int kMaxLockResets = 8;
constexpr double kToastDuration = 1.15;
constexpr double kLockFlashDuration = 0.16;

constexpr std::array<std::pair<int, int>, 8> kWallKicks = {{
    {0, 0}, {-1, 0}, {1, 0}, {-2, 0}, {2, 0}, {0, -1}, {-1, -1}, {1, -1}
}};

}  // namespace

GameState::GameState()
    : rng_(std::random_device{}()) {}

void GameState::refillBag() {
    bag_ = {
        PieceType::I, PieceType::J, PieceType::L, PieceType::O,
        PieceType::S, PieceType::T, PieceType::Z
    };
    std::shuffle(bag_.begin(), bag_.end(), rng_);
}

PieceType GameState::nextRandomPiece() {
    if (mode_ == GameMode::AI) {
        // Uniform distribution matching original Tetris.c & CMA-ES training
        std::uniform_int_distribution<int> dist(0, static_cast<int>(PieceType::Count) - 1);
        return static_cast<PieceType>(dist(rng_));
    }
    if (bag_.empty()) {
        refillBag();
    }
    PieceType t = bag_.back();
    bag_.pop_back();
    return t;
}

ActivePiece GameState::makeSpawnPiece(PieceType type) const {
    const auto& def = getTetrominoDef(type);
    ActivePiece p{};
    p.type = type;
    p.angle = 0;
    p.x = (BOARD_WIDTH - def.width[0]) / 2;
    p.y = 0;
    p.colorIndex = def.colorIndex;
    return p;
}

void GameState::startNewGame(GameMode mode, int existingHighScore, AIWeightPreset preset, AISpeed speed) {
    mode_ = mode;
    board_.clear();
    bag_.clear();
    held_.reset();
    holdUsed_ = false;

    score_ = 0;
    highScore_ = existingHighScore;
    newRecord_ = false;
    linesCleared_ = 0;
    level_ = 1;
    piecesPlaced_ = 0;
    combo_ = 0;
    elapsedSeconds_ = 0.0;

    paused_ = false;
    gameOver_ = false;

    fallTimer_ = 0.0;
    lockTimer_ = 0.0;
    lockResets_ = 0;
    softDropHeld_ = false;

    clearingLines_ = false;
    clearTimer_ = 0.0;
    clearingRows_.clear();

    toastText_.clear();
    toastTimer_ = 0.0;
    lockFlashCells_.clear();
    lockFlashTimer_ = 0.0;

    ai_.setPreset(preset);
    aiSpeed_ = speed;
    aiPhase_ = AIPhase::Plan;
    currentPlan_ = AIPlan{};
    hasPlan_ = false;
    aiStepTimer_ = 0.0;

    current_ = makeSpawnPiece(nextRandomPiece());
    next_ = makeSpawnPiece(nextRandomPiece());
}

void GameState::setAISpeed(AISpeed speed) {
    aiSpeed_ = speed;
    aiStepTimer_ = 0.0;
}

void GameState::setAIPreset(AIWeightPreset preset) {
    ai_.setPreset(preset);
    // Re-plan next piece smoothly; if currently in Plan phase it takes effect immediately
}

bool GameState::collides(PieceType type, int angle, int x, int y) const {
    const auto& def = getTetrominoDef(type);
    for (int dy = 0; dy < 4; ++dy) {
        for (int dx = 0; dx < 4; ++dx) {
            if (def.shape[angle][dy][dx]) {
                const int px = x + dx;
                const int py = y + dy;
                if (px < 0 || px >= BOARD_WIDTH || py >= BOARD_HEIGHT) {
                    return true;
                }
                if (py >= 0 && board_.cells[py][px] != 0) {
                    return true;
                }
            }
        }
    }
    return false;
}

int GameState::ghostY() const {
    int y = current_.y;
    while (!collides(current_.type, current_.angle, current_.x, y + 1)) {
        ++y;
    }
    return y;
}

double GameState::humanGravityInterval() const {
    if (softDropHeld_) {
        return 0.045;
    }
    // Smooth curve: Lv.1 = 0.62s, down to Lv.15+ = 0.08s
    double base = 0.62 * std::pow(0.86, level_ - 1);
    return std::max(0.08, base);
}

double GameState::piecesPerSecond() const {
    if (elapsedSeconds_ < 0.05) return 0.0;
    return static_cast<double>(piecesPlaced_) / elapsedSeconds_;
}

double GameState::clearProgress() const {
    if (!clearingLines_ || clearDuration_ <= 0.0) return 0.0;
    return std::clamp(clearTimer_ / clearDuration_, 0.0, 1.0);
}

double GameState::toastAlpha() const {
    if (toastTimer_ <= 0.0) return 0.0;
    return std::clamp(toastTimer_ / 0.35, 0.0, 1.0);
}

double GameState::lockFlashAlpha() const {
    if (lockFlashTimer_ <= 0.0) return 0.0;
    return std::clamp(lockFlashTimer_ / kLockFlashDuration, 0.0, 1.0);
}

bool GameState::tryRotate(int delta) {
    const int nextAngle = (current_.angle + delta + 4) % 4;
    for (const auto& [ox, oy] : kWallKicks) {
        if (!collides(current_.type, nextAngle, current_.x + ox, current_.y + oy)) {
            current_.angle = nextAngle;
            current_.x += ox;
            current_.y += oy;
            if (lockTimer_ > 0.0 && lockResets_ < kMaxLockResets) {
                lockTimer_ = 0.0;
                ++lockResets_;
            }
            return true;
        }
    }
    return false;
}

GameEvents GameState::moveLeft() {
    GameEvents ev{};
    if (mode_ != GameMode::Human || paused_ || gameOver_ || clearingLines_) return ev;
    if (!collides(current_.type, current_.angle, current_.x - 1, current_.y)) {
        --current_.x;
        ev.moved = true;
        if (lockTimer_ > 0.0 && lockResets_ < kMaxLockResets) {
            lockTimer_ = 0.0;
            ++lockResets_;
        }
    }
    return ev;
}

GameEvents GameState::moveRight() {
    GameEvents ev{};
    if (mode_ != GameMode::Human || paused_ || gameOver_ || clearingLines_) return ev;
    if (!collides(current_.type, current_.angle, current_.x + 1, current_.y)) {
        ++current_.x;
        ev.moved = true;
        if (lockTimer_ > 0.0 && lockResets_ < kMaxLockResets) {
            lockTimer_ = 0.0;
            ++lockResets_;
        }
    }
    return ev;
}

GameEvents GameState::softDropStep() {
    GameEvents ev{};
    if (mode_ != GameMode::Human || paused_ || gameOver_ || clearingLines_) return ev;
    if (!collides(current_.type, current_.angle, current_.x, current_.y + 1)) {
        ++current_.y;
        fallTimer_ = 0.0;
        ev.moved = true;
    } else {
        lockCurrentPiece(ev, false);
    }
    return ev;
}

GameEvents GameState::hardDrop() {
    GameEvents ev{};
    if (mode_ != GameMode::Human || paused_ || gameOver_ || clearingLines_) return ev;
    current_.y = ghostY();
    ev.hardDropped = true;
    lockCurrentPiece(ev, false);
    return ev;
}

GameEvents GameState::rotateCW() {
    GameEvents ev{};
    if (mode_ != GameMode::Human || paused_ || gameOver_ || clearingLines_) return ev;
    ev.rotated = tryRotate(1);
    return ev;
}

GameEvents GameState::rotateCCW() {
    GameEvents ev{};
    if (mode_ != GameMode::Human || paused_ || gameOver_ || clearingLines_) return ev;
    ev.rotated = tryRotate(-1);
    return ev;
}

GameEvents GameState::holdPiece() {
    GameEvents ev{};
    if (mode_ != GameMode::Human || paused_ || gameOver_ || clearingLines_ || holdUsed_) {
        return ev;
    }
    const PieceType prevCurrent = current_.type;
    if (held_.has_value()) {
        current_ = makeSpawnPiece(*held_);
        held_ = prevCurrent;
    } else {
        held_ = prevCurrent;
        current_ = makeSpawnPiece(next_.type);
        next_ = makeSpawnPiece(nextRandomPiece());
    }
    holdUsed_ = true;
    fallTimer_ = 0.0;
    lockTimer_ = 0.0;
    lockResets_ = 0;
    ev.rotated = true;
    return ev;
}

void GameState::lockCurrentPiece(GameEvents& ev, bool instantClear) {
    const auto& def = getTetrominoDef(current_.type);
    lockFlashCells_.clear();

    for (int dy = 0; dy < 4; ++dy) {
        for (int dx = 0; dx < 4; ++dx) {
            if (def.shape[current_.angle][dy][dx]) {
                const int px = current_.x + dx;
                const int py = current_.y + dy;
                if (py >= 0 && py < BOARD_HEIGHT && px >= 0 && px < BOARD_WIDTH) {
                    board_.cells[py][px] = current_.colorIndex + 1;
                    lockFlashCells_.push_back({px, py});
                }
            }
        }
    }
    if (!instantClear) {
        lockFlashTimer_ = kLockFlashDuration;
    }

    ++piecesPlaced_;
    ev.locked = true;

    // Detect full rows
    clearingRows_.clear();
    for (int row = 0; row < BOARD_HEIGHT; ++row) {
        bool full = true;
        for (int col = 0; col < BOARD_WIDTH; ++col) {
            if (board_.cells[row][col] == 0) {
                full = false;
                break;
            }
        }
        if (full) {
            clearingRows_.push_back(row);
        }
    }

    if (!clearingRows_.empty()) {
        const int count = static_cast<int>(clearingRows_.size());
        const int clamped = std::clamp(count, 0, 4);
        score_ += LINE_SCORES[clamped];
        linesCleared_ += count;
        ++combo_;
        level_ = 1 + linesCleared_ / 10;
        if (score_ > highScore_) {
            highScore_ = score_;
            newRecord_ = true;
        }
        ev.linesCleared = count;

        if (!instantClear) {
            static const wchar_t* kNames[5] = {L"", L"SINGLE", L"DOUBLE", L"TRIPLE", L"TETRIS!"};
            toastText_ = std::wstring(kNames[clamped]) + L" +" + std::to_wstring(LINE_SCORES[clamped]);
            if (combo_ >= 2) {
                toastText_ += L"  " + std::to_wstring(combo_) + L"x";
            }
            toastTimer_ = kToastDuration;
            clearingLines_ = true;
            clearTimer_ = 0.0;
            clearDuration_ = (mode_ == GameMode::Human) ? 0.15 : 0.08;
        } else {
            finishLineClear();
            spawnNextPiece(ev);
        }
    } else {
        combo_ = 0;
        spawnNextPiece(ev);
    }
}

void GameState::finishLineClear() {
    // Collapse full rows cleanly from bottom to top
    int writeRow = BOARD_HEIGHT - 1;
    for (int readRow = BOARD_HEIGHT - 1; readRow >= 0; --readRow) {
        bool full = true;
        for (int col = 0; col < BOARD_WIDTH; ++col) {
            if (board_.cells[readRow][col] == 0) {
                full = false;
                break;
            }
        }
        if (!full) {
            if (writeRow != readRow) {
                board_.cells[writeRow] = board_.cells[readRow];
            }
            --writeRow;
        }
    }
    for (int r = writeRow; r >= 0; --r) {
        board_.cells[r].fill(0);
    }
    clearingLines_ = false;
    clearTimer_ = 0.0;
    clearingRows_.clear();
}

void GameState::spawnNextPiece(GameEvents& ev) {
    current_ = makeSpawnPiece(next_.type);
    next_ = makeSpawnPiece(nextRandomPiece());
    holdUsed_ = false;
    fallTimer_ = 0.0;
    lockTimer_ = 0.0;
    lockResets_ = 0;
    aiPhase_ = AIPhase::Plan;
    hasPlan_ = false;

    if (collides(current_.type, current_.angle, current_.x, current_.y)) {
        gameOver_ = true;
        ev.gameOverTriggered = true;
    }
}

void GameState::executeInstantAIPiece(GameEvents& ev) {
    if (gameOver_) return;
    if (clearingLines_) {
        finishLineClear();
        spawnNextPiece(ev);
        if (gameOver_) return;
    }

    currentPlan_ = ai_.findBestPlan(board_, current_.type, false);
    hasPlan_ = currentPlan_.valid;
    if (!currentPlan_.valid) {
        gameOver_ = true;
        ev.gameOverTriggered = true;
        return;
    }

    current_.angle = currentPlan_.angle;
    current_.x = currentPlan_.x;
    current_.y = currentPlan_.y;
    lockCurrentPiece(ev, true);
}

GameEvents GameState::aiSingleStep() {
    GameEvents ev{};
    if (mode_ != GameMode::AI || gameOver_) return ev;
    executeInstantAIPiece(ev);
    return ev;
}

void GameState::updateAI(double dt, GameEvents& ev) {
    if (aiSpeed_ == AISpeed::Turbo) {
        // Place multiple pieces per frame smoothly without freezing UI
        constexpr int kPiecesPerTick = 12;
        for (int i = 0; i < kPiecesPerTick && !gameOver_; ++i) {
            executeInstantAIPiece(ev);
        }
        return;
    }

    if (aiSpeed_ == AISpeed::Fast) {
        aiStepTimer_ += dt;
        constexpr double kFastPieceInterval = 0.024;  // ~42 pieces/sec
        while (aiStepTimer_ >= kFastPieceInterval && !gameOver_) {
            aiStepTimer_ -= kFastPieceInterval;
            executeInstantAIPiece(ev);
        }
        return;
    }

    // Animated Slow / Normal AI playback
    const double moveInterval = (aiSpeed_ == AISpeed::Slow) ? 0.085 : 0.032;
    const double dropInterval = (aiSpeed_ == AISpeed::Slow) ? 0.026 : 0.009;

    aiStepTimer_ += dt;
    int safetyIterations = 0;

    while (!gameOver_ && !clearingLines_ && safetyIterations < 16) {
        ++safetyIterations;

        if (aiPhase_ == AIPhase::Plan) {
            currentPlan_ = ai_.findBestPlan(board_, current_.type, false);
            hasPlan_ = currentPlan_.valid;
            if (!currentPlan_.valid) {
                gameOver_ = true;
                ev.gameOverTriggered = true;
                return;
            }
            aiPhase_ = AIPhase::Rotate;
            continue;
        }

        if (aiPhase_ == AIPhase::Rotate) {
            if (current_.angle == currentPlan_.angle) {
                aiPhase_ = AIPhase::MoveX;
                continue;
            }
            if (aiStepTimer_ < moveInterval) break;
            aiStepTimer_ -= moveInterval;

            const int nextAngle = (current_.angle + 1) % 4;
            if (!collides(current_.type, nextAngle, current_.x, current_.y)) {
                current_.angle = nextAngle;
            } else {
                // If rotation near edge/top collides, safely snap to valid planned top position
                current_.angle = currentPlan_.angle;
                current_.x = currentPlan_.x;
                current_.y = 0;
                aiPhase_ = AIPhase::Drop;
            }
            continue;
        }

        if (aiPhase_ == AIPhase::MoveX) {
            if (current_.x == currentPlan_.x) {
                aiPhase_ = AIPhase::Drop;
                continue;
            }
            if (aiStepTimer_ < moveInterval) break;
            aiStepTimer_ -= moveInterval;

            const int dir = (currentPlan_.x > current_.x) ? 1 : -1;
            if (!collides(current_.type, current_.angle, current_.x + dir, current_.y)) {
                current_.x += dir;
            } else {
                // Guaranteed non-hanging fallback: jump cleanly to validated column at y=0
                current_.x = currentPlan_.x;
                current_.y = 0;
                aiPhase_ = AIPhase::Drop;
            }
            continue;
        }

        if (aiPhase_ == AIPhase::Drop) {
            if (current_.y >= currentPlan_.y ||
                collides(current_.type, current_.angle, current_.x, current_.y + 1)) {
                current_.y = currentPlan_.y;
                lockCurrentPiece(ev, false);
                aiStepTimer_ = 0.0;
                break;
            }
            if (aiStepTimer_ < dropInterval) break;
            aiStepTimer_ -= dropInterval;
            ++current_.y;
        }
    }
}

GameEvents GameState::update(double dt) {
    GameEvents ev{};
    if (dt > 0.1) dt = 0.1;  // Clamp frame spikes (e.g. window drag)

    if (toastTimer_ > 0.0) {
        toastTimer_ = std::max(0.0, toastTimer_ - dt);
    }
    if (lockFlashTimer_ > 0.0) {
        lockFlashTimer_ = std::max(0.0, lockFlashTimer_ - dt);
    }

    if (paused_ || gameOver_) {
        return ev;
    }

    elapsedSeconds_ += dt;

    if (clearingLines_) {
        clearTimer_ += dt;
        if (clearTimer_ >= clearDuration_) {
            finishLineClear();
            spawnNextPiece(ev);
        }
        return ev;
    }

    if (mode_ == GameMode::AI) {
        updateAI(dt, ev);
        return ev;
    }

    // Human mode gravity & lock delay
    const bool onGround = collides(current_.type, current_.angle, current_.x, current_.y + 1);
    if (onGround) {
        lockTimer_ += dt;
        if (lockTimer_ >= kLockDelaySeconds) {
            lockCurrentPiece(ev, false);
        }
    } else {
        lockTimer_ = 0.0;
        fallTimer_ += dt;
        const double interval = humanGravityInterval();
        while (fallTimer_ >= interval) {
            fallTimer_ -= interval;
            if (!collides(current_.type, current_.angle, current_.x, current_.y + 1)) {
                ++current_.y;
            } else {
                break;
            }
        }
    }

    return ev;
}

}  // namespace tetris
