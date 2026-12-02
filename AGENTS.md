# Notes for AI coding agents

This file is for Claude Code, Codex, Cursor, Copilot and other coding agents working on this repository. People
are welcome to read it too.

Read these files before changing anything:

- [CONTRIBUTING.md](CONTRIBUTING.md): how to build and test, the rules that protect players' saves, code habits, comments.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how the code is laid out, which file holds what, and step lists for
  common changes such as adding a gun.
- [docs/CONTENT-PACKS.md](docs/CONTENT-PACKS.md): every key a content pack can use. A gun, loot template, effect or
  Unique that needs no new C++ can also be a pack (an `.ini` in `BoatCrewMod\packs`) instead of a change to the
  built-in tables.

## The things agents get wrong here

- **`src/wm_*.h` are not headers.** They are pieces of one file (`weaponmod.cpp` includes them in a fixed order) and
  share its `static` functions and globals. Don't add include guards, don't include them anywhere else, and don't
  reorder them. The exception is a file that an offline test in `tools/` includes on its own, such as
  `wm_drops_data.h` and `wm_drops_text.h` (`tools/drops_split_test.cpp`): keep those free of game calls.
- **The gun tables are append only.** Add new entries to `kTurretGuns`, `kSideGrades`, `kUtilityGear` and `kPaint`
  at the end, never in the middle, and never rename or delete one. To take a gun away, set `retired=1` on it. Saves
  store positions, not names. The hull camo schemes (`SCHEMES` in `tools/hull_camo.py`) follow the same rule: add at
  the end and never rename one.
- **A changed default needs a migration.** Built-in blocks are read from the DLL. A changed built-in `[affix]` or
  `[unique]` line still needs a numbered row in `kAffixLineUpdates` (or `kUniqueBlockUpdates`), so copies an older DLL
  re-appends after a downgrade are recognised; `[drops]` changes take a numbered migration. Raise `kMigrations` for
  either. Follow the rules in CONTRIBUTING.md and never renumber an old migration.
- **Generated files.** Change the source and run the script instead of editing the output: `wm_hull_camo_data.h`
  (`tools/hull_camo.py`; `--header` rewrites only the header and does not read the game), `wm_kill_marks_data.h`
  (`tools/kill_marks.py`, reads the installed game), `talk_lines.h` (`tools/talk_lines.py` from `tools/talk/*.json`),
  `mail_threads.h` (`tools/mail_threads.py` from `tools/mail/threads.json`), `newsreel_tv.h`
  (`tools/make_newsreel_tv_h.py` from `src/newsreel_tv.html`) and the `.obj` models in `models/` (the scripts in
  `tools/`). If a script needs the game and you can't run it, say so in the pull request.
- **Look things up by name.** Use `FindClass`, `FindMethod` and `FieldOffset`; never hard-code a game offset you
  could look up. A failed lookup logs a `MISSING PIECES` line and switches the feature off.
- **No new dependencies.** Reuse the helpers in `wm_il2cpp.h` and the files around your change.
- **The secret tier.** One gun tier is deliberately left out of the README and the changelog. Don't list it in docs,
  release notes or pull request text, and never write the word "unusual" in a log line.

## Checking your work

- `build.bat` must build with no errors (Visual Studio 2019 or 2022 C++ build tools, x64). It writes `out\version.dll`.
- If you touched any `crew_*.h` file or the crew lines and letters (`tools/talk/*.json`, `tools/mail/threads.json`),
  `tools\build_report_test.bat` must end with `ALL CHECKS PASSED`. It runs only the report checks. For crew talk also
  run `tools\out\crew_report_test.exe talk`. For crew files, letters or mail also run
  `tools\out\crew_report_test.exe life <folder>` with a folder of battle dumps (`.bcb` files; the game writes them to
  `BoatCrewMod\battles`). Each must print `ALL CHECKS PASSED`. Without battle dumps `life` fails, so say in the
  pull request that you could not run it.
- If you touched `wm_drops_text.h` or the update tables in `wm_drops_data.h`, `tools\build_drops_test.bat` must end
  with `ALL CHECKS PASSED`. `SKIPPED` lines for the maintainer's old `drops.ini` backups are expected.
- If you touched `gif_writer.h`, build and run `tools\gif_writer_test.cpp` (the command is in its second line), then
  `python tools\gif_writer_check.py out\test.gif` must print `ok`.
- If you added an effect or stat key to `kDefaultDrops`, `python tools\check_pack_doc.py` must end with `OK`. Fix it
  by documenting the key in `docs/CONTENT-PACKS.md`. A `note:` line is not a failure. The script also fails if that
  doc names the secret tier or one of its effects.
- You can't run the game. Say so in the pull request ("built, not tested in game") and list what a person should
  check in `BoatCrewMod\weaponmod.log` after a battle. Don't claim a change works in game unless someone ran it.

## Pull requests

- One change per pull request. For anything bigger than a small fix, an issue comes first (see CONTRIBUTING.md).
- Write the pull request text from `.github/pull_request_template.md` (a body passed on the command line does not
  get it by itself): fill in every section, tick only what you really ran, and write "none" under Save safety when
  nothing applies.
- Leave the version number, `kModVersion`, the README "Changes" section and the in-game changelog (`kChangelog` in
  `wm_windows.h`) to the maintainer, unless you are asked to update them. Describe the change in the pull request
  instead.
