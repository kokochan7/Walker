Walker 2.0.1     |     Native x64 DLL for POEFixer SDK v6 and ImGui 19300

What's new in 2.0.1
- Added native 8-way WASD movement support (default input method) with angular
  hysteresis, atomic delta-diff W/A/S/D key updates, real hardware scan codes,
  guaranteed key release, and live direction indicator ([W], [WD], etc.) in the
  HUD and Diagnostics.
- Supports switching between "WASD (W / A / S / D)" and "Click to Move" directly
  in Settings -> Navigation & Pathfinding (persisted in Walker.ini).

What's new in 2.0.0
- Fixed the hold-to-run bugs that prevented Walker from sending input:
  * No longer auto-disarms on mouse clicks, Tab, focus transitions, hideout/town,
    area changes, loading pauses, or stalls. Only Emergency Stop (default F10) or
    unchecking "Enable Walker" disarms it.
  * Separate Menu Window (POEFixer 366+) no longer blocks input when the game
    window is in focus.
  * Real hardware scan codes (MapVirtualKeyW) + non-blocking key-hold duration
    (default 35 ms) replace 0 ms key taps so Path of Exile 2 reliably registers
    every cast and movement command.
  * Smooth continuous hold-to-move mode (for Click-to-Move) steers smoothly along
    the path without stuttering.
  * DPI-safe proportional coordinate scaling replaces strict client-size rejection.
  * No longer requires sibling AltRadar endgame.json or Map* area IDs to operate.
- Full POEFixer SDK v6 utilization & efficiency optimizations:
  * AreaGraph room discovery (enumerate_area_rooms with O(1) revision caching)
    plus AltRadar room_targets.json / endgame.json + built-in fallback patterns.
  * Hierarchical 2x2 coarse Weighted A* with corridor-centering clearance, O(1)
    generation-stamped hash reset, and automatic 1x1 fine fallback for narrow gaps.
  * Bulk terrain height grid caching (get_height_grid) with automatic Z-sign
    calibration and safe-box ray-clamping (eliminates "Route point outside view").
  * Smart multi-tier navigation (Auto: Boss -> Monsters -> Unexplored Frontier;
    Boss Rush Only; Clear & Explore; Combat Assist Only) + multi-candidate boss
    selection (no longer freezes on multiple matched boss tiles).
  * ActorAction casting awareness, ActiveSkill skill-bar cooldown awareness,
    EventsService area-change / detach hooks, Host Automation guard, UiService
    death-screen guard, RenderService Large Map / Minimap route overlay, and
    host-managed InfoWindow compact HUD (POEFixer 366+).
  * Full settings & hotkey persistence in Walker.ini / WalkerHotkeys.ini, with
    Space, Tilde (`), CapsLock, F1-F12, A-Z, 0-9, Numpad, and Mouse 3-5 support.

Installation
1. Exit POEFixer. Extract Walker.zip alongside Fixer.exe so the DLL is at
   Plugins\Walker\Walker.dll (or update via Plugins -> Add from GitHub).
2. Start POEFixer, enable Walker in Plugins, and confirm WALKER 2.0.1 in Settings.
3. Choose your In-game input method (WASD by default, or Click to Move), verify
   Primary spell (default Q), and Hold to run hotkey (default F8; Emergency stop F10).
4. Enter any combat area (map or campaign), focus the game, and hold F8 to run.
   Release F8 to stop immediately. Press F10 to disarm at any time.

Building from source
Requires PowerShell 7 + Windows x64 Clang/LLD (or Linux Clang/LLD targeting
x86_64-pc-windows-msvc) and ExamplePlugin-master headers:
  .\Source\Build.ps1 -ExampleRoot 'C:\path\ExamplePlugin-master' -LlvmDir 'C:\path\llvm'
Shared Universal CRT heap imports (api-ms-win-crt-heap-l1-1-0.dll, zero msvcrt.dll)
are verified by Source\VerifyHeap.ps1.
