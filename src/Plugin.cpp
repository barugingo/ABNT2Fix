#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

#include <spdlog/sinks/basic_file_sink.h>

#include "Shared.h"

void LogLine(const char* text) { SKSE::log::info("{}", text); }

namespace {
    // Text: the game's call to the Windows ToUnicode function.
    // Call-site IDs and offsets are those used by Media Keys Fix (Emerson Pinter, LGPL-3.0).
    using ToUnicode_t = int (*)(std::uint32_t, std::uint32_t, const std::uint8_t*, wchar_t*, int, std::uint32_t);
    ToUnicode_t g_originalToUnicode = nullptr;

    int HookToUnicode(std::uint32_t vk, std::uint32_t scan, const std::uint8_t* state, wchar_t* out,
        int outSize, std::uint32_t flags) {
        // Backspace, Enter, Tab and Escape stay with the game.
        const bool control = scan == 0x01 || scan == 0x0E || scan == 0x0F || scan == 0x1C || scan == 0x9C;
        if (!g_settings.fixText || control) {
            return g_originalToUnicode(vk, scan, state, out, outSize, flags);
        }
        return Keyboard::Translate(scan, out, outSize);
    }

    void InstallTextHook() {
        const auto site = REL::RelocationID(67472, 68782).address() + REL::Relocate(0x20D, 0x2CB);
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(site);
        // Expect: call [rip+x] (FF 15), cmp eax,1 (83 F8 01)
        if (bytes[0] != 0xFF || bytes[1] != 0x15 || bytes[6] != 0x83 || bytes[7] != 0xF8 || bytes[8] != 0x01) {
            SKSE::log::error("Text hook not installed: unexpected code at the call site "
                             "(different game version, or another mod patched it).");
            return;
        }
        const auto slot = SKSE::GetTrampoline().write_call<6>(site, HookToUnicode);
        g_originalToUnicode = *reinterpret_cast<ToUnicode_t*>(slot);
        g_status.textHook = true;
    }

    // Key names: the Controls menu picks its key picture by the key's name, and the game
    // assigns names by US position. Unknown names are shown as plain text.
    struct KeyName {
        std::uint32_t code;    // key to rename
        std::uint32_t from;    // borrow this key's original name (and picture), or 0
        const char* text;      // otherwise show this text
    };
    constexpr KeyName kKeyNames[] = {
        { 0x1A, 0, "\u00B4 `" },  { 0x1B, 0x1A, nullptr },  { 0x28, 0, "~ ^" },
        { 0x2B, 0x1B, nullptr },  { 0x27, 0, "\u00C7" },      { 0x35, 0x27, nullptr },
        { 0x73, 0x35, nullptr },  { 0x56, 0x2B, nullptr },  { 0xB5, 0, "Num /" },
    };

    void SyncKeyNames() {
        static RE::BSFixedString originals[std::size(kKeyNames)];
        static bool saved = false;
        static bool applied = false;

        const bool wanted = g_settings.fixNames && Keyboard::IsBrazilianLayout();
        if (wanted == applied) return;

        auto* manager = RE::BSInputDeviceManager::GetSingleton();
        RE::BSInputDevice* keyboard = manager ? manager->GetKeyboard() : nullptr;
        if (!keyboard) return;
        auto& buttons = keyboard->GetRuntimeData().deviceButtons;

        const auto find = [&](std::uint32_t code) -> RE::BSInputDevice::InputButton* {
            const auto it = buttons.find(code);
            return it != buttons.end() ? it->second : nullptr;
        };

        // Save every original first, because keys borrow each other's names.
        if (!saved) {
            for (std::size_t i = 0; i < std::size(kKeyNames); ++i) {
                if (const auto* button = find(kKeyNames[i].code)) originals[i] = button->name;
            }
            saved = true;
        }

        for (std::size_t i = 0; i < std::size(kKeyNames); ++i) {
            const auto& entry = kKeyNames[i];
            auto* button = find(entry.code);
            if (!button) continue;

            RE::BSFixedString name = originals[i];
            if (wanted && entry.text) {
                name = entry.text;
            } else if (wanted) {
                for (std::size_t j = 0; j < std::size(kKeyNames); ++j) {
                    if (kKeyNames[j].code == entry.from) name = originals[j];
                }
            }
            SKSE::log::info("key 0x{:02X}: '{}' -> '{}'", entry.code, button->name.c_str(), name.c_str());
            button->name = name;
        }
        applied = wanted;
    }

    // Buttons: correct the key code before menus and controls see the event.
    struct DispatchHook {
        static void thunk(RE::BSTEventSource<RE::InputEvent*>* source, RE::InputEvent* const* events) {
            if (g_settings.fixNavKeys && events) {
                for (auto* event = *events; event; event = event->next) {
                    if (event->GetDevice() != RE::INPUT_DEVICE::kKeyboard) continue;
                    auto* button = event->AsButtonEvent();
                    if (!button) continue;
                    const auto code = Keyboard::CorrectNavKey(button->idCode, button->IsDown(), button->IsUp());
                    if (code != button->idCode) {
                        button->idCode = code;
                        // Drop the action that was bound to the numpad key and look up the real one.
                        const auto* controls = RE::ControlMap::GetSingleton();
                        const auto name = controls ? controls->GetUserEventName(code, RE::INPUT_DEVICE::kKeyboard) : std::string_view{};
                        button->userEvent = RE::BSFixedString(std::string(name).c_str());
                    }
                }
            }
            SyncKeyNames();
            func(source, events);
        }
        static inline REL::Relocation<decltype(thunk)> func;
    };

    void SetupLog() {
        auto folder = SKSE::log::log_directory();
        if (!folder) return;
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>((*folder / "ABNT2Fix.log").string(), true);
        auto log = std::make_shared<spdlog::logger>("log", std::move(sink));
        log->flush_on(spdlog::level::info);
        spdlog::set_default_logger(std::move(log));
    }

    void OnMessage(SKSE::MessagingInterface::Message* message) {
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            // Late on purpose, so other plugins have already applied their patches.
            InstallTextHook();
            SyncKeyNames();
            Menu::Register();
            Icons::Register();
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse, { .log = false, .trampoline = true, .trampolineSize = 64 });
    SetupLog();
    Keyboard::LoadSettings();
    SKSE::log::info("Game version {}", REL::Module::get().version().string());

    // Only patch if there really is a call instruction (E8) at the expected place.
    REL::Relocation<std::uintptr_t> dispatch{ REL::RelocationID(67315, 68617), 0x7B };
    if (*reinterpret_cast<const std::uint8_t*>(dispatch.address()) == 0xE8) {
        DispatchHook::func = SKSE::GetTrampoline().write_call<5>(dispatch.address(), DispatchHook::thunk);
    } else {
        SKSE::log::error("Button hook not installed: unexpected code at the call site. Home/Insert fix is off.");
    }

    SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
    SKSE::log::info("ABNT2Fix loaded");
    return true;
}
