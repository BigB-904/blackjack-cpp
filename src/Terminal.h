#pragma once

// A small cross-platform terminal helper: ANSI colours, cursor control and
// single-key input with an optional timeout. Works in the Windows console
// (Windows 10+) and in any POSIX terminal (Linux, macOS, WSL).

namespace term {

// Values readKey() can return besides ordinary characters.
enum Key : int {
    NONE = -1,          // the timeout expired before a key was pressed
    END_OF_INPUT = -2,  // stdin was closed
    UP = 1000,
    DOWN,
    LEFT,
    RIGHT,
    ENTER,
    ESCAPE
};

// RAII guard: enables ANSI colours and UTF-8 output, and (when rawInput is
// true) switches the keyboard to unbuffered, no-echo mode. Everything is
// restored when the Session is destroyed, even on Ctrl+C.
class Session {
public:
    explicit Session(bool rawInput);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

private:
    bool raw_;
};

// Waits up to timeoutMs milliseconds for a key (timeoutMs < 0 waits forever).
int readKey(int timeoutMs);
bool stdinIsTerminal();
void sleepMs(int ms);

// ANSI escape sequences
inline constexpr const char* RESET = "\x1b[0m";
inline constexpr const char* BOLD = "\x1b[1m";
inline constexpr const char* DIM = "\x1b[2m";
inline constexpr const char* RED = "\x1b[31m";
inline constexpr const char* GREEN = "\x1b[32m";
inline constexpr const char* YELLOW = "\x1b[33m";
inline constexpr const char* BLUE = "\x1b[34m";
inline constexpr const char* MAGENTA = "\x1b[35m";
inline constexpr const char* CYAN = "\x1b[36m";
inline constexpr const char* WHITE = "\x1b[97m";
inline constexpr const char* GRAY = "\x1b[90m";
inline constexpr const char* ORANGE = "\x1b[38;5;208m";
inline constexpr const char* CLEAR = "\x1b[2J\x1b[H";
inline constexpr const char* HOME = "\x1b[H";
inline constexpr const char* CLEAR_LINE = "\x1b[K";
inline constexpr const char* HIDE_CURSOR = "\x1b[?25l";
inline constexpr const char* SHOW_CURSOR = "\x1b[?25h";

}  // namespace term
