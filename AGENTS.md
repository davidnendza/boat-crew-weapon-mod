# Notes for AI coding agents

This file is for Claude Code, Codex, Cursor, Copilot and other coding agents working on this repository. People
are welcome to read it too.

Read these two files before changing anything:

- [CONTRIBUTING.md](CONTRIBUTING.md): how to build and test, the rules that protect players' saves, code habits, comments.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how the code is laid out, which file holds what, and step lists for
  common changes such as adding a gun.

## The things agents get wrong here

- **`src/wm_*.h` are not headers.** They are pieces of one file (`weaponmod.cpp` includes them in a fixed order) and
  share its `static` functions and globals. Don't add include guards, don't include them anywhere else, and don't
  reorder them.
- **The gun tables are append only.** Add new entries to `kTurretGuns`, `kSideGrades`, `kUtilityGear` and `kPaint`
  at the end, never in the middle, and never rename or delete one. Saves store positions, not names.
- **A changed default needs a migration.** Editing a default in `kDefaultDrops` does nothing for players who already
  have a `drops.ini`. Follow the migration rules in CONTRIBUTING.md and never renumber an old migration.
- **Generated files.** `wm_hull_camo_data.h` comes from `tools/hull_camo.py` and `wm_kill_marks_data.h` from
  `tools/kill_marks.py`. The `.obj` models in `models/` come from the scripts in `tools/`. Change the script and run
  it instead of editing the output.
- **Line endings.** `.gitattributes` stores text with LF; your checkout may have CRLF. Keep whatever the file
  already uses and don't rewrite a whole file just to change a few lines, or the diff becomes unreadable.
- **Look things up by name.** Use `FindClass`, `FindMethod` and `FieldOffset`; never hard-code a game offset you
  could look up. A failed lookup logs a `MISSING PIECES` line and switches the feature off.
- **No new dependencies.** Reuse the helpers in `wm_il2cpp.h` and the files around your change.
- **The secret tier.** One gun tier is deliberately left out of the README and the changelog. Don't list it in docs,
  release notes or pull request text, and never write the word "unusual" in a log line.

## Checking your work

- `build.bat` must build with no errors (Visual Studio 2019 or 2022 C++ build tools, x64). It writes `out\version.dll`.
- If you touched the crew report text (`crew_report.h`, `crew_talk.h`, `talk_lines.h` and the like),
  `tools\build_report_test.bat` must end with `ALL CHECKS PASSED`.
- You can't run the game. Say so in the pull request ("built, not tested in game") and list what a person should
  check in `BoatCrewMod\weaponmod.log` after a battle. Don't claim a change works in game unless someone ran it.

## Pull requests

- One change per pull request. For anything bigger than a small fix, an issue comes first (see CONTRIBUTING.md).
- Leave the version number, `kModVersion`, the README "Changes" section and the in-game changelog (`kChangelog` in
  `wm_windows.h`) to the maintainer, unless you are asked to update them. Describe the change in the pull request
  instead.
