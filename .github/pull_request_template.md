## What this changes

<!-- What the change does and why. Link the issue if there is one. -->

## How it was tested

- [ ] `build.bat` builds `out\version.dll`
- [ ] `tools\build_report_test.bat` ends with `ALL CHECKS PASSED` (if crew report, crew talk or mail text changed; for talk also `tools\out\crew_report_test.exe talk`, for letters and mail `tools\out\crew_report_test.exe life <battles folder>`)
- [ ] `tools\build_drops_test.bat` ends with `ALL CHECKS PASSED` (if `drops.ini` handling changed)
- [ ] `python tools\check_pack_doc.py` ends with `OK` (if an effect or stat field was added to `kDefaultDrops`, or `docs/CONTENT-PACKS.md` changed)
- [ ] Played at least one battle with the new `version.dll` (if not, write "built, not tested in game")

`weaponmod.log` lines that show the change working:

```
```

Not tested (co-op, a fresh save, an old save, ...):

## Save safety

See [CONTRIBUTING.md](https://github.com/davidnendza/boat-crew-weapon-mod/blob/main/CONTRIBUTING.md#rules-that-protect-players-saves). Tick what applies, or write "none".

- [ ] New gun table entries are added at the end, nothing removed, renamed or reordered (a gun is hidden with `retired=1` instead)
- [ ] New or changed `[drops]` keys or built-in lines come with a migration and a higher `kMigrations`
- [ ] Co-op message format changes bump `kModVersion`
- [ ] New effects write `weaponmod.log` lines and a per-battle summary
