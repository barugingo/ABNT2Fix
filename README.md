# ABNT2Fix (Skyrim AE) - untested first version

## Build (Windows)
Needs Visual Studio 2022 (C++ workload), Git and vcpkg with VCPKG_ROOT set.
In "x64 Native Tools Command Prompt for VS 2022", from the folder that holds ABNT2Fix:

    git clone https://github.com/CharmedBaryon/CommonLibSSE-NG
    set COMMONLIB_SSE_FOLDER=%CD%\CommonLibSSE-NG
    cd ABNT2Fix
    cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
    cmake --build build --config Release

## Install
Copy build\Release\ABNT2Fix.dll to Data\SKSE\Plugins (or zip it as SKSE\Plugins\ABNT2Fix.dll
and add it in your mod manager). Requires SKSE64, Address Library and SKSE Menu Framework.

## Test
1. Check Documents\My Games\Skyrim Special Edition\SKSE\ABNT2Fix.log.
2. Open the menu (F1 by default) > ABNT2 Keyboard Fix > enable logging.
3. In the console type: ç Ç á ã ê ' " / ? and the numpad comma/dot.
4. Press Home, End, Insert, Delete and the arrows, then numpad keys with Num Lock on.
5. Turn logging off.

## Limits
- If Media Keys Fix (with DisableDeadKeys) or another mod patches the same text call, the text hook
  stays off and the log says so. Test with such mods disabled.
- The key names shown by other mods' menus are not changed.

## Credits
- Text call-site IDs/offsets: Media Keys Fix by Emerson Pinter (LGPL-3.0), github.com/epinter/MediaKeysFix
- SKSEMenuFramework.h: SKSE Menu Framework (MIT), license in include/
- CommonLibSSE-NG (MIT)
