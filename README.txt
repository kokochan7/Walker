Walker 1.0.3     |     Native x64 DLL for PoeFixer SDK v6 and ImGui 19300

Upgrading after a crash
Close PoeFixer, then extract Walker.zip beside Fixer.exe and replace
Plugins\Walker\Walker.dll. Confirm WALKER 1.0.3 in settings.

The 1.0.2 crash report showed a heap failure while drawing overlay text.
Walker now displays status in settings and skips the marker if it would
need to grow the foreground draw buffers. Input pauses while settings
are visible. Check the controls with input disabled first.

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
3. Leave input off and check Last status in settings. When the menu is closed,
   an orange crosshair indicates a spell target and mint indicates movement.
   The marker appears only when the host foreground layer has space, so its
   absence does not mean input is off. Verify bindings and positions first.
   Do not run another aiming tool at the same time.

Controls
The default primary spell is Q. The optional second spell alternates with it.
Bind T to Move only in the game or choose your existing movement key inside
Walker. All three bindings must be distinct. Defaults are a 65-cell
combat radius, 450 ms cast interval and 220 ms movement interval.
Click Hold to run (default F8) or Emergency stop (default F10), then press
a new key. Use F1-F12, A-Z, a number, a keypad digit or mouse button 3-5.
Esc cancels. Use different keys for all actions. Avoid other game and
PoeFixer shortcuts. Changing a binding disarms input.
Save hotkeys remembers the two controls in Plugins\Walker\WalkerHotkeys.ini.
Reset hotkeys restores F8 and F10. Click Save hotkeys to keep the reset.
Other settings are session-only. Input always starts off.

In an authorized environment, check Enable input for this session and
close the menu. Leave the run key up briefly, then hold it to run. Release
to stop sending new commands. Emergency stop disarms until you re-enable
input. A prior command can still finish. Walker also disarms on focus loss,
area changes, blocked input or stalled movement. Release the run key before
chat, menus, panels, portals and transitions. Walker cannot identify every
game panel. Do not leave it unattended.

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
changing Q to R and back, then 100 additional selections. Tests also covered
the session checkbox, changing and saving both keys, rejecting conflicts,
reloading with input off and skipping full overlay buffers. See Checks.txt.
No live gameplay or Windows input was tested.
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
