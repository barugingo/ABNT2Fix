#include <atomic>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <format>
#include <string>

namespace RE { class InputEvent; }
#include "SKSEMenuFramework.h"
#include "Shared.h"

namespace {
    bool Toggle(const char* label, std::atomic<bool>& setting) {
        bool value = setting;
        if (!ImGuiMCP::Checkbox(label, &value)) return false;
        setting = value;
        Keyboard::SaveSettings();
        return true;
    }

    void __stdcall Render() {
        Toggle("Type using the Windows layout (accents, c-cedilla)", g_settings.fixText);
        Toggle("Fix Home / End / Insert / Delete / arrows", g_settings.fixNavKeys);
        Toggle("Always use ABNT2, whatever Windows is set to", g_settings.forceAbnt2);
        Toggle("Show ABNT2 key names in the Controls menu", g_settings.fixNames);
        Toggle("Write key presses to the log", g_settings.logKeys);

        ImGuiMCP::Text("Key icons (reopen the journal to apply):");
        const char* styles[] = { "Detect automatically", "Vanilla", "Vel'dun" };
        for (int i = 0; i < 3; ++i) {
            if (ImGuiMCP::RadioButton(styles[i], g_settings.iconStyle == i)) {
                g_settings.iconStyle = i;
                Keyboard::SaveSettings();
            }
        }
        ImGuiMCP::TextWrapped("Turn logging off after testing: it records what you type.");

        ImGuiMCP::Separator();
        ImGuiMCP::Text("Text hook: %s", g_status.textHook ? "installed" : "NOT installed (see ABNT2Fix.log)");
        ImGuiMCP::Text("Last text key: code 0x%02X, character U+%04X",
            g_status.lastScan.load(), g_status.lastChar.load());
        ImGuiMCP::Text("Last button: game sent 0x%02X, used 0x%02X",
            g_status.lastButton.load(), g_status.lastFixed.load());
    }
}

void Menu::Register() {
    if (!SKSEMenuFramework::IsInstalled()) {
        LogLine("SKSE Menu Framework not found: use ABNT2Fix.ini instead.");
        return;
    }
    SKSEMenuFramework::SetSection("ABNT2 Keyboard Fix");
    SKSEMenuFramework::AddSectionItem("Settings", Render);
}
