# Tetris

> 大一《计算导论与程序设计课程设计》俄罗斯方块课程设计项目（重构优化版）。

原课程设计包含两部分要求：**个人独立完成的交互式 OJ 算法版**，以及 **小组协作完成的图形化桌面版**。本仓库完整保留了最初提交的 **285 行纯 C 单文件 OJ AI 算法源码**（[`oj/tetris_oj.c`](oj/tetris_oj.c)），并将早期基于 Visual Studio + EasyX 的图形化版本重构为无第三方图形库依赖、可在 **VS Code + MinGW-w64** 下直接编译运行的原生 Windows C++17 桌面应用。

---

## 项目简介

- **经典玩家模式**：标准 10×20 棋盘、幽灵落点预览、Hold 暂存、踢墙旋转、锁定延迟、WASD / 方向键与长按连移（DAS/ARR）、消行逐级加速。
- **AI 自动演示模式**：内置原版 6 特征启发式 AI，支持 4 档演示速度（慢 / 常规 / 快 / 极速）及暂停单步执行，可直观观察每一步落点决策。
- **极简界面与设置**：基于 Win32 + GDI+（HiDPI 双缓冲）实现的浅色极简风格界面；内置 9 款方块材质（支持设置页 1:1 真实尺寸悬停预览）、独立双轨音频（MCI 背景音乐 + 内存 WAV 音效）以及本地持久化排行榜。

---

## AI 算法设计

本项目的核心 AI 位于 [`oj/tetris_oj.c`](oj/tetris_oj.c)（原始 285 行 OJ 交互式单文件提交版）与 [`src/ai_engine.cpp`](src/ai_engine.cpp)（桌面版封装，逻辑与参数完全等价）。

### 1. 题目规则与搜索框架
- **棋盘与规则**：10 列 × 20 行棋盘，死亡判定线为 `Y ≥ 15`（即顶部 4 行出现方块即结束）；单 / 双 / 三 / 四行消除分别得 `100 / 300 / 500 / 800` 分，测试序列最长可达 100 万块。
- **单步穷举搜索**：由于俄罗斯方块的最优解问题已被证明为 NP-Complete，算法采用高效的单块贪心启发式搜索。对当前方块的全部 4 种旋转姿态与所有合法列坐标，模拟竖直落到底部并执行消行，剔除触及死亡线的非法状态后，利用线性评分函数选取总分最高的落点方案。

### 2. 六维启发式特征（Pierre Dellacherie）
参考 Pierre Dellacherie 的经典棋盘评估指标与 Böhm 等人的论文 *An Evolutionary Approach to Tetris* (MIC 2005)，综合以下 6 项特征对落块后的棋盘状态打分：

$$V(b) = \sum_{i=0}^{5} w_i \cdot f_i(b)$$

| 特征项 | 含义 | 优化倾向 |
| :--- | :--- | :--- |
| **Landing Height（落点高度）** | 方块落位高度减去本次消除行数 | 越低越安全 |
| **Erosion（侵蚀格数）** | 本次消除行数 × 当前方块参与消除的格数 | 鼓励有效消行 |
| **Row Transitions（行变换）** | 每行相邻格「空/满」状态切换次数（边界视为满） | 越平整越好 |
| **Column Transitions（列变换）** | 每列相邻格「空/满」状态切换次数（底边视为满） | 减少竖向断层 |
| **Holes（空洞数）** | 每列中方块下方被封住的空格总数 | 严厉惩罚空洞 |
| **Wells（井深和）** | 两侧均为实心的凹槽深度连加和（1 + 2 + … + d） | 避免过深单列井 |

### 3. 基于 CMA-ES 的进化权重调参
受 *An Evolutionary Approach to Tetris* (MIC 2005) 使用进化算法自动搜索评分权重的思路启发，项目最初从经典 Dellacherie 权重出发，先后尝试了遗传算法与 **CMA-ES（协方差矩阵自适应进化策略）**，在 100 万块随机序列上对 6 维权重进行多代自动寻优。最终采用稳定性最佳的一组权重：

```cpp
double weight[6] = { -1.916171, 0.08339, -1.248728, -6.663971, -1.153079, -1.732872 };
```

- 在 100 万块测试序列上可稳定达到约 **474 万分**量级；
- 仓库内的 [`tests/ai_verify.cpp`](tests/ai_verify.cpp) 验证了桌面版 `AIEngine` 与原版 `oj/tetris_oj.c` 在 50,000 块测试序列上的逐手决策 **100% 完全一致**（得分 `2,370,100`）；
- 设置页同时保留了早期图形版中使用的 `CMA-ES 100代` 参数组，支持随时切换对比。

---

## 目录结构

```text
Tetris/
├── oj/
│   └── tetris_oj.c         # 原始 285 行纯 C 交互式 OJ 提交版（核心 AI 算法原稿）
├── src/
│   ├── ai_engine.h/.cpp    # 6 特征 Dellacherie + CMA-ES 评估引擎
│   ├── game_state.h/.cpp   # 单一真相源棋盘逻辑与非阻塞 AI 演示状态机
│   ├── renderer.h/.cpp     # Win32 + GDI+ HiDPI 双缓冲界面渲染
│   ├── app.h/.cpp          # 窗口消息循环与交互控制
│   ├── audio.h/.cpp        # MCI 背景音乐 + 内存 WAV 音效
│   ├── leaderboard.h/.cpp  # 排行榜与设置本地持久化
│   ├── types.h             # 方块定义与通用类型
│   └── main.cpp            # 程序入口
├── assets/                 # 9 款方块材质与音频资源
├── tests/ai_verify.cpp     # AI 算法 1:1 逐手一致性校验测试
├── .vscode/                # VS Code MinGW 一键编译与调试配置
├── Makefile
└── build.ps1
```

---

## 编译与运行（VS Code + MinGW-w64）

环境要求：Windows + MinGW-w64 (`g++` 支持 C++17)，仅依赖 Windows 系统库，无需安装 Visual Studio 或 EasyX。

```powershell
# 方式一：PowerShell 一键编译并运行
.\build.ps1 -Run

# 编译并运行 AI 1:1 一致性验证测试
.\build.ps1 -Test

# 方式二：Makefile
mingw32-make
mingw32-make test
```

在 VS Code 中打开本项目后，也可直接按 `Ctrl + Shift + B` 编译或按 `F5` 调试。

### 单独编译原始 OJ 版
```bash
gcc -O2 oj/tetris_oj.c -o tetris_oj
```

---

## 参考文献

- Niko Böhm, Gabriella Kókai, Stefan Mandl. *An Evolutionary Approach to Tetris*. Proceedings of the Sixth Metaheuristics International Conference (MIC 2005), Vienna, Austria, 2005.
- Pierre Dellacherie & Colin P. Fahey. *Standard Tetris AI Heuristic*.
