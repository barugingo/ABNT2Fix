#pragma once
// Plain types only: shared by the CommonLib, Win32 and menu translation units.
#include <atomic>
#include <cstdint>

struct Settings {
    std::atomic<bool> fixText{ true };
    std::atomic<bool> fixNavKeys{ true };
    std::atomic<bool> forceAbnt2{ false };
    std::atomic<bool> logKeys{ false };
    std::atomic<bool> fixNames{ true };
    std::atomic<int> iconStyle{ 0 };  // 0 automatic, 1 vanilla, 2 Vel'dun
};

struct Status {
    std::atomic<bool> textHook{ false };
    std::atomic<std::uint32_t> lastScan{ 0 };       // last code passed to the text hook
    std::atomic<std::uint32_t> lastChar{ 0 };       // last character produced
    std::atomic<std::uint32_t> lastButton{ 0 };     // last keyboard code sent by the game
    std::atomic<std::uint32_t> lastFixed{ 0 };      // same key after correction
};

inline Settings g_settings;
inline Status g_status;

// Implemented in Keyboard.cpp
namespace Keyboard {
    void LoadSettings();
    void SaveSettings();
    bool IsBrazilianLayout();
    // Returns 1 and writes one UTF-16 unit to out, 0 for no character (including a pending dead key).
    int Translate(std::uint32_t scanCode, wchar_t* out, int outSize);
    // Returns the DirectInput code the key really has.
    std::uint32_t CorrectNavKey(std::uint32_t code, bool down, bool up);
}

// Implemented in Menu.cpp
namespace Menu {
    void Register();
}

// Implemented in Icons.cpp
namespace Icons {
    void Register();
}

// Implemented in Plugin.cpp
void LogLine(const char* text);
