#pragma once

#include "types.h"

#include <ctime>
#include <filesystem>
#include <vector>

namespace tetris {

struct ScoreRecord {
    GameMode mode = GameMode::Human;
    int score = 0;
    int lines = 0;
    int pieces = 0;
    std::time_t timestamp = 0;
};

struct UserSettings {
    int skinIndex = 0;
    bool bgmEnabled = true;
    bool sfxEnabled = true;
    AIWeightPreset aiPreset = AIWeightPreset::Stable474W;
    AISpeed aiSpeed = AISpeed::Normal;
};

class StorageManager {
public:
    explicit StorageManager(const std::filesystem::path& dataDir);

    void loadAll();
    void saveLeaderboard() const;
    void saveSettings() const;

    void addRecord(GameMode mode, int score, int lines, int pieces);
    int highScore(GameMode mode) const;
    std::vector<ScoreRecord> records(int filterMode /* -1=All, 0=Human, 1=AI */) const;
    void clearLeaderboard();

    UserSettings& settings() { return settings_; }
    const UserSettings& settings() const { return settings_; }

private:
    std::filesystem::path dataDir_;
    std::vector<ScoreRecord> records_;
    UserSettings settings_;
};

}  // namespace tetris
