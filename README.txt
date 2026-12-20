Walker 4.0.8     |     Native x64 DLL for POEFixer SDK v6 and ImGui 19300

What's new in 4.0.8
- Fixed chest, Supplies and Essence aim height calibration by auto-detecting
  whether +Z or -Z projects upward on screen, preventing aim points from
  dropping below the chest under negative-Z-up projections.
- Expanded hover probing from 3 repeated vertical points to 6 distinct points
  covering the chest body, upper lid, floating SUPPLIES label above the chest,
  base and left/right offsets, while keeping hover reach steady (14 cells for
  the first 4 probes) so large Supplies prop footprints do not interrupt
  probing.
- Windows tests under Wine verified negative-Z-up projection calibration and
  all 6 distinct probe points on Supplies. Live gameplay is untested.

What's new in 4.0.7
- The Walker HUD and overlay visuals (range rings, map route, and world
  markers) now hide automatically when you alt-tab out of Path of Exile 2 or
  minimize the game window, and reappear when you return to the game.
- Windows tests under Wine verified foreground visibility, hiding on alt-tab
  and minimize, and restoring when returning to the game. Live gameplay is
  untested.

What's new in 4.0.6
- Auto now explores the full map, clears non-boss monster packs and completes
  enabled map encounters outside the boss area before heading to the boss.
  Distant encounter approaches allow up to 25 seconds while making progress
  (still aborting after 2 seconds if stalled) and track up to 24 candidates.
- Delirium Mirrors now walk all the way onto the mirror (within 4 cells) and
  stand on it for 1.2 seconds (or until the mirror disappears) to activate,
  re-approaching automatically if displaced during activation.
- Improved attack evasion: monitors up to 16 hostile actors (prioritizing
  bosses then elites), catches projectiles aimed short or past the player
  along the cast line, detects wider boss slams (26c) and close non-elite
  attacks (12c), penalizes dodging into projectile corridors or toward the
  attacker, permits dodge rolls in medium corridors (9c+), and triggers
  evasive retreats when swarmed (3+ close enemies) or at low HP+ES (<45%).
- Windows tests under Wine covered full-map exploration before boss, Delirium
  Mirror dwell activation, expanded attack evasion and 29 simulated input
  checks. Live gameplay is untested.

What's new in 4.0.5
- Walker checks up to 12 hostile actors within 80 cells for incoming casts,
  including enemies outside your attack range. Bosses get priority in crowds.
- Walker sidesteps aimed attacks, backs away from close slams and checks the
  escape path for ground effects. It prefers to leave overlapping hazards.
  If no clear exit exists, it favors a step with less exposure.
- During an imminent attack Walker can interrupt casting, interactions or
  travel. It can sidestep during roll cooldown and in tight spaces. A roll
  gets 180 ms to start before Walker resumes casting or redirects movement.
- Keep Auto Dodge Roll and Evade aimed attacks, slams and swarms enabled.
  Combat Assist Only still disables movement. Your cooldown settings carry over.
- Windows tests under Wine covered simulated attacks, hazards and both input
  modes. Live gameplay is untested. The SDK reports ability flags and target
  cells. These signals cannot identify every attack or predict exact hit timing.

What's new in 4.0.4
- Auto checks for enabled encounters in every direction. It can detour around
  obstacles, finish nearby content and return to the boss. It still avoids
  unexplored destinations and stays in active boss fights.
- Interact range sets the local search radius (45 cells by default). With
  Include distant encounters enabled, Walker also considers detected mechanics,
  valuable chests, Supplies and Shrines up to 150 cells away. Turn it off to
  limit new stops to Interact range. Existing settings carry over.
- Breach, Abyss and Delirium proximity triggers can be recognized without a
  click target. While heading to a boss, the HUD can show why Walker skipped
  content, including a travel guard, a ground hazard or missing target data.
- Simulated Windows tests under Wine covered side encounters, route detours,
  returning to the boss and input safeguards. Live gameplay is untested.

What's new in 4.0.3
- Auto can stop for visible Chests and Supplies beside the boss route. The
  walkable edge must be directly reachable within 32 cells or your Interact
  range, whichever is smaller. The boss path stays active during the stop.
- Walker skips chests without targeting data so another container can be
  selected. It still checks the hovered target before clicking and protects
  portals, hideout entrances and checkpoints.
- STANDBY now shows that Walker is previewing without sending input. Use your
  run hotkey to start. Under Diagnostics & SDK Telemetry, nearby objects show
  selection and skip reasons when available.
- Simulated checks under Wine covered adjacent blue and rare containers,
  blocked approaches, resuming the boss route and clicks. Live gameplay is untested.

What's new in 4.0.2
- Auto heads for the live boss, a known boss room or a boss tile. It fights
  nearby threats and handles enabled map content along the route, then resumes
  the trip. Distant packs no longer become Auto destinations.
- Auto considers directly reachable encounters up to 60 cells away and
  within 16 cells of the path ahead. It can also stop for content within
  12 cells of the player. Active Breach and Expedition encounters can finish.
- Walker no longer navigates to unexplored areas. When no boss location is
  known, Auto waits and keeps scanning. It can still fight, loot and handle
  content within 20 cells. Clear Monsters stops when no loaded targets remain.
- Tested with simulated maps and input under Wine. Live gameplay is untested.

What's new in 4.0.1
- Drag the six-dot grip or the status text to move the in-game Walker HUD.
  If the HUD is locked, open its gear menu and turn off Lock window.
- POEFixer remembers the position. On older versions without the gear menu,
  Walker saves the position when you release the mouse button.
- Tested dragging, locking and position restoration with simulated mouse input
  under Wine. Live gameplay is untested.

What's new in 4.0.0
- Walker verifies the hovered target before clicking Essence, Supplies, Strongboxes
  and other chests. Missing target data causes a retry or skip. Near travel objects,
  only verified chests within 8 cells and clear of protected labels are eligible.
- Auto recognizes bosses from SDK subtypes, boss paths and arena locations.
  Ordinary Unique enemies use normal combat. Pick My Loot gets more time when
  new boss drops arrive or pickup progresses. Unchanged items still time out.
- Boss rotation checks ability starts or skill cooldowns and retries an unconfirmed
  cast after 750 ms. When neither signal is available it uses timed keypresses.
- Walker looks for the Breach starter to disappear or Breach monsters to appear.
  It retries interrupted approaches. Only nearby Breach monsters extend wave time.
- Expedition checks for a new explosive near the intended cell and a sustained
  change in detonator targetability. A stalled approach no longer counts as success.
- Combat Assist Only blocks movement, dodging and object interactions. Walker
  releases input when an active scan is over 250 ms old. Blocked routes can replan
  from a different position or skip the failed destination.
- Pack scoring runs only for navigation. Walker reuses unchanged interaction
  routes and throttles distant Essence checks. No live performance benchmark.
- Tested with simulated encounters and input under Wine. Live gameplay is untested.
  SDK signals are indirect. Missing object names or components can prevent
  activation, targeting or verification. Start Pick My Loot separately.

What's new in 3.0.6
- With Pick My Loot compatibility enabled, Walker waits up to 10 seconds after
  a confirmed boss kill for fresh visible drops. It allows up to 8 seconds for
  pickup and resumes after 1.5 seconds without fresh loot. Pick My Loot keeps
  control while its cursor signal is active. Run Pick My Loot separately.
- Walker walks within 4 cells of a recognized Breach starter and stands for
  2 seconds to activate it. Walker fights nearby waves, waits up to 10 seconds
  for the first wave, and resumes after 8 seconds of inactivity or 65 seconds
  total. Combat and hazard avoidance can interrupt activation. Clasped Hands
  remain clickable reward chests.
- Walker approaches Essence monoliths, aims at the model, hovers and checks
  the target again before clicking. It adjusts aim on retries, stops retrying
  unresponsive objects and fights released rares.
- Blue and rare Supplies can be recognized by container paths, terrain or
  minimap names. Strongbox subtypes can be recognized without a chest component.
  Both use the new hover and retry behavior. Portal and checkpoint guards remain.
- Tested with simulated encounters and inputs under Wine. Live gameplay
  and the exact object names used by each seasonal map remain unverified.

What's new in 3.0.5
- Auto keeps map content first until Walker enters a known boss arena or
  engages a boss. Moving beyond 38 cells during the fight no longer sends
  Walker back to exploration, chests or other encounters.
- Walker uses boss room bounds and nearby boss markers. On first entry it
  allows up to 6 seconds for a delayed spawn and can approach the room center.
  It does not use checkpoints.
- Walker approaches a visible boss outside cast range. If the boss becomes
  untargetable, Walker can fight adds and evade hazards while waiting up to
  12 seconds for the boss to return. Confirmed death ends the wait immediately.
  Pick My Loot keeps its cursor priority.

What's new in 3.0.4
- Combat & Skills now includes Boss rotation (Unique / Boss), enabled by default.
  Bind Vulnerability to E, Thrashing Vines to R, and Entangle to your Primary
  spell key (default Q). Leave E and R free of movement and control bindings.
- When Walker engages a Unique or Boss in combat range, it casts Vulnerability
  at the target's feet once, then repeats R, Q, Q, Q using your Primary key for Q.
  This overrides continuous casting and the normal second spell on those targets
  in both WASD and Click to Move. Other enemies use your usual combat settings.
- Each step uses the cast interval and advances on successful input. The game
  may reject a cast. Adjust the interval and linked cooldown slots as needed.
  Walker remembers the last 16 bosses across loot pauses and target switches.
  Changing areas, disarming, reloading or toggling the rotation clears progress.

What's new in 3.0.3
- Auto prioritizes enabled map encounters, chests, monster packs and unexplored
  areas before heading to the boss. It avoids picking exploration destinations
  within 38 cells of a known boss or unvisited boss room or tile. Walker still
  fights close threats, including a boss already in range within 38 cells.
  Boss Rush retains its original priority.
- Pick My Loot compatibility is on by default. Enable and start Pick My Loot
  separately (default F5), then start Walker (default F8). Keep "Pause Walker
  for Pick My Loot" checked in Walker settings. The cursor channel indicator
  shows whether Walker can read the shared signal, not whether picking is on.
- While Pick My Loot owns the cursor, Walker releases its inputs and pauses
  combat, dodging, movement and interactions. It keeps the run toggle on and
  resumes after 600 ms of inactivity to allow retries and cursor restoration.
  Toggling Walker off during pickup still stops it.
- The range and wait sliders control a separate, bounded wait for nearby
  visible items after close threats are cleared. This also works without the
  cursor signal. Ignored drops time out. Walker never changes loot filters
  or chooses which items Pick My Loot should collect.
- Compatibility uses the read-only PML1 protocol documented in
  https://github.com/POEFixer/PickMyLoot/blob/HEAD/Plugins/PickMyLoot/src/ipc/Coordination.h

What's new in 3.0.2
- Walker ignores boss checkpoints as destinations. Boss navigation still uses
  live bosses, boss rooms and matching terrain tiles.
- Walker pauses automatic interaction, including Expedition, within 32 cells
  of a detected portal, hideout entrance, transition, waypoint or checkpoint.
  It waits 350 ms after leaving and skips props within that radius of the
  travel object. Nearby chests may need to be opened manually.
- A minimap marker or rarity alone no longer qualifies an unidentified object
  as a chest. Walker also checks terrain paths and avoids overlapping labels.
- Click to Move now holds the Move Only key continuously. The old tap setting
  is ignored. Bind the selected key to Move Only in the game. Close enemies
  trigger one retreat of up to 750 ms per approach, with hazard escape taking
  priority. WASD steering follows the route independently of floating labels.
- Short route repairs can now complete without stopping between scans.

What's new in 3.0.1
- Walker avoids clicking detected Town Portals, hideout entrances (including
  Shoreline Hideout), area transitions and checkpoints. It also skips props
  that overlap their on-screen labels and steers movement around these areas.
- Boss checkpoints remain navigation landmarks.

What's new in 3.0.0
- Per-Entity Metadata Cache (Zero Repeat Static Reads):
  * Adds a fixed-size, generation-stamped open-addressed EntityMetaCache (1024 slots)
    keyed by (id, address, path_addr, minimap_icon, mods) cleared in O(1) on area change.
  * Caches path classifications, MinimapIcon dat rows, ModsAbi rarity, GroundEffect
    type/radius, Expedition marker weights, and non-combat monster paths so static
    entities perform zero repeat cross-ABI read_string / read_mods / read_minimap_icon
    calls across 60 Hz scans (even with wide sleeping-entity scanning enabled).
- Trimmed Distant & Behind-Wall Monster Component / Buff Reads:
  * Skips expensive enumerate_buffs and redundant read_life ABI calls on distant
    Normal/Magic monsters outside combat radius or blocked behind walls, while keeping
    full live verification on shootable combat targets, Bosses, and Rare Essence targets.
- Self-Calibrated Local Matrix Projection & Off-Screen Memory Detection:
  * Auto-calibrates SnapshotAbi::world_to_screen_matrix (DirectX row-vector v*M or
    column-vector M*v) against RenderService::world_to_screen with automatic ABI fallback,
    projecting all entity coordinates, hazards, waypoints, and 164 range-ring vertices
    per frame in pure local float math (zero ABI calls).
  * Removes the unnecessary on-screen gate on high-value Chests, Supplies, Shrines, and
    mechanics up to 150 cells: Walker detects and routes to them directly from memory
    even off-screen, while still waiting for direct on-screen projection before clicking.
- Background Scan & Pathing Worker Thread:
  * Offloads entity scanning, component/memory reads, and A* pathfinding onto a dedicated
    Win32 background thread (~60 Hz active / ~12.5 Hz standby, auto-idles when inactive)
    publishing immutable PublishedFrame snapshots via SRWLOCK so DrawUI() only renders
    and dispatches SendInput with zero render-thread stall.
  * Toggleable in Settings -> Navigation & Exploration ("Background scan worker thread",
    ON by default, persisted in Walker.ini) with live Perf telemetry in Diagnostics.

What's new in 2.9.2
- Completely Stopped Clicking Vases & Breakable Clutter:
  * Unconditionally excludes Vases, Pots (word-boundary safe so SupplyDepot/Outpost
    are kept), Urns, Amphoras, Ceramics, Canisters, Jars, Vessels, Coffins, Boulders,
    Weapon Racks, etc. even if they carry a MinimapIcon.
  * Normal (white) chests now require an explicit known chest basename so unknown or
    pathless breakables can never be clicked.
- Fixed Conquerors of Wraeclast Rare (Yellow) & Magic (Blue) Supplies:
  * Enables POEFixer SDK wide entity scanning (set_include_sleeping_entities +
    PSDK_SCAN_INCLUDE_SLEEPING) while Walker is active so sleeping/USELESS/decoration
    league caches are enumerated.
  * Reads ModsAbi rarity & MinimapIcon dat rows, allows Magic/Rare soft-containers
    (SupplyCrate/Sack/Barrel/Depot), snaps rays onto the player's side of large wagons,
    waits for direct on-screen projection before clicking, and walks closer on retry.
- Walk Near Checkpoints (Never Click):
  * Checkpoints (by path or MinimapIcon) are never added as interactables, navigation
    stops ~20 cells away ("Near checkpoint"), and Click-to-Move aims deflect away from
    checkpoint screen positions.
- Bug Fixes & Performance Optimizations:
  * Pre-marks unwalkable void chunks on map load for faster frontier exploration,
    eliminates per-entity string allocations with zero-alloc CI matching, hoists kite
    distances, precomputes range-ring trig tables, fixes HAS_HOST_TAIL ABI safety,
    adds synthetic-LMB grace & Expedition anti-stuck/dynamic replanning.

What's new in 2.9.1
- Disabled All Portals as Interactions:
  * Broadened isExcludedInteractPath to unconditionally exclude all *portal* paths
    (MultiplexPortal, MapPortal, TownPortal, BossPortal, HideoutPortal, TimePortal,
    BreachPortal, etc.) and removed portal matchers from Breach and Incursion so
    Walker never clicks or walks into a portal.

What's new in 2.9.0
- 7-Tier Optimal Priority Order:
  * Tier 0 (Safety): Reactive Dodge Roll & Ground Effect evasion always take top priority.
  * Tier 1 (Immediate Combat): Close threats (<=38c) & any Unique/Boss in range are
    eliminated first so you never die while looting or interacting.
  * Tier 2 (Instant Buffs & Triggers): Nearby Shrines & Delirium Mirrors (<=35c)
    activate early for immediate combat buffs and full-map Delirium fog.
  * Tier 3 (Looting — Pick My Loot): Picks up filter-visible drops right after the
    immediate pack dies, preventing far-edge stragglers from pulling you away.
  * Tier 4 (Extended Combat): Cleans up remaining screen-edge stragglers (38c-65c).
  * Tier 5 (Safe Interactions): Opens Supplies, Chests, Strongboxes, Clasped Hands,
    Abyssal Troves, Effigies, and distant on-screen Shrines once the screen is clear.
  * Tier 6 (Wave-Spawning Mechanics): Runs Breach / Abyss -> Essence -> Ritual /
    Incursion -> Expedition (optimal charge placement & Detonator) only when combat,
    drops, and passive chests are done.
  * Tier 7 (Exploration): Unexplored Frontier -> High-Density Packs -> Boss.

What's new in 2.8.0
- New Global Priority Order (Monsters -> Looting -> Interactions & Mechanics -> Exploring):
  * Priority 1: Combat — attacks nearby enemies first (Unique -> Rare -> Magic ->
    Normal, live health-bar verified, Entangle move+cast, Thrashing Vines once on
    Rare/Boss).
  * Priority 2: Looting — yields to Pick My Loot for filter-visible ground items.
  * Priority 3: Interactions & Endgame Mechanics — Essences, Shrines, Chests/Supplies,
    Effigies, Expedition, Breach, Ritual, Delirium, Abyss, and Incursion.
  * Priority 4: Exploring — anti-backtrack unexplored frontier -> dense packs -> Boss.
- Completely Removed Pots, Urns & Breakables:
  * Removed all Pot/Urn/Breakable code and actively excluded pot/urn/barrel/basket/
    crate/jar/vase/bonepile/cairn/sack/rubble/debris/corpse/destructible paths so
    Walker never clicks breakables.
- Essence Clicking Fix:
  * Detects both Essence monoliths and imprisoned Essence rare monsters (clicking
    the crystal to release them so Priority 1 Combat immediately kills them).
- Expedition Optimal Explosive Placement & Detonation:
  * Built-in greedy chain-optimal solver evaluates Runic Monster markers, Chest
    markers, and Remnants within PoE2's tether reach (84c) and blast radius (30c),
    presses your Expedition key (default V) + Left Click to place each charge at the
    highest-value spot, and clicks the Detonator to start the encounter.
- Endgame Mechanics Support (Breach, Ritual, Delirium, Abyss, Incursion):
  * Dedicated Endgame Mechanics Settings card with per-mechanic toggles: walks
    through Delirium Mirrors, triggers Breach hands & opens Clasped Hands, activates
    Ritual Altars after clearing nearby mobs, triggers Abyss cracks & opens Abyssal
    Troves, and interacts with Incursion / Vaal Temple devices.

What's new in 2.7.0
- Conquerors of Wraeclast Supplies & League Object Detection Fix:
  * Broadened Auto-Interact to inspect UNIDENTIFIED and RENDERABLE non-monster
    entities (in addition to CHEST / OTHER_IMPORTANT / SHRINE), never dropping
    sleeping or USELESS-flagged league props that carry a live Targetable,
    Chest, Shrine, or MinimapIcon component.
  * Added Conquerors of Wraeclast league path matching (*suppl*, *conqueror*,
    *varric*, *stockpile*, *cargo*, *provision*, *ration*, *military*,
    *caravan*, *warchest*, etc.) AND live MinimapIcon + Targetable fallback
    (safely excluding Portals, Waypoints, Checkpoints, Stashes, NPCs, Doors,
    and league encounter starters like Ritual/Essence/Breach/Expedition).
  * Widened clearInteractLine walkable-edge snapping from 10 to 14 cells for
    large supply wagons/carts, and added a Nearby Targetable / Icon Objects
    probe inside Settings -> Diagnostics for instant SDK inspection.

What's new in 2.6.0
- Strict Health-Bar & Targetable Enemy Verification (No More Untargetable / No-HP Targets):
  * Enemies must now have a live SDK Life component with a real health bar
    (read_life: health.valid, total > 1, current > 0; rejects missing-Life and
    1-HP dummy/arena-wall entities like Viper Napuatzi's Vaal spear-wall guards).
  * Enforces both is_targetable AND is_highlightable (and !hidden_from_player,
    !is_friendly, no Npc component) BEFORE adding monsters to combat lists, boss
    detection, or high-density pack clustering — so rows of untargetable arena
    guards can never steal combat slots or look like a monster pack.
  * Inspects entity buffs via SDK enumerate_buffs to skip enemies carrying
    cannot_be_damaged, hidden_monster, untargetable, dormant, submerged,
    burrowed, frozen_in_time, or invulnerable buffs.
  * Adds a conservative 3.5s zero-damage prop watchdog for Normal/Magic entities
    so Walker automatically ignores any unknown unkillable prop whose HP+ES
    never decreases under active fire.

What's new in 2.5.0
- Eliminated Unnecessary Strafing:
  * "Keep strafing/orbiting in combat (even at safe range)" now defaults to OFF.
    Walker stays steady while casting Entangle at safe range and only moves/kites
    when an enemy enters your Kite Range or you need to step out of a Ground Effect.
- Anti-Backtracking Exploration & High-Density Mob Targeting:
  * Expanded visited reveal radius from 44 to 62 cells to match PoE2 screen reveal,
    added forward travel-heading momentum and 3x3 unexplored region sizing so Walker
    sweeps forward instead of U-turning back into already-cleared rooms.
  * Detects high-density monster packs (3+ grouped mobs or Rare+pack) and prioritizes
    dense packs in unexplored areas over isolated stragglers.
- Boss Checkpoint Lock:
  * Once Walker reaches the Boss Checkpoint (or enters the Boss Arena), it locks onto
    fighting the map Boss immediately rather than wandering off to continue exploring
    (and releases automatically once the boss is defeated so loot & clear continue).
- Smart Secondary Skill (Thrashing Vines — Once per Rare/Boss Only):
  * New "Cast second spell once on Rare / Boss only" toggle (ON by default): never
    wastes or spams Thrashing Vines on white/magic enemies, casting it strictly once
    per Rare / Unique / Boss target.
- Expanded Interact Range (up to 150 cells) & On-Screen Rare Chest/Supplies Detection:
  * Raised max Interact range slider from 60 to 150 cells (default 45 cells).
  * New "Always open on-screen Magic/Rare Chests, Supplies & Shrines" option (ON by
    default): spots visible Magic/Rare Chests, Rare Supplies, and Shrines anywhere on
    screen (up to 150 cells), routes cleanly around pillars/corners via A* (while still
    skipping sealed walls), and uses progress-aware approach tracking.

What's new in 2.4.0
- Fixed Unwalkable-Prop Detection (Rare Supplies, Chests inside Wagons/Crates):
  * Replaced strict wall-raycast LOS on interactables with clearInteractLine,
    which snaps objects resting inside unwalkable collision footprints (wagons,
    barricades, shrines, chests) to the nearest walkable approach floor cell
    and verifies line-of-sight to that edge.
  * Unopened Magic/Rare Chests and Supplies (including sleeping static chests
    and chests with visible labels) now get high-priority scoring and smooth
    approach-and-click behavior (default interact range raised to 35 cells).
- Global Priority Order (Looting -> Interactions -> Combat -> Exploration):
  * Priority 1 — Looting (Pick My Loot): detects filter-visible ground items
    via SDK Targetable (hidden loot-filter trash never pauses Walker), yields
    movement and casting briefly so Pick My Loot can click items cleanly,
    extends the window when an item is picked up or Left Click is pressed, and
    automatically marks untouched items as seen so Walker never freezes if
    Pick My Loot is turned off or skips an item. Adds a "LOOTING" HUD pill and
    optional mint-green Loot range ring.
  * Priority 2 — Auto-Interact: Chests, Rare Supplies, Shrines, Effigies,
    Pots/Breakables, and Altars now take priority over engaging monsters and
    exploring when safe from Ground Effects.
  * Priority 3 — Walker (Combat -> Navigation): engages enemies (Unique ->
    Rare -> Magic -> Normal) with simultaneous Entangle move+cast kiting, then
    navigates the map.
- Auto Navigation Mode Order Updated to (Explore -> Monsters -> Boss):
  * "Auto" mode now explores the map frontier first, clears discovered
    monsters second, and heads to the Boss / Checkpoint / Boss Room last.
    (Use "Boss Only" to rush directly to the boss.)

What's new in 2.3.0
- True Simultaneous Move & Cast (Entangle-Optimized):
  * In WASD mode, Walker now holds your Primary skill key continuously while
    keeping W/A/S/D held and smoothly tracking the cursor onto the target every
    ~28 ms — letting Path of Exile 2's native move-while-casting blend movement
    and rapid Entangle casts with zero pauses or dead frames.
  * Smooth continuous orbital strafing keeps moving fluidly around packs instead
    of slamming on the brakes at safe range, with 120 ms direction-change
    hysteresis, automatic wall/corner orbit reversal, and secondary skill weaving
    (e.g. Thunderstorm / Thrashing Vines) without dropping W/A/S/D.
  * Smart Entangle Target Lead tracks target velocity and predicts ~0.22s ahead
    (clamped to 6 cells) so vines land directly in the path of approaching packs.
- Strict Rarity-Tier Target Priority:
  * Always prioritizes Unique / Boss -> Rare -> Magic -> Normal across the entire
    combat range (closest within the same rarity tier, with 15% sticky hysteresis),
    with rarity-colored target crosshairs (Orange / Yellow / Blue / White).
- Toggleable World-Space Cell Range Indicator:
  * New "Show cell range rings (Combat / Kite / Interact)" toggle in Settings ->
    Hotkeys & Overlay draws perspective-projected isometric ground rings with
    radius labels ("Combat 65c", "Kite 32c", "Interact 30c") live in maps and
    Hideout so you can see exact cell sizes as you adjust sliders.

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
2. Start POEFixer, enable Walker in Plugins, and confirm WALKER 4.0.5 in Settings.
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
