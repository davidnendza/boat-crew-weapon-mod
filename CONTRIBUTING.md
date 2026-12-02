# Contributing

Thanks for wanting to help. Bug fixes, new guns, effects, models and translations are all welcome. For anything
bigger than a small fix, open an issue first so we can talk it over. If you fork the mod or build on it, please credit
David Nendza with a link back to this repository.

How the code is laid out is in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Build and test

- Build: run `build.bat` (needs the Visual Studio 2019 or 2022 C++ build tools, x64). It writes `out\version.dll`.
- Offline test of the crew text: `tools\build_report_test.bat` must end with `ALL CHECKS PASSED`. It runs only the
  report checks. For crew talk changes also run `tools\out\crew_report_test.exe talk`. For crew file, letter or mail
  changes also run `tools\out\crew_report_test.exe life <folder>` with a folder of battle dumps (`.bcb` files; the
  game writes them to `BoatCrewMod\battles`). Each must print `ALL CHECKS PASSED`.
- Offline test of the `drops.ini` clean-out (`wm_drops_text.h`, the old-text tables in `wm_drops_data.h`):
  `tools\build_drops_test.bat [BoatCrewMod folder]` must end with `ALL CHECKS PASSED`. It reads the maintainer's old
  `drops.ini` backups from that folder (only reads them) and reports any it cannot find.
- Check of the content pack reference: `python tools\check_pack_doc.py` must end with `OK`. Run it when you add an
  effect or stat field to the built-in blocks in `wm_drops_data.h`, or edit `docs/CONTENT-PACKS.md`. Fix a failure by
  documenting the key in `docs/CONTENT-PACKS.md`.
- In game: with the game closed, run `.\install.ps1` (add `-GamePath "<game folder>"` if it cannot find the game). It
  copies `out\version.dll` next to `Boat Crew.exe`, copies `models\` and `sounds\` into `BoatCrewMod\models` and
  `BoatCrewMod\sounds`, and keeps the previous log as `BoatCrewMod\weaponmod.prev.log`. Play at least one battle and
  check `BoatCrewMod\weaponmod.log`. Paste the lines that show your change working in the pull request. `debug=1` in
  `BoatCrewMod\drops.ini` gives a much more detailed log.
- Say what you tested and what you did not (co-op, a fresh save, an old save).

## Rules that protect players' saves

Breaking one of these can make an existing save load the wrong gun or lose a loadout.

- **The gun tables are append only.** A save stores the position of the chosen gun, not its name. Add new entries to
  `kTurretGuns`, `kSideGrades`, `kUtilityGear` and `kPaint` at the end, and never rename a gun: positions are
  remembered by item name. To take a gun away, set `retired=1` on its item. To take a paint scheme out of the drops,
  set its `rolled` flag to `false` and leave the row in place.
  The hull camo schemes (`SCHEMES` in `tools/hull_camo.py`, generated into `kCamoSchemes`) follow the same rule: add
  at the end and never rename one. A save stores the scheme by name and co-op sends its position.
- **Changed defaults need a migration.** The built-in `[template]`, `[affix]` and `[unique]` blocks are read from the
  DLL, so a new block needs nothing. A new or changed `[drops]` key needs a numbered `done < N` block in
  `MigrateDropsText` and a higher `kMigrations` (`wm_drops_text.h`). A changed line in a built-in `[affix]` or
  `[unique]` needs a row in `kAffixLineUpdates`, and a whole changed `[unique]` a row in `kUniqueBlockUpdates`
  (`wm_drops_data.h`), with `since=N` and a higher `kMigrations` like any migration. Put a row before any row that
  changes its new line again, and never delete one. Never renumber old migrations. To take a built-in `[affix]` out
  of the random pool, delete its block and add a row with its name and text to `kRetiredAffixes` (`wm_drops_data.h`),
  so an untouched copy in an old `drops.ini` is removed or switched off instead of read as the player's own.
- **How old copies leave `drops.ini`.** Files from before the split hold a copy of every built-in block. Migration 27
  removes, once, every copy that equals the current built-in block after the update rows ran (a backup is made
  first). From then on a copy the player pastes in stays. The only blocks removed later are ones an older DLL
  appended under its "added by" head line after a downgrade; those are compared after every update row, whatever
  its `since`, so text from any older version is recognised.
- **Co-op stays compatible.** Every player must run the same version. Don't change the message format in
  `wm_coop.h` (the `BCWM|` header with the version, the channel id) without bumping `kModVersion`.

## Code habits

- **Find game things by name.** Use `FindClass`, `FindMethod` and `FieldOffset(class, "field")`, which returns -1 when
  the field is missing. Never hard-code an offset you could look up. Read IL2CPP arrays with `ArrLen` / `ArrAt` and
  lists with `ListCount` / `ListAt`.
- **Fail safe.** If a lookup fails, log a `MISSING PIECES` line once and switch the feature off. Code that runs inside
  a game hook goes inside the existing `__try` guards (`FaultFilter`), so a game update turns a feature off instead of
  crashing the game. A function with a `__try` block must not hold C++ objects that need unwinding.
- **Hold game objects safely.** A Unity object you keep between frames is pinned with `Pin` and released with
  `Unpin`. Check `Alive()` before using one. Clear per-battle state when the battle changes, the way the features
  next to yours do.
- **Log every new effect.** Players can't see most effects in the chaos of a battle, so each one writes
  `weaponmod.log` lines: the first few events in full with `Log`, the rest with `DLog` (debug only), and one summary
  line per battle.
- **Keep it small.** Reuse the helpers that exist before adding new ones. No new dependencies.

## Comments and naming

- A comment says why, not what: an offset and the class field it belongs to, why a hook exists, a game quirk, an order
  that matters.
- Comments describe the code as it is now. No dates, names, review numbers or "was X, now Y". That history belongs in
  the commit message.
- One line for one fact. Keep lines under about 160 characters.
- A known limit gets a `shortcut:` comment that says the limit and when to fix it.
- Prefixes: `g_` for globals, `k` for constants, `g_off<Class><Field>` for field offsets. No one-letter names outside
  small loops.

## Player text

Player-facing text (descriptions, Mod Options rows, What's New, report wording) is plain, short English. Changes to
the crew report wording should pass `tools\build_report_test.bat`.

## The secret tier

The mod has one gun tier that is deliberately left out of the README and the changelog. Keep it that way: don't
list it in documentation or release notes.
