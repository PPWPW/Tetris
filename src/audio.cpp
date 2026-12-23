#include "audio.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

#include <fstream>
#include <string>

namespace tetris {

AudioManager::~AudioManager() {
    shutdown();
}

void AudioManager::loadWav(SoundEffect sfx, const std::filesystem::path& path) {
    std::ifstream fin(path, std::ios::binary | std::ios::ate);
    if (!fin) return;
    const auto sz = fin.tellg();
    if (sz <= 0) return;
    fin.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    if (fin.read(reinterpret_cast<char*>(buf.data()), sz)) {
        wavCache_[sfx] = std::move(buf);
    }
}

void AudioManager::init(const std::filesystem::path& soundDir, bool bgmEnabled, bool sfxEnabled) {
    bgmEnabled_ = bgmEnabled;
    sfxEnabled_ = sfxEnabled;
    bgmPath_ = soundDir / L"bgm.mp3";

    loadWav(SoundEffect::Click, soundDir / L"click.wav");
    loadWav(SoundEffect::Drop, soundDir / L"drop.wav");
    loadWav(SoundEffect::Clear, soundDir / L"clear.wav");
    loadWav(SoundEffect::Start, soundDir / L"start.wav");
    loadWav(SoundEffect::GameOver, soundDir / L"over.wav");

    if (bgmEnabled_) {
        startBgm();
    }
}

void AudioManager::shutdown() {
    PlaySoundW(nullptr, nullptr, 0);
    stopBgm();
    wavCache_.clear();
}

void AudioManager::startBgm() {
    if (!std::filesystem::exists(bgmPath_)) return;
    if (!bgmOpened_) {
        std::wstring cmd = L"open \"" + bgmPath_.wstring() + L"\" type mpegvideo alias tetris_bgm";
        if (mciSendStringW(cmd.c_str(), nullptr, 0, nullptr) == 0) {
            bgmOpened_ = true;
            mciSendStringW(L"setaudio tetris_bgm volume to 360", nullptr, 0, nullptr);
        }
    }
    if (bgmOpened_) {
        mciSendStringW(L"play tetris_bgm repeat", nullptr, 0, nullptr);
    }
}

void AudioManager::stopBgm() {
    if (bgmOpened_) {
        mciSendStringW(L"stop tetris_bgm", nullptr, 0, nullptr);
        mciSendStringW(L"close tetris_bgm", nullptr, 0, nullptr);
        bgmOpened_ = false;
    }
}

void AudioManager::setBgmEnabled(bool enabled) {
    bgmEnabled_ = enabled;
    if (bgmEnabled_) {
        startBgm();
    } else if (bgmOpened_) {
        mciSendStringW(L"pause tetris_bgm", nullptr, 0, nullptr);
    }
}

void AudioManager::setSfxEnabled(bool enabled) {
    sfxEnabled_ = enabled;
    if (!sfxEnabled_) {
        PlaySoundW(nullptr, nullptr, 0);
    }
}

void AudioManager::playSfx(SoundEffect sfx) {
    if (!sfxEnabled_) return;
    auto it = wavCache_.find(sfx);
    if (it == wavCache_.end() || it->second.empty()) return;

    const uint64_t now = GetTickCount64();
    // Avoid audio flooding for rapid drop/click events
    if ((sfx == SoundEffect::Drop || sfx == SoundEffect::Click) && (now - lastSfxTick_ < 35)) {
        return;
    }
    lastSfxTick_ = now;
    PlaySoundW(reinterpret_cast<LPCWSTR>(it->second.data()), nullptr,
               SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

}  // namespace tetris
