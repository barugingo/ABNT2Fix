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
            Menu::Register();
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
