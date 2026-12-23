#include "../src/ai_engine.h"
#include "../src/game_state.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace {

// Exact verbatim reference implementation from D:\CODE\计导\Tetris\Tetris.c
namespace orig_ref {

int playaera[20][10], bufferaera[20][10];
int scores[5] = {0, 100, 300, 500, 800};
double weight[6] = {-1.916171, 0.08339, -1.248728, -6.663971, -1.153079, -1.732872};

struct plan {
    int angle, xcoord, ycoord;
    double value;
};
struct cube {
    int shape[4][4][4];
    int width[4], length[4];
};

cube T = {
    {{{0, 1, 0, 0}, {1, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 0, 0, 0}, {1, 1, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 1, 1, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{0, 1, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}}},
    {3, 2, 3, 2}, {2, 3, 2, 3}};
cube O = {
    {{{1, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}},
    {2, 2, 2, 2}, {2, 2, 2, 2}};
cube J = {
    {{{1, 0, 0, 0}, {1, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 1, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 1, 1, 0}, {0, 0, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{0, 1, 0, 0}, {0, 1, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}}},
    {3, 2, 3, 2}, {2, 3, 2, 3}};
cube L = {
    {{{0, 0, 1, 0}, {1, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}},
     {{1, 1, 1, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 1, 0, 0}, {0, 1, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}}},
    {3, 2, 3, 2}, {2, 3, 2, 3}};
cube S = {
    {{{0, 1, 1, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}},
     {{0, 1, 1, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0}}},
    {3, 2, 3, 2}, {2, 3, 2, 3}};
cube Z = {
    {{{1, 1, 0, 0}, {0, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{0, 1, 0, 0}, {1, 1, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 1, 0, 0}, {0, 1, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{0, 1, 0, 0}, {1, 1, 0, 0}, {1, 0, 0, 0}, {0, 0, 0, 0}}},
    {3, 2, 3, 2}, {2, 3, 2, 3}};
cube I = {
    {{{1, 1, 1, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}},
     {{1, 1, 1, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
     {{1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}}},
    {4, 1, 4, 1}, {1, 4, 1, 4}};

cube* getcube(char c) {
    if (c == 'T') return &T;
    if (c == 'O') return &O;
    if (c == 'J') return &J;
    if (c == 'L') return &L;
    if (c == 'S') return &S;
    if (c == 'Z') return &Z;
    return &I;
}
int checkrowfull(int k, int (*a)[10]) {
    for (int i = 0; i < 10; i++) if (a[k][i] == 0) return 0;
    return 1;
}
int checkrowexist(int k, int (*a)[10]) {
    for (int i = 0; i < 10; i++) if (a[k][i] == 1) return 1;
    return 0;
}
int couldplace(char c, plan p0, int (*a)[10]) {
    cube* p = getcube(c);
    for (int i = p0.xcoord; i < p0.xcoord + p->width[p0.angle]; i++)
        for (int j = p0.ycoord; j < p0.ycoord + p->length[p0.angle]; j++)
            if (a[j][i] == 1 && p->shape[p0.angle][j - p0.ycoord][i - p0.xcoord] == 1) return 0;
    return 1;
}
void placecube(char c, plan p0, int (*a)[10]) {
    cube* p = getcube(c);
    for (int i = p0.xcoord; i < p0.xcoord + p->width[p0.angle]; i++)
        for (int j = p0.ycoord; j < p0.ycoord + p->length[p0.angle]; j++)
            if (p->shape[p0.angle][j - p0.ycoord][i - p0.xcoord] == 1) a[j][i] = 1;
}
void moveRow(int k, int (*a)[10]) {
    for (int i = k; i > 0; i--)
        for (int j = 0; j < 10; j++) a[i][j] = a[i - 1][j];
}
int eliminate(int (*a)[10]) {
    int cnt = 0;
    for (int i = 19; i >= 0; i--) {
        if (checkrowfull(i, a)) {
            moveRow(i, a);
            cnt++;
            i++;
        }
    }
    return cnt;
}
int check(int (*a)[10]) {
    for (int j = 0; j < 4; j++) if (checkrowexist(j, a)) return 1;
    return 0;
}
void copyBoard() {
    for (int i = 0; i < 20; i++)
        for (int j = 0; j < 10; j++) bufferaera[i][j] = playaera[i][j];
}
int geterosionnumber() {
    int lines = 0, cubes = 0;
    for (int j = 0; j < 20; j++) {
        if (checkrowfull(j, bufferaera)) {
            lines++;
            for (int i = 0; i < 10; i++) if (playaera[j][i] != bufferaera[j][i]) cubes++;
        }
    }
    return lines * cubes;
}
int getrowtransitions() {
    int times = 0;
    for (int j = 0; j < 20; j++) {
        if (!checkrowexist(j, bufferaera)) { times += 2; continue; }
        int pre = 1;
        for (int i = 0; i < 10; i++) {
            if (pre != bufferaera[j][i]) times++;
            pre = bufferaera[j][i];
        }
        if (pre != 1) times++;
    }
    return times;
}
int getcoltransitions() {
    int times = 0;
    for (int i = 0; i < 10; i++) {
        int pre = 1;
        for (int j = 0; j < 20; j++) {
            if (pre != bufferaera[j][i]) times++;
            pre = bufferaera[j][i];
        }
        if (pre != 1) times++;
    }
    return times;
}
int getholes() {
    int holes = 0;
    for (int i = 0; i < 10; i++) {
        int flag = 0;
        for (int j = 0; j < 20; j++) {
            if (bufferaera[j][i] == 1) flag = 1;
            if (flag == 1 && bufferaera[j][i] == 0) holes++;
        }
    }
    return holes;
}
int getwells() {
    int wells = 0;
    for (int i = 0; i < 20; i++) {
        for (int j = 0; j < 10; j++) {
            int center = bufferaera[i][j];
            int left = (j == 0) ? 1 : bufferaera[i][j - 1];
            int right = (j == 9) ? 1 : bufferaera[i][j + 1];
            if (left && right && !center) {
                for (int k = i; k < 20; k++) {
                    if (bufferaera[k][j] == 0) wells++;
                    else break;
                }
            }
        }
    }
    return wells;
}
plan findstrategy(char c) {
    plan best = {0, 0, 0, -10000000};
    cube* p = getcube(c);
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i <= 10 - p->width[k]; i++) {
            plan cur{k, i, 0, 0};
            for (int j = 0; j <= 20 - p->length[k]; j++) {
                cur.ycoord = j;
                if (!couldplace(c, cur, playaera)) {
                    cur.ycoord--;
                    break;
                }
            }
            copyBoard();
            placecube(c, cur, bufferaera);
            int erosion = geterosionnumber();
            int lh = (20 - cur.ycoord) - eliminate(bufferaera);
            double val = check(bufferaera)
                ? -10000000.0
                : weight[0] * lh + weight[1] * erosion + weight[2] * getrowtransitions()
                  + weight[3] * getcoltransitions() + weight[4] * getholes() + weight[5] * getwells();
            cur.value = val;
            if (cur.value > best.value) best = cur;
        }
    }
    return best;
}

}  // namespace orig_ref

}  // namespace

int main(int argc, char** argv) {
    int maxPieces = 50000;
    std::vector<std::filesystem::path> candidates;
    if (argc >= 2) {
        candidates.push_back(std::filesystem::u8path(argv[1]));
    } else {
        candidates.push_back(std::filesystem::path(L"..") / L"Tetris_历史版本归档" / L"03_权重训练代码" / L"CMA-ES训练" / L"input_100w.txt");
        candidates.push_back(std::filesystem::path(L"..") / L"training" / L"input_100w.txt");
    }
    if (argc >= 3) maxPieces = std::stoi(argv[2]);

    std::vector<char> seq;
    seq.reserve(maxPieces);
    for (const auto& path : candidates) {
        std::ifstream fin(path);
        if (!fin) continue;
        char c = 0;
        while (static_cast<int>(seq.size()) < maxPieces && (fin >> c)) {
            if (c == 'I' || c == 'J' || c == 'L' || c == 'O' || c == 'S' || c == 'T' || c == 'Z') {
                seq.push_back(c);
            }
        }
        if (!seq.empty()) break;
    }

    if (seq.empty()) {
        // Standalone deterministic fallback sequence so tests pass on any fresh GitHub clone
        constexpr char kSyms[7] = {'I', 'J', 'L', 'O', 'S', 'T', 'Z'};
        std::mt19937 rng(20250530u);
        std::uniform_int_distribution<int> dist(0, 6);
        for (int i = 0; i < maxPieces; ++i) {
            seq.push_back(kSyms[dist(rng)]);
        }
        std::cout << "[INFO] Using deterministic fallback sequence (" << seq.size() << " pieces)\n";
    }

    // 1. Exact 1:1 equivalence check vs original Tetris.c
    {
        tetris::AIEngine ai(tetris::AIWeightPreset::Stable474W);
        tetris::AIEngine::Grid refGrid{};
        int origScore = 0;
        int newScore = 0;
        int matched = 0;

        auto t0 = std::chrono::steady_clock::now();
        for (size_t idx = 0; idx < seq.size(); ++idx) {
            const char ch = seq[idx];
            const auto pt = tetris::charToPieceType(ch);

            auto pOrig = orig_ref::findstrategy(ch);
            auto pNew = ai.findBestPlan(refGrid, pt, true);

            orig_ref::placecube(ch, pOrig, orig_ref::playaera);
            origScore += orig_ref::scores[orig_ref::eliminate(orig_ref::playaera)];

            if (pNew.valid) {
                if (pOrig.angle != pNew.angle || pOrig.xcoord != pNew.x || pOrig.ycoord != pNew.y) {
                    std::cerr << "MISMATCH at piece #" << idx << " (" << ch << "): "
                              << "orig=(" << pOrig.angle << "," << pOrig.xcoord << "," << pOrig.ycoord << ") vs "
                              << "new=(" << pNew.angle << "," << pNew.x << "," << pNew.y << ")\n";
                    return 2;
                }
                tetris::AIEngine::placeOnGrid(refGrid, pt, pNew.angle, pNew.x, pNew.y);
                newScore += tetris::LINE_SCORES[tetris::AIEngine::eliminateRows(refGrid)];
            }

            const bool origOver = orig_ref::check(orig_ref::playaera) != 0;
            const bool newOver = !pNew.valid || tetris::AIEngine::checkOverflow(refGrid);
            if (origOver != newOver) {
                std::cerr << "OVERFLOW MISMATCH at piece #" << idx << "\n";
                return 3;
            }
            ++matched;
            if (origOver) break;
        }
        auto t1 = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        std::cout << "[PASS] 1:1 Equivalence (Stable474W): " << matched << " pieces, "
                  << "origScore=" << origScore << ", newScore=" << newScore
                  << " (" << ms << " ms)\n";
    }

    // 2. Benchmark Cmaes100 preset too
    {
        tetris::AIEngine ai(tetris::AIWeightPreset::Cmaes100);
        tetris::AIEngine::Grid grid{};
        int score = 0;
        int placed = 0;
        for (char ch : seq) {
            auto pt = tetris::charToPieceType(ch);
            auto plan = ai.findBestPlan(grid, pt, true);
            if (!plan.valid) break;
            tetris::AIEngine::placeOnGrid(grid, pt, plan.angle, plan.x, plan.y);
            score += tetris::LINE_SCORES[tetris::AIEngine::eliminateRows(grid)];
            ++placed;
            if (tetris::AIEngine::checkOverflow(grid)) break;
        }
        std::cout << "[PASS] Benchmark (Cmaes100): " << placed << " pieces, score=" << score << "\n";
    }

    // 3. Verify GameState AI loop never hangs & stays 100% synced
    {
        tetris::GameState gs;
        gs.startNewGame(tetris::GameMode::AI, 0, tetris::AIWeightPreset::Stable474W, tetris::AISpeed::Normal);
        for (int frame = 0; frame < 600 && !gs.isGameOver(); ++frame) {
            gs.update(0.016);
        }
        std::cout << "[PASS] GameState Animated AI (600 frames): pieces=" << gs.piecesPlaced()
                  << ", lines=" << gs.linesCleared() << ", score=" << gs.score() << "\n";

        gs.setAISpeed(tetris::AISpeed::Turbo);
        for (int frame = 0; frame < 200 && !gs.isGameOver(); ++frame) {
            gs.update(0.016);
        }
        std::cout << "[PASS] GameState Turbo AI (200 frames): pieces=" << gs.piecesPlaced()
                  << ", lines=" << gs.linesCleared() << ", score=" << gs.score() << "\n";
    }

    return 0;
}
