CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8 -DUNICODE -D_UNICODE
LDFLAGS  := -mwindows -municode -lgdiplus -lgdi32 -luser32 -lwinmm -ldwmapi -lshell32 -lole32

SRCS     := src/main.cpp src/app.cpp src/renderer.cpp src/game_state.cpp src/ai_engine.cpp src/leaderboard.cpp src/audio.cpp
TARGET   := build/Tetris.exe
TEST_BIN := build/ai_verify.exe

.PHONY: all run test clean

all: $(TARGET)

$(TARGET): $(SRCS) src/*.h
	@if not exist build mkdir build
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)

run: $(TARGET)
	$(TARGET)

test: tests/ai_verify.cpp src/ai_engine.cpp src/game_state.cpp src/*.h
	@if not exist build mkdir build
	$(CXX) -std=c++17 -O2 -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8 tests/ai_verify.cpp src/ai_engine.cpp src/game_state.cpp -o $(TEST_BIN)
	$(TEST_BIN)

clean:
	@if exist build\Tetris.exe del /Q build\Tetris.exe
	@if exist build\Tetris_debug.exe del /Q build\Tetris_debug.exe
	@if exist build\ai_verify.exe del /Q build\ai_verify.exe
