Walker 2.2.0     |     Native x64 DLL for POEFixer SDK v6 and ImGui 19300

What's new in 2.2.0
- Auto-Interact (Chests, Shrines, Effigies, Supplies, Pots, etc.):
  * Automatically detects and clicks nearby Shrines, unopened Chests, Strongboxes,
    Supplies, Caches, Pots/Urns/Breakables, Effigies, Altars, and Azmeri Wisps
    when in range (configurable 10-60 cells, per-category toggles in Settings).
  * Verifies live SDK component state (Chest, Shrine, Targetable, Transitionable)
    so already-opened chests, used shrines, untargetable props, Portals, Waypoints,
    NPCs, and Ground Effect hazards are always safely skipped.
  * Supports Left Click (default) or a custom Interact keyboard binding, steps
    closer when an object is slightly out of click reach, includes a 60s anti-stuck
    ignore table, and displays a gold diamond marker + "INTERACTING" HUD status.
- Fixed HUD & Settings gibberish hotkey text when rebinding Toggle-to-run / Stop
  to Mouse 4, Mouse 5, Middle Click, Space, Shift, Tilde, or CapsLock:
  Hotkeys::label now always populates the caller buffer instead of leaving it
  uninitialized.

What's new in 2.1.0
- Toggle-to-run (default): press your Run hotkey (default F8) once to start
  running and press it again to stop immediately. (Hold-to-run remains available
  in Settings -> Navigation & Pathfinding.) Automatically stops on Emergency Stop
  (F10), entering town/hideout, player death, or game detach.
- Active Kiting & Ground Effect Synergy:
  * While casting skills, evaluates 8 walkable directions to create distance from
    nearby enemies without backing into walls or corners.
  * In WASD mode, continuously kites with W/A/S/D while aiming & casting skills
    on the move; in Click-to-Move mode, stutter-steps between casts.
  * Reads SDK GroundEffect components (read_ground_effect + DeliriumBomb) to
    avoid damaging ground effects (ignoring friendly Consecrated Ground), steers
    around ground hazards during navigation, and draws warning rings on screen.
- Auto Dodge Roll (default Space, configurable):
  * Reactively Dodge Rolls in the safest open escape direction when taking HP+ES
    burst damage, standing inside a damaging Ground Effect, facing an incoming
    telegraphed attack (via enemy ActorAction), or being crowded/rushed by a boss.
  * Configurable Dodge Roll hotkey, cooldown, burst damage %, and per-trigger
    toggles, all persisted in Walker.ini.

What's new in 2.0.1
- Added native 8-way WASD movement support (default input method) with angular
  hysteresis, atomic delta-diff W/A/S/D key updates, real hardware scan codes,
  guaranteed key release, and live direction indicator ([W], [WD], etc.) in the
  HUD and Diagnostics.
- Supports switching between "WASD (W / A / S / D)" and "Click to Move" directly
  in Settings -> Navigation & Pathfinding (persisted in Walker.ini).

What's new in 2.0.0
- Fixed the hold-to-run bugs that prevented Walker from sending input (no more
  hair-trigger auto-disarm, Separate Menu Window compatibility, real scan codes
  + key-hold duration, DPI-safe scaling, no AltRadar/Map* hard-locks).
- Full POEFixer SDK v6 utilization: AreaGraph rooms, hierarchical 2x2 coarse A*
  with 1x1 fine fallback, bulk height-grid cache, ActorAction & ActiveSkill
  awareness, EventsService, Host Automation & death_screen guards, Large Map /
  Minimap route overlay, and host-managed InfoWindow HUD.

Installation
1. Exit POEFixer. Update via Plugins -> Plugin Manager / Add from GitHub, or
   extract Walker.zip alongside Fixer.exe so the DLL is at Plugins\Walker\Walker.dll.
2. Start POEFixer, enable Walker in Plugins, and confirm WALKER 2.2.0 in Settings.
3. Choose WASD (default) or Click to Move, verify Primary spell (default Q),
   Toggle to run (default F8), Emergency stop (default F10), Dodge Roll (Space),
   and Auto-Interact categories.
4. Enter any combat area, focus the game, and press F8 (or your custom hotkey) to
   toggle Walker ON/OFF.

Building from source
Requires PowerShell 7 + Windows x64 Clang/LLD (or Linux Clang/LLD targeting
x86_64-pc-windows-msvc) and ExamplePlugin-master headers:
  .\Source\Build.ps1 -ExampleRoot 'C:\path\ExamplePlugin-master' -LlvmDir 'C:\path\llvm'
Shared Universal CRT heap imports (api-ms-win-crt-heap-l1-1-0.dll, zero msvcrt.dll)
are verified by Source\VerifyHeap.ps1.
