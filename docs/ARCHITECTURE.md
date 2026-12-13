# How the code is laid out

The mod is one C++ file, `src/weaponmod.cpp`, built into `version.dll`. Unity's player loads `version.dll` from the
game folder, so the game loads the mod's copy. It forwards the real Windows exports and starts one thread. From then
on everything is found by name through the IL2CPP C API (`il2cpp_class_from_name`, `il2cpp_class_get_field_from_name`
and so on), so a game update usually only breaks what was renamed.

`weaponmod.cpp` itself holds only the start and the end: the includes, the export forwards, the log and `kModVersion`
at the top; the `WeaponSystem.Awake` hook, the hook installer, the load watch (debug=1), the launch-time Dump skip
(`SkipGameDump`), `InitThread` and `DllMain` at the bottom. Everything in between is `#include`d from `src/wm_*.h` in
a fixed order. It is still one translation unit (a "unity build"), so the fragments share the file's `static`
functions and globals and must stay in that order. They are not standalone headers. `tools/split_check.py` puts them
back together to compare with an older single-file version.

How to contribute, and the rules for saves, migrations and comments, are in [CONTRIBUTING.md](../CONTRIBUTING.md).

## How it runs

- **Start.** `InitThread` reads the ini files in `BoatCrewMod\` (`weapons.ini`, `inventory.ini`, `drops.ini`,
  `enemies.ini`, `positions.ini`), then waits for the IL2CPP domain, resolves the API and installs the hooks. The save
  and load hooks come later (`TryInstallPerSave`), normally from a game thread. Before the API is resolved,
  `SkipGameDump` patches out the game's launch-time write of its `Definitions\Dump` files (it starves the thread pool
  and slows a save load). The patch is at a fixed address guarded by a byte check, so after a game update it logs and
  leaves the game alone. It is skipped while `Dump\Guns` holds no non-empty file (`GameDumpPresent`), so the game
  still writes the files once. `LoadDrops` writes `drops.default.ini` (a reference copy, never read), brings
  `drops.ini` up to date (`MigrateDrops`), then reads the built-in blocks, `packs\*.ini` and `drops.ini` in that
  order. A later `[affix]` or `[unique]` with the same name replaces an earlier one. A `[template]` in `drops.ini`
  replaces an earlier one with the same label and family; a `[template]` in a pack is always added. Pack files
  (`PackFiles`: `packs\*.ini` and `packs\<folder>\*.ini`) are read twice:
  `LoadItems` takes their `[item]` guns first (marked `builtIn`, like the mod's own), `LoadPacks` the other blocks.
  `model=`/`sound=` in a folder pack resolve to the pack's own `models\`/`sounds\` first (`PackAsset`, `AssetFile`).
- **Guns in the loadout.** `Hooked_Awake` runs after `WeaponSystem.Awake`. It appends the mod's guns to the slot's
  mounts list in a fixed order and adds matching entries to a private copy of the slot's `SelectionOrder`. A save
  stores the position of the chosen gun, which is why the gun tables are append only.
- **Every frame.** Two hooks on the game's `ProjectileManager` drive most battle features:
  - `Hooked_PMUpdate` (`wm_home_run.h`): the shot scan `CritScan` (crits, uses, shot counts), seeking shells
    (`SeekScan`), barrel smoke and the gun effects tick (`SafeGfxTick`), which also polls the crew battle log and
    talk. `CritScan` notices battle changes and runs the per-battle summaries and resets.
  - `Hooked_PMLateUpdate` (`wm_frame_hooks.h`): the dispatcher for everything else that ticks: tracer colors,
    counting missions, chaining, Rare and Elite enemies, automated utility guns, All-Knowing, torpedoes and their
    looks, utility gear, crew weapon looks, streaks, the newsreel and the kill markings.
- **Windows.** The mod draws its own windows with Unity's IMGUI from `OnGUI` hooks on a few game objects
  (`wm_gui_host.h`): the inventory, Mod Options, crates, the after-action report, the crew files, letters and mail.
  Elite name tags, the helm view banner, the crew marker, the co-op tick, the roster safeguard and the extra boat's
  tick (`SafeBoatCloneTick`) run from there too.
- **Hits and kills.** Detours on `HealthPart.hitFlash` and `CrewMember.hitFlash` see every hit; hooks on the game's
  `creditKill` methods see every kill (`wm_gun_effects.h`). Gun effects and the crew log are built on these.
- **Saves.** Hooks on the game's save and load (`wm_per_save.h`) keep a separate inventory, crew files and kill markings per save.
- **Co-op.** `wm_coop.h` sends the mod's state between players over a Steam side channel.

## The files

In include order.

| File | What is in it |
|---|---|
| `wm_il2cpp.h` | The IL2CPP C API, `FindClass`, `FindMethod`, `FieldOffset`, `ArrLen`/`ArrAt`, `ListCount`/`ListAt`, `Pin`/`Unpin`, `Invoke`, `Str` |
| `wm_items.h` | The item model (`Item`, `Op`, `ItemFx`), the `weapons.ini` parser, text colors, the content-pack file list and asset lookup (`PackFiles`, `PackAsset`, `AssetFile`), the mod's turret guns (`kTurretGuns`), side-grades (`kSideGrades`) and utility gear (`kUtilityGear`), `LoadItems` (the mod's guns, then the packs' `[item]` guns, `weapons.ini`, `inventory.ini`) |
| `wm_unity.h` | Unity classes and methods resolved once (`Setup`), object cloning |
| `wm_gun_models.h` | Custom gun models: `.obj` meshes on found guns |
| `wm_gun_paint.h` | Paint schemes on found guns (`kPaint`) |
| `wm_inject.h` | Building a gun's mount (`AddCloneMount`), the slot's order entries, the slot catalogue |
| `wm_positions.h` | Stable positions (`positions.ini`), so saved positions keep pointing at the same gun |
| `wm_drops_data.h` | The built-in drops content, read from the DLL (`kDefaultDrops`: the `[drops]` defaults, loot templates, effects (affixes), Uniques) and the old texts that recognise outdated copies of it (`kAffixLineUpdates`, `kUniqueBlockUpdates`) |
| `wm_drops_text.h` | `drops.ini` text rules with no game calls (`MigrateDropsText`): the numbered `[drops]` migrations and `kMigrations`, old built-in lines brought up to date, migration 27's one-time removal of unchanged built-in copies (`StripDefaults`), the new-file text, the safe-name rule for `model=`/`sound=` (`SafeAssetName`); tested offline by `tools\build_drops_test.bat` |
| `wm_drops.h` | `MigrateDrops` (backup and save around `MigrateDropsText`), the `[drops]` keys, the block reader shared by the built-in text, packs and `drops.ini` (`ReadDropsText`), `LoadPacks`, `LoadDrops`, rolling a drop, saving the inventory |
| `wm_grid_pickups.h` | The inventory grid limit, adding guns to boats that already exist, the RP crate pickup watcher |
| `wm_loadout_screen.h` | The loadout screen: seat icons, `WeaponSystem.selectIndex`, emptying worn-out guns; `FaultFilter`, `PatchVtableEntry` |
| `wm_inventory_window.h` | Uses per gun and the inventory window |
| `wm_per_save.h` | Per-save inventory files, the slow-load watch, the save and load hooks |
| `wm_ui_kit.h` | The look shared by the mod's windows (paper, ink, stamps) |
| `wm_crates.h` | Crates, materials and the crate opening reel |
| `wm_windows.h` | Mod Options (`ModOpts`), What's New and the changelog, the after-action report window, the title screen tag |
| `wm_crew_files.h` | Crew files, the lost, letters home and mail call, and their windows |
| `wm_boat_clone.h` | Extra player boats (a test feature): one per `[boat]` block in a content pack (`BoatDef`, `g_boats`; the keys are parsed by `BoatKey` in `wm_drops_text.h`), plus the legacy `drops.ini` `extra_boat*` keys as one more boat of class donor + `B`. Each is a runtime copy of a stock boat with a class of its own, its look, size, HP, added turret slots and torpedo launchers taken off. Looked up with `BoatOfClass`, `BoatOfCraft` and `LiveBoat`. Saved as the donor class plus a `MOD_BOAT` key by the save hook in `wm_hull_camo.h`; a saved boat whose pack is gone loads as a placeholder copy. Also the roster safeguard (`GrowRosterPanels`), which always runs: it grows the boat roster's reserve panel, so a save that owns more boats than the stock panel holds does not respawn a boat every frame. Ticked from `OnGuiTick` (`SafeBoatCloneTick`) |
| `wm_gui_host.h` | The `OnGUI` hosts that draw all the windows |
| `wm_tracers.h` | Tracer colors and rarity tracers |
| `wm_auto_utility.h` | Automated guns in the utility slot, including mortar sky shots |
| `wm_crits_smoke.h` | Critical hits, smoking barrels and `CritScan`, the per-frame shot scan |
| `wm_seek_chain.h` | Seeking (homing) shells and chaining shots |
| `wm_elites.h` | Rare and Elite enemies (`kDefaultEnemies`), their traits and name tags |
| `wm_crew_looks.h` | Crew weapon tracers, the aim marker and the aim line |
| `wm_female_crew.h` | Female crew (looks, names, gender stored in the save) and the crew id |
| `wm_unusual.h`, `wm_helpers.h`, `wm_home_run.h` | The secret gun tier and the friendly units guns call in. `wm_home_run.h` also holds `Hooked_PMUpdate` |
| `wm_gun_effects.h` | On-kill effects, the hit and kill hooks, crates per round |
| `wm_fire_balloon.h` | More of the secret gun tier |
| `wm_crew_log.h` | The crew battle log, speech bubbles and the talking crew |
| `wm_crew_hits.h` | Where each crew hit landed and who fired it |
| `wm_prose_report.h` | The written after-action report and recording a battle into the crew files |
| `wm_gun_effects_shots.h` | Gun effects per shot, per kill, per tick and at a battle change |
| `wm_all_knowing.h` | All-Knowing: the crew fires at unmarked enemies while you aim a hand-aimed gun, or while the helm view shows (`g_akHelm`) |
| `wm_kill_cam.h` | The torpedo kill cam, its hit prediction and the crew guard |
| `wm_torpedoes.h` | Found torpedoes: launchers, tiers, torpedoes in the water |
| `wm_utility_gear.h` | Utility gear on the water: smoke pots and life rafts |
| `wm_midi.h` | More of the secret gun tier. A standalone header (standard library only), also built offline by `tools/midi_test.cpp` |
| `wm_torp_looks.h` | Torpedo looks and sounds (Chomper and others), tube looks, `TorpInstall`; the FMOD player, which also plays a gun's `sound=` file (`PlayShotSound`, called from `GfxShot` in `wm_gun_effects_shots.h`) |
| `wm_helm_view.h` | Helm view: Insert in battle puts the camera in the helmsman's head (ticked from the camera hook in `wm_kill_cam.h`, banner from `wm_gui_host.h`) |
| `wm_hull_camo.h`, `wm_hull_camo_data.h` | Extra hull camo schemes in the boat's camo list, masks from `models\camo_*.png`, saved as Plain plus a `MOD_CAMO` key. The data file is generated by `tools/hull_camo.py` |
| `wm_kill_marks.h`, `wm_kill_marks_data.h` | Kill markings on the hull. Included from the end of `wm_hull_camo.h`, not from `weaponmod.cpp`. Spots generated by `tools/kill_marks.py`, tallies in `kill-marks.ini` and `saves\<hash>.kill` |
| `wm_frame_hooks.h` | `Hooked_PMLateUpdate`, the per-frame dispatcher |
| `wm_coop.h` | Co-op: the channel, other players' guns, Elites, called-in units, the session |

Other headers. The `crew_*.h` files are included at the top of `weaponmod.cpp`, `newsreel.h` after
`wm_torp_looks.h`, the rest by those:

| File | What is in it |
|---|---|
| `crew_report.h` | Turns a battle into the after-action report text. Pure C++, also built offline by `tools/crew_report_test.cpp` |
| `crew_talk.h`, `talk_lines.h` | The crew's battle chatter and its lines |
| `crew_life.h`, `crew_mail.h`, `mail_threads.h` | Crew members' pasts, the memorial, letters home, mail call and its letter threads |
| `crew_bonds.h`, `crew_nick.h` | Closest mates and earned nicknames |
| `newsreel.h`, `gif_writer.h`, `newsreel_tv.h` | The battle newsreel: filming, the GIF writer and the old-TV page |

## Where to start for common changes

- **A new turret gun or side-grade:** follow the step list in "Adding a gun" below.
- **A new effect (affix):** add an `[affix]` block in `kDefaultDrops` (`wm_drops_data.h`) with an `fx.set.<key>`.
  Read it where the effect happens with `ItemFx(item, "<key>")`. Most per-shot and kill effects live in
  `wm_gun_effects_shots.h` (`GfxShot`, `GfxKill`); crits are in `wm_crits_smoke.h`, the simple on-kill effects
  (ammo, repair, RP) in `wm_gun_effects.h`. Describe a new `fx` key or stat field in `docs/CONTENT-PACKS.md` too:
  `python tools\check_pack_doc.py` fails until it is there.
- **A new Unique:** add a `[unique]` block in `kDefaultDrops`. It is read from the DLL; nothing to migrate.
- **A changed default value:** see the migration rules in [CONTRIBUTING.md](../CONTRIBUTING.md).
- **A new Mod Options row:** add it to `ModOpts()` in `wm_windows.h`, next to rows of the same kind. The row names its
  file and key and points at the global the key is parsed into (the `[drops]` keys are parsed in `wm_drops.h`).
- **A new window:** draw it from the `OnGUI` hosts in `wm_gui_host.h`, with the look from `wm_ui_kit.h`.
- **Something that ticks every frame in battle:** call it from `Hooked_PMLateUpdate` (`wm_frame_hooks.h`) inside
  its own `__try` guard. Reset its state at the battle change, from `CritScan`'s battle change (`wm_crits_smoke.h`)
  or by watching `EngagementInstance()` in the tick, as the crew weapon looks do.

## Adding a gun

The 2 cm Flak 30 is a complete recent example: search the source for `2 cm Flak 30` and `flak30` to see every place
a gun reaches.

1. **The gun.** Add an `[item]` block at the **end** of `kTurretGuns` (Tub Turret guns) or `kSideGrades` (the other
   slots) in `wm_items.h`, never in the middle. Give it `name=`, `family=` (the slot), `base=` (the stock gun it is
   built on, as `weaponmod.log` names it), `description=` and the stat edits (`set.`, `mul.`, `proj.set.`,
   `proj.mul.`). The keys are described in the README under "Your own guns". The `name=` must be new. It must not
   be the name of a stock gun of that slot: mounts are matched by name, so the gun would never be added, and nothing
   checks this for the mod's own guns. It must not be another mod gun's name (a repeated name is ignored with a log
   line), and it must not start with `#`, `;` or `[`. The stock numbers to compare against are in the game's
   `Boat Crew_Data\GameData\Definitions\Dump\Guns` files. With the mod installed the game writes them only when
   `Dump\Guns` has no non-empty file, so delete the `Dump` folder and start the game once to refresh them after a
   game update.
2. **Its model (optional).** Write or reuse a generator script in `tools/` that writes `models/<name>.obj` and
   `.mtl`, then set `model=<name>` and `model_keep=` (the stock parts to keep, such as the mount) on the item. See
   "Custom gun models" in the README. Without a model the gun looks like its `base=` gun.
3. **As loot.** Add a `[template]` line for it in `kDefaultDrops` (`wm_drops_data.h`), next to the other templates
   of its family, with `built_from=<the gun's name>` and a `label=` no other template of that family uses, written
   directly before `family=`. It is read from the DLL; nothing to migrate. A player's `drops.ini` block with the
   same label and family replaces it, so a copied line with an unchanged label would be hidden by such a block.
4. **Its Unique (optional).** Add a `[unique]` block in `kDefaultDrops` with `built_from=<the gun's name>` and a
   `name=` no other Unique uses (a player's `drops.ini` block of that name replaces it). Write the `line=` texts so they match the ops
   below them, and write a projectile `style` as a number, not a name.
5. **The docs and the options text.** Add a row to the table of its family in the README's "What it does", and the
   name to the list of the mod's own guns (for `built_from`) under "Base guns" in `docs/CONTENT-PACKS.md`. For a
   turret gun also add the name to the help text of the `turret_guns` row in `ModOpts()` (`wm_windows.h`).
6. **Check.** `build.bat` builds. In game (or by the person who can run it): the gun shows in its slot on the loadout
   screen, `weaponmod.log` lists it with no `MISSING PIECES` line, and its model (if any) shows on the boat. To test a
   model, copy `models/<name>.*` into the game's `BoatCrewMod\models` folder as well.

A gun only from `weapons.ini` (a player's own gun) needs none of this: that file is the player's and is read as it is.
