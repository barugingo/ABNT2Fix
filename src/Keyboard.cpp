#include <windows.h>

#include <cstdio>
#include <iterator>
#include <string>

#include "Shared.h"

namespace {
    constexpr const wchar_t* kIni = L".\\Data\\SKSE\\Plugins\\ABNT2Fix.ini";

    bool Read(const wchar_t* key, bool fallback) {
        return GetPrivateProfileIntW(L"General", key, fallback, kIni) != 0;
    }
    void Write(const wchar_t* key, bool value) {
        WritePrivateProfileStringW(L"General", key, value ? L"1" : L"0", kIni);
    }

    bool Down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

    HKL Layout() {
        if (g_settings.forceAbnt2) {
            // 00010416 = Portuguese (Brazil ABNT2)
            static HKL abnt2 = LoadKeyboardLayoutW(L"00010416", KLF_NOTELLSHELL);
            if (abnt2) return abnt2;
        }
        return GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr));
    }

    // DirectInput marks extended keys with bit 7; Windows expects an 0xE0 prefix instead.
    UINT VirtualKey(std::uint32_t dik, HKL layout) {
        if ((GetKeyState(VK_NUMLOCK) & 1) != 0) {
            // Number pad 7 8 9 - 4 5 6 + 1 2 3 0 . (codes 0x47..0x53)
            constexpr UINT pad[] = { VK_NUMPAD7, VK_NUMPAD8, VK_NUMPAD9, VK_SUBTRACT, VK_NUMPAD4,
                VK_NUMPAD5, VK_NUMPAD6, VK_ADD, VK_NUMPAD1, VK_NUMPAD2, VK_NUMPAD3, VK_NUMPAD0,
                VK_DECIMAL };
            if (dik >= 0x47 && dik <= 0x53) return pad[dik - 0x47];
        }
        const UINT scan = (dik & 0x80) ? (0xE000u | (dik & 0x7F)) : dik;
        return MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, layout);
    }

    struct NavKey {
        std::uint32_t wrong;  // numpad code the game may report
        std::uint32_t right;  // real DirectInput code
        int vk;               // Windows key that tells them apart
    };
    constexpr NavKey kNav[] = {
        { 0x47, 0xC7, VK_HOME },  { 0x48, 0xC8, VK_UP },     { 0x49, 0xC9, VK_PRIOR },
        { 0x4B, 0xCB, VK_LEFT },  { 0x4D, 0xCD, VK_RIGHT },  { 0x4F, 0xCF, VK_END },
        { 0x50, 0xD0, VK_DOWN },  { 0x51, 0xD1, VK_NEXT },   { 0x52, 0xD2, VK_INSERT },
        { 0x53, 0xD3, VK_DELETE },
    };
    bool g_remapped[std::size(kNav)]{};
}

void Keyboard::LoadSettings() {
    g_settings.fixText = Read(L"FixText", true);
    g_settings.fixNavKeys = Read(L"FixNavKeys", true);
    g_settings.forceAbnt2 = Read(L"ForceABNT2", false);
    g_settings.logKeys = Read(L"LogKeys", false);
    g_settings.fixNames = Read(L"FixKeyNames", true);
    g_settings.iconStyle = static_cast<int>(GetPrivateProfileIntW(L"General", L"IconStyle", 0, kIni));
}

void Keyboard::SaveSettings() {
    Write(L"FixText", g_settings.fixText);
    Write(L"FixNavKeys", g_settings.fixNavKeys);
    Write(L"ForceABNT2", g_settings.forceAbnt2);
    Write(L"LogKeys", g_settings.logKeys);
    Write(L"FixKeyNames", g_settings.fixNames);
    WritePrivateProfileStringW(L"General", L"IconStyle", std::to_wstring(g_settings.iconStyle.load()).c_str(), kIni);
}

bool Keyboard::IsBrazilianLayout() {
    // 0x0416 = Portuguese (Brazil)
    return (reinterpret_cast<std::uintptr_t>(Layout()) & 0xFFFF) == 0x0416;
}

int Keyboard::Translate(std::uint32_t scanCode, wchar_t* out, int outSize) {
    if (!out || outSize < 1) return 0;

    const HKL layout = Layout();
    const UINT vk = VirtualKey(scanCode, layout);

    BYTE state[256]{};
    for (int key : { VK_SHIFT, VK_LSHIFT, VK_RSHIFT, VK_CONTROL, VK_LCONTROL, VK_RCONTROL,
             VK_MENU, VK_LMENU, VK_RMENU }) {
        if (Down(key)) state[key] = 0x80;
    }
    if (GetKeyState(VK_CAPITAL) & 1) state[VK_CAPITAL] = 0x01;
    if (GetKeyState(VK_NUMLOCK) & 1) state[VK_NUMLOCK] = 0x01;

    // Flag 0 keeps Windows' dead-key state, so ´ + a gives á and ~ + a gives ã.
    wchar_t buffer[8]{};
    const int count = ToUnicodeEx(vk, scanCode & 0x7F, state, buffer, 8, 0, layout);

    g_status.lastScan = scanCode;
    if (count <= 0) {
        g_status.lastChar = 0;
        return 0;  // no character, or a dead key waiting for the next one
    }
    // If the pair does not combine, Windows returns accent + letter. The game takes one, so keep the letter.
    out[0] = buffer[count - 1];
    g_status.lastChar = out[0];

    if (g_settings.logKeys) {
        char line[96];
        std::snprintf(line, sizeof(line), "text: scan=0x%02X vk=0x%02X char=U+%04X",
            scanCode, vk, static_cast<unsigned>(out[0]));
        LogLine(line);
    }
    return 1;
}

std::uint32_t Keyboard::CorrectNavKey(std::uint32_t code, bool down, bool up) {
    std::uint32_t result = code;
    for (std::size_t i = 0; i < std::size(kNav); ++i) {
        if (code != kNav[i].wrong) continue;
        // Decide on press and remember it, because the key is no longer down on release.
        if (down) g_remapped[i] = Down(kNav[i].vk);
        if (g_remapped[i]) result = kNav[i].right;
        if (up) g_remapped[i] = false;
        break;
    }
    if (down) {
        g_status.lastButton = code;
        g_status.lastFixed = result;
        if (g_settings.logKeys) {
            char line[64];
            std::snprintf(line, sizeof(line), "button: game=0x%02X fixed=0x%02X", code, result);
            LogLine(line);
        }
    }
    return result;
}
