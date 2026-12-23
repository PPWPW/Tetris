#pragma once

#include "ai_engine.h"
#include "types.h"

#include <optional>
#include <random>
#include <string>
#include <vector>

namespace tetris {

struct GameEvents {
    bool moved = false;
    bool rotated = false;
    bool locked = false;
    bool hardDropped = false;
    bool gameOverTriggered = false;
    int linesCleared = 0;
};

struct LockFlashCell {
    int x = 0;
    int y = 0;
};

class GameState {
public:
    GameState();

    void startNewGame(GameMode mode, int existingHighScore, AIWeightPreset preset, AISpeed speed);
    void setPaused(bool paused) { paused_ = paused; }
    void togglePause() { if (!gameOver_) paused_ = !paused_; }

    void setAISpeed(AISpeed speed);
    void setAIPreset(AIWeightPreset preset);

    // Main per-frame simulation step
    GameEvents update(double dt);

    // Human controls (no-op in AI mode or when paused/clearing/game over)
    GameEvents moveLeft();
    GameEvents moveRight();
    GameEvents softDropStep();
    GameEvents hardDrop();
    GameEvents rotateCW();
    GameEvents rotateCCW();
    GameEvents holdPiece();
    void setSoftDropHeld(bool held) { softDropHeld_ = held; }

    // AI single-step when paused (places one piece and pauses again)
    GameEvents aiSingleStep();

    // Read-only state accessors for renderer
    GameMode mode() const { return mode_; }
    const Board& board() const { return board_; }
    const ActivePiece& current() const { return current_; }
    const ActivePiece& next() const { return next_; }
    const std::optional<PieceType>& held() const { return held_; }
    bool holdUsed() const { return holdUsed_; }

    int score() const { return score_; }
    int highScore() const { return highScore_; }
    bool isNewRecord() const { return newRecord_; }
    int linesCleared() const { return linesCleared_; }
    int level() const { return level_; }
    int piecesPlaced() const { return piecesPlaced_; }
    int combo() const { return combo_; }
    double elapsedSeconds() const { return elapsedSeconds_; }
    double piecesPerSecond() const;

    bool isPaused() const { return paused_; }
    bool isGameOver() const { return gameOver_; }

    bool isClearingLines() const { return clearingLines_; }
    double clearProgress() const;  // 0.0 -> 1.0
    const std::vector<int>& clearingRows() const { return clearingRows_; }

    const std::wstring& toastText() const { return toastText_; }
    double toastAlpha() const;

    const std::vector<LockFlashCell>& lockFlashCells() const { return lockFlashCells_; }
    double lockFlashAlpha() const;

    // Ghost landing Y for current piece (human mode) or AI target plan
    int ghostY() const;
    bool hasAIPlan() const { return hasPlan_; }
    const AIPlan& aiPlan() const { return currentPlan_; }
    AISpeed aiSpeed() const { return aiSpeed_; }
    AIWeightPreset aiPreset() const { return ai_.preset(); }
    const AIEngine& aiEngine() const { return ai_; }

private:
    enum class AIPhase { Plan, Rotate, MoveX, Drop };

    PieceType nextRandomPiece();
    void refillBag();
    ActivePiece makeSpawnPiece(PieceType type) const;

    bool collides(PieceType type, int angle, int x, int y) const;
    bool tryRotate(int delta);
    double humanGravityInterval() const;

    void lockCurrentPiece(GameEvents& ev, bool instantClear);
    void finishLineClear();
    void spawnNextPiece(GameEvents& ev);
    void updateAI(double dt, GameEvents& ev);
    void executeInstantAIPiece(GameEvents& ev);

    GameMode mode_ = GameMode::Human;
    Board board_{};
    ActivePiece current_{};
    ActivePiece next_{};
    std::optional<PieceType> held_;
    bool holdUsed_ = false;

    std::mt19937 rng_;
    std::vector<PieceType> bag_;

    int score_ = 0;
    int highScore_ = 0;
    bool newRecord_ = false;
    int linesCleared_ = 0;
    int level_ = 1;
    int piecesPlaced_ = 0;
    int combo_ = 0;
    double elapsedSeconds_ = 0.0;

    bool paused_ = false;
    bool gameOver_ = false;

    // Human gravity & lock delay
    double fallTimer_ = 0.0;
    double lockTimer_ = 0.0;
    int lockResets_ = 0;
    bool softDropHeld_ = false;

    // Line clear animation
    bool clearingLines_ = false;
    double clearTimer_ = 0.0;
    double clearDuration_ = 0.15;
    std::vector<int> clearingRows_;

    // Visual feedback
    std::wstring toastText_;
    double toastTimer_ = 0.0;
    std::vector<LockFlashCell> lockFlashCells_;
    double lockFlashTimer_ = 0.0;

    // AI state
    AIEngine ai_;
    AISpeed aiSpeed_ = AISpeed::Normal;
    AIPhase aiPhase_ = AIPhase::Plan;
    AIPlan currentPlan_{};
    bool hasPlan_ = false;
    double aiStepTimer_ = 0.0;
};

}  // namespace tetris
