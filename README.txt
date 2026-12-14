Walker 1.0.2     |     Native x64 DLL for PoeFixer SDK v6 and ImGui 19300

Upgrading from 1.0.1 after a crash
Close PoeFixer before replacing the DLL. If it crashes on startup, move the
old Plugins\Walker folder outside Plugins and extract the new Walker.zip
beside Fixer.exe. Confirm the settings header says WALKER 1.0.2 before
changing the primary spell. Keep input off during that check.

This Windows x64 C++ build uses the same Universal CRT heap API as PoeFixer.
Version 1.0.1 used the legacy CRT when resizing shared ImGui buffers. The
new build rejects that dependency and includes x64 unwind information.

Installation
In PoeFixer, open Plugins, then Add from GitHub. Enter the repository URL
https://github.com/kokochan7/Walker
PoeFixer checks the latest published release for an asset named Walker.zip.
If you manually installed the previous RadarGuide build, disable it first
so the two versions cannot both send input.

Manual installation
1. Exit PoeFixer. Download Walker.zip from the latest release or the root
   of this repository. Extract it alongside Fixer.exe. Check that the DLL is
   Plugins\Walker\Walker.dll and that Plugins\AltRadar\AltRadar.dll exists.
   Leave your existing AltRadar settings in place. No companion, color
   profile, .NET runtime or screen capture is used.
2. Restart PoeFixer and enable Walker in Plugins. Open its settings.
   The rules count should be 86 with the supplied installation's original
   endgame.json. Use Reload AltRadar rules after changing those rules.
3. Start in preview. On a supported map the small overlay shows the decision.
   The ring is orange for a spell target or mint for the next movement point.
   Verify the positions and bindings before enabling any input. Do not run
   another aiming tool at the same time.

Controls
The default primary spell is Q. The optional second spell alternates with it.
Bind T to Move only in the game or choose your existing movement key inside
Walker. All three bindings must be distinct. Defaults are a 65-cell
combat radius, 450 ms cast interval and 220 ms movement interval.
To enable input in an authorized environment, check Enable input, close the
PoeFixer menu, release F8 and then hold F8. Release to stop new commands.
F10 disarms. A prior command may still finish. The plugin also disarms on
focus loss, zone changes, blocked input or stalled movement. Preferences are
session-only. Release F8 before chat, menus, panels, portals and transitions.
This plugin does not identify every game panel. Do not leave it unattended.

How it works
Walker reads the existing AltRadar config\targets\endgame.json through
the sibling plugin directory. It matches enabled Boss patterns to the host's
terrain entries. It has its own A* planner and does not call private AltRadar
functions. An endgame boss checkpoint entity can also supply the destination.
No large map needs to be visible. No writes are made to game memory or
AltRadar files. Aim uses Windows mouse movement plus key taps via SendInput.
Input is disabled by default. It requires prior written approval from
Grinding Gear Games under section 7 of the Path of Exile terms.
https://www.pathofexile.com/legal/terms-of-use-and-privacy-policy

Limitations
The area ID must begin with Map. A rule count is not a count of tested maps.
Not every host publishes .tdtx tiles, and an unloaded checkpoint may be
unavailable. If no unambiguous destination is known, walking waits. Nearby
combat can still operate on a supported map. The planner uses a static copy
of the area's packed walkability grid, with limited search memory. It cannot
operate switches or portals, cross disconnected levels, assess hazards, or
confirm boss kills. Movement stops near the destination. Terrain clearance
is an estimate of spell visibility. Enemy selection requires valid life,
positioned and targetable data from PoeFixer. Casting uses fixed intervals
and cannot guarantee cooldown, mana or skill availability.

Verification and source
The DLL was loaded and exercised offline using a simulated SDK host, including
switching between menu and overlay contexts, growing host buffers and
changing Q to R and back, then 100 additional selections. Checks.txt records
the results. No live gameplay or Windows input was tested.
Source uses PluginAbi.h, the SDK v6 virtual lifecycle order and the supplied
ImGui sources. Rebuild with PowerShell 7, Windows x64 Clang and LLD (tested
with LLVM 22). Supply paths to the extracted ExamplePlugin-master folder
and the LLVM directory containing clang.exe, lld.exe and llvm-readobj.exe.
  .\Source\Build.ps1 -ExampleRoot 'C:\path\ExamplePlugin-master' -LlvmDir 'C:\path\llvm'
Add -FixerRoot 'C:\path\PoeFixer' for the offline test suite against the
original 86-rule config. Run from a writable build folder. Build output is
Source\release\Plugins\Walker\Walker.dll. The included minimal
declarations in Source\inc are for this freestanding x64 build only.
To remove the plugin, close PoeFixer and remove its Walker folder.
