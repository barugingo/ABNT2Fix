// Shows keycaps for keys the Controls menu has no picture for. No game or mod file is changed:
// the menu's script function is wrapped in memory each time the journal opens.
#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

#include <cctype>
#include <filesystem>
#include <fstream>

#include "Shared.h"

namespace {
    bool g_veldun = false;

    // Vel'dun ships Dear Diary DM with "sVersion = Vel'dun x" in its config file.
    bool DetectVeldun() {
        std::ifstream file("Data/Interface/deardiary_dm/config.txt");
        std::string line;
        while (std::getline(file, line)) {
            if (line.starts_with("sVersion") && line.find("Vel'dun") != std::string::npos) return true;
        }
        return false;
    }

    struct KeyIcon {
        const char* name;  // the name given to the key in Plugin.cpp
        const char* file;
        int themedFrame;   // keycap the theme already has (frame = key code), or 0
    };
    constexpr KeyIcon kIcons[] = {
        { "\u00B4 `", "1a", 0 },
        { "~ ^", "28", 0 },
        { "\u00C7", "27", 0 },
        { "Num /", "b5", 181 },
    };

    class SetButtonName : public RE::GFxFunctionHandler {
    public:
        void Call(Params& a_params) override {
            auto* self = a_params.thisPtr;
            auto* movie = a_params.movie;
            if (!self || !movie || a_params.argCount < 1) return;

            const KeyIcon* icon = nullptr;
            if (a_params.args[0].IsString()) {
                const std::string_view name = a_params.args[0].GetString();
                for (const auto& entry : kIcons) {
                    if (name == entry.name) icon = &entry;
                }
            }

            // List rows are reused, so always clear a keycap left over from another key.
            RE::GFxValue holder;
            const bool hasHolder = self->GetMember("abnt2Icon", &holder) && holder.IsDisplayObject();

            if (!icon) {
                if (hasHolder) holder.SetMember("_visible", RE::GFxValue(false));
                self->Invoke("abnt2Original", nullptr, a_params.args, a_params.argCount);
                return;
            }

            // Let the menu draw an ordinary key first, to get the size and position it uses.
            RE::GFxValue reference("q");
            self->Invoke("abnt2Original", nullptr, &reference, 1);

            RE::GFxValue art, background, bounds;
            if (!self->GetMember("buttonArt0", &art) || !self->GetMember("background", &background)) return;
            if (!art.Invoke("getBounds", &bounds, self, 1) || !bounds.IsObject()) return;

            RE::GFxValue xMin, yMin;
            bounds.GetMember("xMin", &xMin);
            bounds.GetMember("yMin", &yMin);
            if (!xMin.IsNumber() || !yMin.IsNumber()) return;

            if (g_veldun && icon->themedFrame) {
                if (hasHolder) holder.SetMember("_visible", RE::GFxValue(false));
                RE::GFxValue frame(static_cast<double>(icon->themedFrame));
                art.Invoke("gotoAndStop", nullptr, &frame, 1);
                RE::GFxValue width;
                if (art.GetMember("_width", &width)) background.SetMember("_width", width);
                return;
            }
            art.SetMember("_visible", RE::GFxValue(false));

            if (!hasHolder && !self->CreateEmptyMovieClip(&holder, "abnt2Icon", 9000)) return;

            const std::string path = std::string("ABNT2Fix/") + (g_veldun ? "veldun_" : "vanilla_") +
                                     icon->file + ".swf";
            constexpr double kSize = 26.0;  // our drawings, same size as the Vel'dun keycaps

            RE::GFxValue loaded;
            if (!holder.GetMember("abnt2Path", &loaded) || !loaded.IsString() || path != loaded.GetString()) {
                RE::GFxValue picture;
                if (!holder.CreateEmptyMovieClip(&picture, "art", 1)) return;
                RE::GFxValue url;
                movie->CreateString(&url, path.c_str());
                picture.Invoke("loadMovie", nullptr, &url, 1);
                holder.SetMember("abnt2Path", url);
            }
            holder.SetMember("_x", xMin);
            holder.SetMember("_y", yMin);
            holder.SetMember("_visible", RE::GFxValue(true));
            background.SetMember("_width", RE::GFxValue(kSize));
        }
    };

    void Patch() {
        auto* ui = RE::UI::GetSingleton();
        const auto menu = ui ? ui->GetMenu(RE::JournalMenu::MENU_NAME) : nullptr;
        auto* movie = menu ? menu->uiMovie.get() : nullptr;
        if (!movie) return;

        RE::GFxValue proto, original;
        if (!movie->GetVariable(&proto, "_global.InputMappingArt.prototype") || !proto.IsObject() ||
            !proto.GetMember("setButtonName", &original)) {
            SKSE::log::warn("Key icons: this journal menu has no InputMappingArt; using text names.");
            return;
        }
        if (proto.HasMember("abnt2Original")) return;

        const int style = g_settings.iconStyle;
        g_veldun = style == 2 || (style == 0 && DetectVeldun());

        static auto handler = RE::make_gptr<SetButtonName>();
        RE::GFxValue function;
        movie->CreateFunction(&function, handler.get());
        proto.SetMember("abnt2Original", original);
        proto.SetMember("setButtonName", function);
        SKSE::log::info("Key icons: {} style", g_veldun ? "Vel'dun" : "vanilla");
    }

    class MenuWatcher : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
    public:
        RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event,
            RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
            if (event && event->opening && event->menuName == RE::JournalMenu::MENU_NAME) Patch();
            return RE::BSEventNotifyControl::kContinue;
        }
    };
}

void Icons::Register() {
    static MenuWatcher watcher;
    if (auto* ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(&watcher);
}
