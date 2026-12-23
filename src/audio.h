#pragma once

#include <cstdint>
#include <filesystem>
#include <unordered_map>
#include <vector>

namespace tetris {

enum class SoundEffect {
    Click,
    Drop,
    Clear,
    Start,
    GameOver
};

class AudioManager {
public:
    AudioManager() = default;
    ~AudioManager();

    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;

    void init(const std::filesystem::path& soundDir, bool bgmEnabled, bool sfxEnabled);
    void shutdown();

    void setBgmEnabled(bool enabled);
    void setSfxEnabled(bool enabled);
    bool isBgmEnabled() const { return bgmEnabled_; }
    bool isSfxEnabled() const { return sfxEnabled_; }

    void playSfx(SoundEffect sfx);

private:
    void startBgm();
    void stopBgm();
    void loadWav(SoundEffect sfx, const std::filesystem::path& path);

    std::filesystem::path bgmPath_;
    bool bgmOpened_ = false;
    bool bgmEnabled_ = true;
    bool sfxEnabled_ = true;
    std::unordered_map<SoundEffect, std::vector<uint8_t>> wavCache_;
    uint64_t lastSfxTick_ = 0;
};

}  // namespace tetris
