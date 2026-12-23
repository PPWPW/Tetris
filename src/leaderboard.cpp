#include "leaderboard.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

namespace tetris {

namespace {
constexpr size_t kMaxRecords = 100;
}

StorageManager::StorageManager(const std::filesystem::path& dataDir)
    : dataDir_(dataDir) {}

void StorageManager::loadAll() {
    std::error_code ec;
    std::filesystem::create_directories(dataDir_, ec);

    // Load leaderboard
    records_.clear();
    {
        std::ifstream fin(dataDir_ / L"leaderboard.txt");
        std::string line;
        while (std::getline(fin, line)) {
            if (line.empty() || line[0] == '#') {
                continue;
            }
            std::istringstream iss(line);
            int modeInt = 0;
            ScoreRecord rec{};
            long long ts = 0;
            if (iss >> modeInt >> rec.score >> rec.lines >> rec.pieces >> ts) {
                rec.mode = (modeInt == 1) ? GameMode::AI : GameMode::Human;
                rec.timestamp = static_cast<std::time_t>(ts);
                records_.push_back(rec);
            }
        }
    }

    std::sort(records_.begin(), records_.end(), [](const ScoreRecord& a, const ScoreRecord& b) {
        if (a.score != b.score) return a.score > b.score;
        return a.timestamp < b.timestamp;
    });
    if (records_.size() > kMaxRecords) {
        records_.resize(kMaxRecords);
    }

    // Load settings
    {
        std::ifstream fin(dataDir_ / L"settings.ini");
        std::string line;
        while (std::getline(fin, line)) {
            auto pos = line.find('=');
            if (pos == std::string::npos) continue;
            std::string key = line.substr(0, pos);
            std::string val = line.substr(pos + 1);
            try {
                int v = std::stoi(val);
                if (key == "skinIndex") {
                    if (v >= 0 && v < static_cast<int>(SKINS.size())) settings_.skinIndex = v;
                } else if (key == "bgmEnabled") {
                    settings_.bgmEnabled = (v != 0);
                } else if (key == "sfxEnabled") {
                    settings_.sfxEnabled = (v != 0);
                } else if (key == "aiPreset") {
                    if (v >= 0 && v < static_cast<int>(AIWeightPreset::Count)) {
                        settings_.aiPreset = static_cast<AIWeightPreset>(v);
                    }
                } else if (key == "aiSpeed") {
                    if (v >= 0 && v < static_cast<int>(AISpeed::Count)) {
                        settings_.aiSpeed = static_cast<AISpeed>(v);
                    }
                }
            } catch (...) {
            }
        }
    }
}

void StorageManager::saveLeaderboard() const {
    std::error_code ec;
    std::filesystem::create_directories(dataDir_, ec);

    std::ofstream fout(dataDir_ / L"leaderboard.txt", std::ios::trunc);
    if (!fout) return;
    fout << "# mode(0=Human,1=AI) score lines pieces timestamp\n";
    for (const auto& r : records_) {
        fout << static_cast<int>(r.mode) << ' '
             << r.score << ' '
             << r.lines << ' '
             << r.pieces << ' '
             << static_cast<long long>(r.timestamp) << '\n';
    }
}

void StorageManager::saveSettings() const {
    std::error_code ec;
    std::filesystem::create_directories(dataDir_, ec);

    std::ofstream fout(dataDir_ / L"settings.ini", std::ios::trunc);
    if (!fout) return;
    fout << "skinIndex=" << settings_.skinIndex << '\n';
    fout << "bgmEnabled=" << (settings_.bgmEnabled ? 1 : 0) << '\n';
    fout << "sfxEnabled=" << (settings_.sfxEnabled ? 1 : 0) << '\n';
    fout << "aiPreset=" << static_cast<int>(settings_.aiPreset) << '\n';
    fout << "aiSpeed=" << static_cast<int>(settings_.aiSpeed) << '\n';
}

void StorageManager::addRecord(GameMode mode, int score, int lines, int pieces) {
    if (score <= 0 && lines <= 0) {
        return;
    }
    ScoreRecord rec{};
    rec.mode = mode;
    rec.score = score;
    rec.lines = lines;
    rec.pieces = pieces;
    rec.timestamp = std::time(nullptr);
    records_.push_back(rec);

    std::sort(records_.begin(), records_.end(), [](const ScoreRecord& a, const ScoreRecord& b) {
        if (a.score != b.score) return a.score > b.score;
        return a.timestamp < b.timestamp;
    });
    if (records_.size() > kMaxRecords) {
        records_.resize(kMaxRecords);
    }
    saveLeaderboard();
}

int StorageManager::highScore(GameMode mode) const {
    int best = 0;
    for (const auto& r : records_) {
        if (r.mode == mode && r.score > best) {
            best = r.score;
        }
    }
    return best;
}

std::vector<ScoreRecord> StorageManager::records(int filterMode) const {
    if (filterMode < 0) {
        return records_;
    }
    std::vector<ScoreRecord> out;
    const GameMode target = (filterMode == 1) ? GameMode::AI : GameMode::Human;
    for (const auto& r : records_) {
        if (r.mode == target) {
            out.push_back(r);
        }
    }
    return out;
}

void StorageManager::clearLeaderboard() {
    records_.clear();
    saveLeaderboard();
}

}  // namespace tetris
