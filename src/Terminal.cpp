#include "Terminal.h"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <conio.h>
#include <io.h>
#include <windows.h>
#else
#include <csignal>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace term {

namespace {
int normalize(int c) {
    if (c == '\r' || c == '\n') return ENTER;
    if (c == 27) return ESCAPE;
    return c;
}
}  // namespace

void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

#ifdef _WIN32
// ---------------------------------------------------------------- Windows

namespace {
DWORD savedOutputMode = 0;
bool outputModeSaved = false;
UINT savedCodePage = 0;
}  // namespace

Session::Session(bool rawInput) : raw_(rawInput) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (GetConsoleMode(out, &savedOutputMode)) {
        outputModeSaved = true;
        SetConsoleMode(out, savedOutputMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);  // understand ANSI codes
    }
    savedCodePage = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    if (raw_) std::cout << HIDE_CURSOR << std::flush;  // _getch() is already unbuffered and silent
}

Session::~Session() {
    std::cout << RESET << SHOW_CURSOR << std::flush;
    if (outputModeSaved) SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), savedOutputMode);
    if (savedCodePage != 0) SetConsoleOutputCP(savedCodePage);
}

bool stdinIsTerminal() { return _isatty(_fileno(stdin)) != 0; }

int readKey(int timeoutMs) {
    if (!stdinIsTerminal()) {  // input piped from a file: just read the next byte
        int c = std::getchar();
        return c == EOF ? END_OF_INPUT : normalize(c);
    }
    const auto start = std::chrono::steady_clock::now();
    while (!_kbhit()) {
        if (timeoutMs >= 0) {
            auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
            if (waited.count() >= timeoutMs) return NONE;
        }
        Sleep(1);
    }
    int c = _getch();
    if (c == 0 || c == 224) {  // arrow keys arrive as a two-byte sequence
        switch (_getch()) {
            case 72: return UP;
            case 80: return DOWN;
            case 75: return LEFT;
            case 77: return RIGHT;
            default: return NONE;
        }
    }
    return normalize(c);
}

#else
// ---------------------------------------------------------------- POSIX

namespace {
termios savedTermios;
bool termiosSaved = false;

void restoreTerminal() {
    if (termiosSaved) tcsetattr(STDIN_FILENO, TCSAFLUSH, &savedTermios);
    const char restore[] = "\x1b[0m\x1b[?25h";
    if (write(STDOUT_FILENO, restore, sizeof restore - 1) < 0) {
        // nothing useful to do if the terminal is gone
    }
}

void onSignal(int sig) {  // Ctrl+C: put the terminal back before exiting
    restoreTerminal();
    _exit(128 + sig);
}

// Returns a byte, -1 at end of input, or -2 if the timeout expired.
int readByte(int timeoutMs) {
    pollfd fd{STDIN_FILENO, POLLIN, 0};
    if (poll(&fd, 1, timeoutMs) <= 0) return -2;
    unsigned char c;
    if (read(STDIN_FILENO, &c, 1) <= 0) return -1;
    return c;
}
}  // namespace

Session::Session(bool rawInput) : raw_(rawInput) {
    if (raw_ && isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &savedTermios) == 0) {
        termiosSaved = true;
        termios raw = savedTermios;
        raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);  // deliver keys immediately, don't echo them
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
        std::signal(SIGINT, onSignal);
        std::signal(SIGTERM, onSignal);
    }
    if (raw_) std::cout << HIDE_CURSOR << std::flush;
}

Session::~Session() {
    std::cout << RESET << SHOW_CURSOR << std::flush;
    if (termiosSaved) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &savedTermios);
        termiosSaved = false;
    }
}

bool stdinIsTerminal() { return isatty(STDIN_FILENO) != 0; }

int readKey(int timeoutMs) {
    int c = readByte(timeoutMs);
    if (c == -2) return NONE;
    if (c == -1) return END_OF_INPUT;
    if (c == 27) {  // either the Escape key or the start of an arrow-key sequence: ESC [ A
        int next = readByte(25);
        if (next == '[' || next == 'O') {
            switch (readByte(25)) {
                case 'A': return UP;
                case 'B': return DOWN;
                case 'C': return RIGHT;
                case 'D': return LEFT;
                default: return NONE;
            }
        }
        return ESCAPE;
    }
    return normalize(c);
}

#endif

}  // namespace term
