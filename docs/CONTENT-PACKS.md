# Writing content packs

This is the reference for pack authors. It lists every key a pack can use and what each key does.
The basics (where packs go, load order, what happens when you remove one) are in the README:
[Content packs](../README.md#content-packs-boatcrewmodpacks).

## What a pack is

A pack is either:

- one `.ini` file in `BoatCrewMod\packs`, or
- a folder in `BoatCrewMod\packs` holding one or more `.ini` files, plus its own `models` and `sounds` folders (see
  [Models and sounds](#models-and-sounds)). Only the folder's top level is read; sub-folders other than `models` and
  `sounds` are ignored, and so is any folder whose name starts with `.`.

Every `.ini` file is read in name order (`packs\a.ini`, then `packs\big-guns\guns.ini`, then `packs\c.ini`), after the
mod's built-in blocks and before your own `drops.ini`. A pack holds blocks.
A block starts with a line like `[affix]` and runs until the next such line (the log calls a block a section). There
are five kinds:

- `[item]`: a new gun of the pack's own, which players can fit in the refit screen like the mod's own guns.
- `[template]`: a gun or torpedo a random drop can be built from.
- `[affix]`: one random effect a found gun or torpedo can roll.
- `[unique]`: a named gun with fixed effects, a gold name and gold paint.
- `[boat]`: a new player boat, a copy of one of the stock boats. See [`[boat]`](#boat) and the guide
  [Making boat packs](BOAT-PACKS.md).

The first four are read exactly like the same blocks in `drops.ini`; `[boat]` works only in a pack. Lines that start
with `#` or `;` are comments.
`[drops]` settings in a pack are ignored (with a log line); settings belong in your own `drops.ini`. Any other block
name is logged as unknown and its lines are skipped.

Players switch packs on and off in the PACKS tab of Mod Options. That writes `packs_off=` under `[drops]` in their
`drops.ini`: a comma list of the packs that are off, each a folder name or a loose file's name
(`packs_off=big-guns,example.ini`). A pack that is off is not read at all, from the next start. A new pack starts on.

To tell players what your pack does, add a `[pack]` block with a `description=` line to any of its files. The PACKS tab
shows it on the note card of the pack's row (about 280 characters fit; more `description=` lines are joined):

```ini
[pack]
description=Four Bofors variants for the PT boats, with their own models and a heavier shot sound.
```

A few words used on this page:

- An **edit line** (or effect line) is any line that changes the gun, such as `mul.shotCooldown=1/$r`. See
  [How an effect line is built](#how-an-effect-line-is-built).
- The **crate reel** is the reel of names that spins when you open a crate.

Rules for names that already exist:

- An `[item]` with the same `name` as a gun the mod ships, a gun an earlier pack added, or one of the player's found
  guns is ignored (the log says so). Packs add guns; they cannot change the mod's own or the player's.
- Never name an `[item]` after a stock game gun, such as `40 mm Bofors`. The mod refuses the stock names its own guns
  are built on, but it cannot know every stock name when it loads, and a gun named like a stock gun takes that stock
  gun's place.
- A `[template]` in a pack is always added, even with the same `label` and `family` as a built-in one.
- An `[affix]` or `[unique]` with the same `name` as an earlier one replaces it.
- A player's `drops.ini` is read last. A block there replaces the built-in and pack blocks with the same `name`
  (`label` and `family` for a `[template]`). So an effect a player switched off there with `weight=0` stays off, and a
  player's copy of a block wins over your pack's version of it.
- A block that is missing a required key replaces nothing (the log says so).

New to packs? Start with [Your first pack](#your-first-pack), then use the rest of this page to look things up.

## Your first pack

Here is the mod's own Rapid effect, written as a pack. Save it as `BoatCrewMod\packs\my_first.ini`. It has the same
name as the built-in Rapid, so it replaces it. Change the `roll` to make it your own.

```ini
[affix]
name=Rapid
kind=good
not_families=Rockets
roll=1.25-1.75
text={pct}% fire rate
mul.roundsPerMinute=$r
mul.shotCooldown=1/$r
```

- `[affix]` starts a new random effect.
- `name=Rapid` is its id and, since there is no `title`, the word in the gun's name: `Rapid Bofors`.
- `kind=good` makes it count toward rarity and name the gun.
- `not_families=Rockets` keeps it off rocket launchers. Their fire rate is 0, so multiplying it changes nothing.
- `roll=1.25-1.75` draws `r` between 1.25 and 1.75. Say it draws 1.4.
- `text={pct}% fire rate` shows `+40% fire rate`.
- `mul.roundsPerMinute=$r` multiplies the fire rate the stats panel shows by 1.4.
- `mul.shotCooldown=1/$r` multiplies the time between shots by 1/1.4, about 0.71. This is what makes the gun really
  fire faster. Always change both: the panel reads `roundsPerMinute`, the gun fires by `shotCooldown`.

To test a new affix, give it a high `weight` in your pack. To test a Unique, raise `unique_crate_chance` (crates you
open) or `unique_chance` (drops in battle) in your own `drops.ini`. Then open a few crates. Check
[weaponmod.log](#checking-your-pack) for typos.

## The block types

### `[item]`

A gun of the pack's own. It is built the same way as the mod's own guns (Long Tom, Flak 30 and the rest): a copy of a
stock gun with edit lines, and optionally its own model and sound. Players fit it in the refit screen, in every slot
family it names, for its price. Templates and Uniques can build found guns on it with `built_from`.

| Key | Required | What it does |
| --- | --- | --- |
| `name` | yes | What the refit list shows. Keep it short. Must be new and must not be a stock gun's name: see the name rules above. Cannot start with `#`, `;` or `[`. |
| `family` | yes | One slot family, or several, comma-separated (`Heavy Weapon,Heavy+ Weapon`). The gun appears in each. See [Families](#families). |
| `base` | yes | The stock gun it is a copy of (see [Base guns](#base-guns)). Stats, model, sound and price start from it. With several families, `base` may list one gun per family, in the same order. |
| `description` | no | The text on the stat card. |
| `price` | no | RP price. Leave it out to keep the base gun's price, or use `mul.price=1.3` to scale it. |
| `model`, `model_scale`, `model_material`, `model_keep` | no | Its own look. See [Models and sounds](#models-and-sounds). |
| `sound` | no | A sound file played on each shot. See [Models and sounds](#models-and-sounds). |
| `sound_from` | no | Fires with another stock gun's sounds. |
| `scale` | no | Size of the mounted gun (1 = stock). |
| `elevation` | no | `-5,30`: lowest and highest barrel angle in degrees (negative = below level). Crew do not pick targets outside it. |
| `crew_offset` | no | `0,0,-0.3`: moves the crew's spots at the gun by x,y,z metres (the gun's right, up, forward). Each within 3. |
| `pivot_offset` | no | `0,0.2,0`: moves the part that elevates (with the barrels and the model's turning parts) by x,y,z metres. Each within 3. Useful when a model sits off centre. |
| `projectile_from` | no | Fires copies of that stock gun's shells instead of its own. `proj.` edits then act on those. |
| `fragment_from` | no | Same as on an affix. |
| `crates_per_round` | no | 2 to 100: only every Nth ammo crate a loader brings adds rounds. |
| Edit lines | no | Any [stat key](#stat-keys) or [effect key](#effect-fx-keys), for example `mul.roundsPerMinute=1.5`. These are the gun's own numbers; there is no `roll` or `$r` here. |

How a pack gun behaves:

- It counts as one of the mod's own guns. In the `Tub Turret` family it is a turret gun and `turret_guns=0` in
  `drops.ini` hides it; in any other family it is a side-grade and `side_grades=0` hides it.
- It never drops by itself. To make found guns on it, add a `[template]` with `built_from=<its name>` (and the same
  `base`). A found gun built on it takes its stats, model, sound and price, with the rolled effects on top.
- Saves remember a gun by its slot position, and the mod keeps that position by name in `positions.ini`. So a pack gun
  keeps its place when other packs are added or removed.
- When you update the pack, the gun's new stats, model and sound reach every boat that has it fitted, and every found
  gun built on it, at the next game start. **Never rename a gun once people use it:** to the mod a new name is a
  different gun, so the old one counts as removed (below). Removing a `family` from it does the same in that family.
- If the pack is removed, the gun is gone from the refit list. A boat that had it fitted shows a stock gun in that slot
  until you pick another one. Found guns built on it lose its stats, model and sound: they become their `base` gun
  with their own rolled effects (the log says so once per missing gun).
- In co-op, your game sends the other player how each of your guns is built, so a pack gun fires with the same stats
  on their side. They see its model only if they have the same pack, in a folder with the same name; otherwise they
  see the base gun's look. They never hear its `sound=` file (see [Models and sounds](#models-and-sounds)).
- `tracer_color` is a `weapons.ini` setting and is ignored in a pack (the log says so).

A gun block is read the same way in `weapons.ini`, so a gun you are working on can live there first. There it is a
plain `weapons.ini` gun: `built_from` cannot use it, `turret_guns=0` and `side_grades=0` do not hide it, and `model=`
and `sound=` are looked up only in the shared `BoatCrewMod\models` and `BoatCrewMod\sounds`. Move it into the pack to
test those. A gun in a pack is read before `weapons.ini`, so a `weapons.ini` gun with the same name is the one
ignored.

### `[template]`

| Key | Required | What it does |
| --- | --- | --- |
| `label` | yes | The short gun name in the found gun's name (prefix word + label + suffix word, for example `Automated Bofors of Ruin`). Also shown on the crate reel. |
| `family` | yes | The slot family the gun goes into. Exact name, same capitals (see [Families](#families)). |
| `base` | yes | The stock gun (or stock torpedo choice) the found gun is a copy of. Stats, model, sound and price start from it. Affix filters (`bases`, `not_bases`, `min_seats`) are checked against it. Exact name (see [Base guns](#base-guns)). |
| `built_from` | no | Builds the gun on one of the mod's own guns (a turret gun or side-grade) instead of the plain stock gun. It takes that gun's stats, model, sound and price; the rolled effects are added after the mod gun's own edits. `base` must still be given. |
| `weight` | no | Relative chance among the allowed templates of the same pool. Default 1. 0 or less never rolls. |

About `family`:

- A template only rolls when the current boat has that family.
- If no template fits the boat, every gun template is allowed.
- A torpedo family makes it a found torpedo. Found torpedoes are rolled from a separate pool (`torpedo_share`).

A template is dropped at load if it is missing `label`, `family` or `base`. The log says
`<file>: template 'X' is missing a required key; skipped`. `built_from` alone is not enough.

About `built_from`:

- If the name is not one of the mod's guns, the template still rolls and the log says once:
  `'X': built_from 'Y' is not one of the mod's own guns; it is a plain <base>`.
- With `turret_guns=0` or `side_grades=0` in `drops.ini`, templates built on those switched-off guns never roll.
- All `built_from` templates in one family together get a fixed share of that family's drops (`mod_gun_share`).
  Their `weight` only decides how that share is split between them.

### `[affix]`

A found gun rolls 1 to 3 good affixes (`effect_counts`; this sets Common, Uncommon or Rare). Sometimes it gets one bad
affix on top (`drawback_chance`); then the good affixes draw from the top half of their ranges. Sometimes it gets one
cosmetic affix (`cosmetic_chance`).

| Key | What it does |
| --- | --- |
| `name` | Required. The effect's id. It is the default name word, what `excludes` refers to, and the key a pack uses to replace a built-in affix. |
| `kind` | `good`, `bad` or `cosmetic` (see the list below). Anything else, or no key, is `good`. |
| `roll` | The range the value `r` is drawn from, uniformly. Written `lo-hi`, for example `1.10-1.30`. Default `1-1`. A value that does not parse logs `roll 'v' is not lo-hi` and stays `1-1`. |
| `weight` | Relative chance among the affixes that fit. Default 1. `0` switches the affix off. |
| `text` | The effect's line in the description and on the crate reel, with [placeholders](#text-placeholders). Not required, but without it the line is empty. |
| `position` | `suffix` puts the name word after the label. Anything else, or no key, puts it before. See [How a found gun gets its name](#how-a-found-gun-gets-its-name). |
| `title` | The word used in the gun's name instead of `name`, for example `of Ruin`. |
| `slot` | `torpedo` = found torpedoes only. `any` = guns and torpedoes. Anything else, or no key = guns only. |
| `bases` | Comma-separated words. The affix only rolls when the template's `base` contains one of these words, with the same capitals. For example `bases=Bofors` matches `40 mm Bofors` and `40 mm Dual Bofors`. |
| `not_bases` | Same matching as `bases`. The affix never rolls when the template's `base` contains one of the words. |
| `not_built_from` | Same matching as `bases`, on the template's `built_from`. The affix never rolls when it contains one of the words. Templates without `built_from` are not affected. |
| `not_families` | Comma-separated family names (exact). The affix never rolls in these families. |
| `family_weight` | Comma-separated `Family:number` pairs. Multiplies the weight in that family, for example `Utility Weapon:4`. Has no effect on a `kind=cosmetic` affix. A bad pair logs `family_weight 'p' is not Family:number`. |
| `min_seats` | The base gun must have at least this many gunner seats. See the note below. |
| `excludes` | Comma-separated affix names this one never shares a gun with. Checked both ways. |
| `fragment_from` | Exploding shells burst into fragments that are copies of this stock gun's first ammo type. Use with `proj.set.fragmentCount`. Exact stock gun name. |
| `no_scale` | `1` = `effect_scale` (a testing aid in `[drops]`) leaves this roll alone. Use it for counts, chances and anything that is not a multiplier. |

The three kinds:

- **good** counts toward rarity and gives the gun its name word.
- **bad** is a drawback: at most one per gun, rolled on top of the good ones, text shown red, no name word.
- **cosmetic** is looks only: rolled separately, shown on the `Look:` line, no rarity, no name word, never touched by
  `effect_scale`.

**`min_seats`:** the mod counts a stock gun's seats from a boat that carries it. It looks at the boats loaded right now
(yours in port or in battle, and enemy boats in battle) and remembers the count until you quit the game. Until a boat
with that stock gun has been loaded this session, the count is unknown and the affix does not roll.

An affix is dropped at load if it has no name or no edit line. The log says
`<file>: 'X' is missing a required key (copy the whole block); it replaces nothing`. Any other unknown key logs
`<file>: unknown affix key 'k'`.

Two affixes that edit the same stat never roll together, even without `excludes`. See
[Two edits of the same stat](#two-edits-of-the-same-stat).

`effect_scale` stretches `r` toward or away from 1, but not on an affix with `no_scale=1`, not on one whose edits are
all `fx.` lines, and never on a cosmetic one.

#### How a found gun gets its name

A found gun is named prefix word + label + suffix word, for example `Automated Bofors of Ruin`. Only good affixes give
a word. The first good affix with no `position` gives the prefix word, and the first one with `position=suffix` gives
the suffix word; any others give none. The suffix word is dropped only when the gun has both a prefix and a suffix
word and the whole name is over 34 characters.

### `[unique]`

A Unique is rolled instead of a normal drop at `unique_chance` (or `unique_crate_chance` from crates). Its effects are
fixed.

| Key | What it does |
| --- | --- |
| `name` | Required. The gun's name. See the note below. |
| `base` | One or more exact stock gun names, comma-separated. **A matching `[template]` must exist**: one without `built_from`, with exactly this `base`, in a family the boat has. |
| `built_from` | Builds it on one of the mod's own guns. It rolls only on templates with the same `built_from`, and never if that gun is switched off. |
| `line` | One description line. Repeat the key for more lines; they show in order. Placeholders are **not** filled in here: write the numbers. |
| `flavor` | The quote shown in italics after the lines. Optional. |
| `weight` | Relative chance among the Uniques that fit the boat. Default 1. 0 or less never rolls. |
| `uses` | Missions it lasts, when `[drops] uses` is above 0. 0 or absent = `[drops] uses` + 3. Shipped Uniques use 8. |
| `fragment_from` | Same as on an affix. |
| `model` | An `.obj` file that replaces the gun's look (file name only). See [Models and sounds](#models-and-sounds). |
| `model_scale` | Size of the model. 1 = the `.obj` units are metres. Only 0.01 to 100 is accepted. |
| `model_material` | `own` keeps the `.obj`'s materials. Anything else uses the stock gun's materials. |
| `model_keep` | Comma-separated name prefixes of stock gun parts that stay visible under the model. |
| `sound_from` | The gun fires with this stock gun's sounds. If the name is not found, it keeps its base gun's sounds. |
| `sound` | A sound file played on each shot. See [Models and sounds](#models-and-sounds). |

**About `name`:** if you already have a gun with that name, or once had one that was scrapped or wore out, the new one
gets a number: `X 2`, `X 3` and so on. At every start of the game, a saved Unique named `X` or `X 2` (any number) takes
the current block's edits, `fragment_from` and `line`s, so you can rebalance it later (the model, sound and base gun
stay).

A Unique is dropped at load if it has no name, no edit line, or neither `base` nor `built_from`. The log has the same
`is missing a required key` line as for an affix. Any other unknown key logs `<file>: unknown unique key 'k'`.

### `[boat]`

Test feature. A new player boat: a copy of one of the six stock boats (its donor) with a class of its own, listed next
to the stock boats. The roster gives it to you for free. The copy keeps the donor's crew deck, so the donor also picks
where the crew can walk. Only packs can add boats; a `[boat]` block in `drops.ini` is ignored. Pack boats are for single
player (co-op is not supported). The guide [Making boat packs](BOAT-PACKS.md) explains each key, the model, placing
gun slots, testing and save safety, with the stock boats' slot names and positions.

| Key | What it does |
| --- | --- |
| `id` | Required. The boat's class and save name: 3 to 24 letters, digits or `-`, with at least one letter. **Never rename it** once a save has the boat. It must not be a stock class. If two blocks use one id (any case), the first one read counts. |
| `donor` | Required. The stock boat it copies, by class: `PT-109`, `PT-6`, `PT-20`, `PT-95`, `PT-658` or `PC-461`. |
| `title` | The type label on the roster card and the crew screen header. |
| `model` | An `.obj` hung on the copy, in the boat's own frame (see [Making the model](BOAT-PACKS.md#making-the-model)). `<model>_silhouette.png` next to it (512x171, white shape in alpha) becomes the picture on the roster card and the crew screen header. No model, no picture. |
| `hide` | Comma-separated exact names (same capitals) of donor parts hidden under the model. Works only when the model loads. `none` hides nothing. Unset on a PT-109 copy with a model hides the PT hull and deck dressing; unset on another donor hides nothing. |
| `strip` | Comma-separated object names of torpedo launchers or depth charge racks taken off the copy. On the PT-658 these differ from the save names. |
| `slots` | New gun slots: `Name:From:x:y:z;...`. Each is a copy of the donor slot whose object name is `From` (such as `Left Turret`, not its save name `Turret Slot Left`), at x, y, z metres in the boat's frame before `scale` (-20 to 20). Names must be new, also against the donor's save names; **never rename one**, saved guns are kept by slot name. |
| `hp` | Hull HP multiplier, 0.1 to 20. Default 1. |
| `scale` | Size of the whole boat, 0.5 to 6. Default 1. Crew stay normal size. |
| `camera` | Battle camera zoom-out, 0.5 to 12. Default: the `scale`. |
| `overboard` | Share of hits (direct hits and blasts) that can still throw a crew member of this boat overboard, 0 to 1 (0.05 = one hit in 20). Default 1, the game's own. A big boat draws fire from big guns, and the blasts can empty its deck. |

A number out of range logs a line and uses the default. Each boat logs a `boats: <id> from <file>: ...` line at start,
and `extra boat: registered <id> ...` (or `REFUSED: ...` with the reason) once the game has its boats.

A save stores a pack boat as its donor plus the key `MOD_BOAT=<id>`. If you remove the pack, the boat comes back as a
plain copy of its donor titled `<id> (pack missing)`, so the save keeps it; the save keeps the added slots' gun choices
while the pack is missing (seen for a boat that was not sailed). Without the mod, each pack boat loads as one more copy
of its donor (not tested).

## Models and sounds

`[item]` and `[unique]` blocks can give a gun its own look (`model=`) and an extra sound on each shot (`sound=`). Both
take a file name only, without a folder: `model=dragon_cannon` or `sound=dragon_roar`.

A folder pack keeps its files with it:

```
BoatCrewMod\packs\dragon-guns\
  guns.ini
  models\dragon_cannon.obj
  models\dragon_cannon.mtl
  sounds\dragon_roar.wav
```

Where the mod looks for the file:

1. In a folder pack, the pack's own `models` (or `sounds`) folder first.
2. Then the shared `BoatCrewMod\models` (or `BoatCrewMod\sounds`) folder. A single-file pack only has this one.

Names with `..`, `:` or a leading `\` or `/` are refused, so nothing outside `BoatCrewMod` can be reached. A name
that starts with `packs\` is read from `BoatCrewMod` itself, so `packs\other\models\x` uses another pack's file. Two
folder packs can use the same file name without clashing. Keep folder and file names to plain English letters, digits,
`-` and `_`: the model and sound loaders may not find a name with accented or other letters.

**Models.** The `.obj` format and its rules (which parts recoil, turn or stay on the base, `model_material`,
`model_keep`, the game's own materials) are in the README:
[Custom gun models](../README.md#custom-gun-models-experimental). `.obj` is added to the name when it is missing.

**Sounds.**

- `.wav`, `.ogg`, `.mp3` and `.flac` files work. `.wav` is added to the name when it has none of these.
- The sound plays on top of the gun's normal firing sound, which stays. To change that one too, add `sound_from`.
- It plays once per shell, at most every 0.05 s per gun, so the barrels of a twin mount firing together give one
  sound. Copies still overlap when the file is longer than the time between shots, so keep the sound short for fast
  guns. Fragments of a bursting shell do not play it.
- It follows the game's effects and master volume sliders. Make the file as loud as it should sound; there is no
  volume key.
- It is heard at the gun, louder up close. Only your own guns play it: in co-op you do not hear another player's
  `sound=` file, only the gun's normal sound.
- It plays at a lower priority than the game's own sounds, so in a very loud battle it is the first to drop out.
- A Unique or found gun built on a pack gun (`built_from`) plays the pack gun's sound when it has none of its own.

## How an effect line is built

Every key that is not one of the block keys above is read as an edit. An edit changes one value in the game's data
for the gun. That value is called a field, for example `shotCooldown` (seconds between shots).

```
[prefix.]mul.<field>=<value>
[prefix.]set.<field>=<value>
```

The prefix picks what is edited:

| Prefix | Edits |
| --- | --- |
| (none) | The gun's stats: fire rate, magazine, reload and so on. On a found torpedo, the torpedo's stats. |
| `proj.` | The gun's shells, every ammo type. Each found gun gets its own copy, so stock guns are not changed. Ignored on torpedoes. |
| `mount.` | The gun's mount: seats, elevation limits, whether it needs a gunner. Ignored on torpedoes. |
| `sphere.` | How the gun picks targets. Skipped if the gun has no targeting setting. Ignored on torpedoes. |
| `fx.` | Not a game field. The value is stored on the gun and read by the mod's own code. See [Effect keys](#effect-fx-keys). |

`mul.` multiplies the field. Whole-number fields are rounded. A whole-number field that is "infinite" (crew weapons'
carried ammo) stays infinite. `mul.` on a true/false or a list-of-names field logs `unsupported field type` and is
skipped.

`set.` replaces the field. Whole numbers are rounded. True/false fields are true when the value is not 0.

For `fx.` keys, `mul` and `set` behave the same: the value is stored as written. Always write `fx.set.`.

Field names are case-sensitive and are **not checked at load**. See [Checking your pack](#checking-your-pack).

### Two edits of the same stat

Two affixes that edit the same stat never roll together, even without `excludes`. The stat is the prefix plus the
field name. `mul` and `set` count as the same. `MuzzleVelocity`, `MuzzleVelocityRealistic` and `timeScale` count as
one stat. `Inaccuracy` counts as `Accuracy`. `fx.` names count too.

### Values

The value is one of these, written exactly as shown:

| Value | Means |
| --- | --- |
| `$r` | The affix's rolled value. |
| `1/$r` | 1 divided by `r` (1 if `r` is 0 or less). For fields that work the other way round, like `shotCooldown` and `reloadCooldown`. |
| `2-$r` | `2 - r`, at least 0.1. Kept for old files. |
| `2.5*$r-1.5` | `2.5 x r - 1.5`, at least 1. Made for the Wild drawback: with `roll=1.2-1.4`, `$r` raises damage by 20-40% and this value makes the spread 50-100% wider. Show it with `{spread}`. |
| a number | That number. |

Anything else is read as a plain number: the leading digits are used, or 0 if there are none. So `0.5*$r` is read as
`0.5`, `1 / $r` (with spaces) as `1`, and `$r*2` as 0. Words do not work in an `[affix]` or `[unique]`: `true` and
style names like `Shell` are read as 0. Use `1` for true, `0` for false, and the number for a style (see `style`
below). In an `[item]`, a `set.` line also takes `true`, `false` and the style names (`proj.set.style=Shell`).

In a `[unique]` the value of `r` is always 1, so write plain numbers there.

### Text placeholders

These work in `[affix] text=` only, not in `[unique] line=`.

| Placeholder | Shows | Example |
| --- | --- | --- |
| `{pct}` | How far `r` is from 1, as a percent with a + or - sign. Write it as `{pct}%`. | r=1.3 gives `+30`, r=0.8 gives `-20` |
| `{abs}` | The same number without the sign. | r=0.7 gives `30` |
| `{val}` | `r` as a percent, for chances and fractions. | r=0.25 gives `25` |
| `{int}` | `r` rounded to a whole number, for counts, seconds and RP. | r=4.6 gives `5` |
| `{spread}` | How much wider the spread gets with `2.5*$r-1.5`, as a percent. | r=1.3 gives `75` |

**Text colour.** The text is split into parts at each comma followed by a space. Each part is coloured on its own:

- In a good affix (and in a Unique `line`), a part that starts with `-`, `but ` or `WARNING` is red.
- In a bad affix, every part is red except one that starts with `+`.

## Stat keys

These are the fields the mod's own content uses. Any other number field of the same kind (gun, shell, mount or
torpedo) works too. See [Finding other field names](#finding-other-field-names).

### Gun stats (no prefix)

| Key | What it is | Notes |
| --- | --- | --- |
| `roundsPerMinute` | Fire rate shown on the stats panel. | Pair with `shotCooldown` (as `1/$r`). 0 on rockets and mortars, so a `mul` does nothing there. |
| `shotCooldown` | Seconds between shots. This sets the real fire rate. | 0 on rockets and mortars. In a Unique write the inverse number (fire rate x1.5 goes with `0.667`). |
| `reloadCooldown` | Seconds to reload one magazine. | Below 1 is faster (`1/$r`). The stats panel rounds it to whole seconds. |
| `MagSize` | Rounds per magazine. | Whole number, rounded. Mortars have 1, so x1.5 gives 2. Pair with `MaxAmmo`. `set.MagSize=100` gives an exact size. |
| `MaxAmmo` | Total rounds carried. | Whole number. Crew weapons carry infinite ammo; a `mul` leaves that alone. |
| `Accuracy` | The gun's accuracy score, a whole number from 0 to 100. | `set.Accuracy=85` gives an `[item]` its own accuracy. Never `mul.` it: use `mul.Inaccuracy`. |
| `Inaccuracy` | Not a real field: scales the spread (`100 - Accuracy`). | `mul.` only; a `set.` is skipped. 1.25 = 25% wider spread. Do not use `mul.Accuracy`: it scales the score, not the spread. No effect on mortars, howitzers and the 37 mm AT (accuracy 99-100). |
| `engagementDistance` | Metres within which the crew pick targets. | |
| others | `ammoPerFill`, `burstNumberOfShots`, `burstCooldown`, `price` | Used by the mod's own guns. |

### Projectile stats (`proj.`)

| Key | What it is | Notes |
| --- | --- | --- |
| `BaseDamage` | Direct-hit damage. | Pair with `SplashDamageBase`. A `set.` is skipped on smoke rounds. |
| `SplashDamageBase` | Blast damage. | Only works when `SplashDamage` is on. |
| `SplashDamageRange` | Blast radius, metres. | |
| `SplashDamage` | 1 = the shell's blast does damage. | `set.` only. |
| `MuzzleVelocity` | Shell speed. Also sets the aim lead and the gun's maximum range. | Pair with `MuzzleVelocityRealistic`. See [Changing shell speed](#changing-shell-speed). |
| `MuzzleVelocityRealistic` | The real-world speed the realism slider blends toward. | Pair with `MuzzleVelocity`. |
| `timeScale` | Runs the shell's flight in slow (below 1) or fast motion. Range and aim stay stock. | Always add `proj.mul.FrameLifeTime=1/$r`. A slow shell that does not steer misses moving targets, so use it with `fx.set.seek`. |
| `FrameLifeTime` | How long a shell lives. | Use `mul.` only: the stock value differs from shell to shell. Lifetime and speed set the farthest a shell can go; rockets get their reach from it. |
| `projectileWidth` | Tracer thickness **and** hit radius: wider shots hit more easily. | Pair with `projectileLength`. |
| `projectileLength` | Drawn tracer length. Looks only. | 0 = no tracer. |
| `deflect` | 1 = a shot that hits the water skips once. | `set.` only. Not a ricochet off ships. |
| `fragmentCount` | Fragments an exploding shell bursts into. | Needs `fragment_from=` in the same block, or nothing happens. |
| `fragmentInheritSourceVelocity` | Share of the shell's speed the fragments keep. | Shipped content uses 0.3. |
| `proximity` | 1 = air-burst fuse: the shell bursts near the gun's target. | `set.` only. Use with the two keys below and `SplashDamage=1`. |
| `proximityMaxErrorSeconds` | Random fuse timing error. | Shipped 0.03. |
| `proximityOffsetSeconds` | Fixed fuse shift. Negative bursts early. | Shipped 0. |
| `slowStart` | 1 = the shell leaves the barrel slowly, then speeds up to its normal speed. Its path stays the same. | `set.` only. Use with the two keys below. Shipped on the 380mm RW 61. |
| `slowStartFactor` | Share of its speed the shell starts at. | Shipped 0.2. |
| `slowStartRecoveryTime` | Sets how long the shell takes to reach full speed. | Shipped 1.2, which gives about 2 seconds. |
| `style` | Shell look: 0 BasicWhite, 1 BasicYellowish, 2 BasicYellow, 3 Rocket, 4 Rocket_ASW, 5 Shell. | `set.` only. A number; in an `[item]` the name works too. |
| others | `fragileTransmitter`, `assistFactor`, `ignoreUnderwaterDamage` | Set on the Hedgerow's bombs to the Mousetrap rocket's values (1, 1 and 0), so they still hurt submarines. |

#### Changing shell speed

- Always change `MuzzleVelocity` and `MuzzleVelocityRealistic` by the same factor. Otherwise players with the
  velocity realism slider up lose the effect.
- When you lower the speed, raise `FrameLifeTime` by about `1/r`, or the shells expire before they reach the old range.
- Cutting the speed to about 0.4 or less can leave the gun unable to fire at all. For slow shells, use `timeScale`
  instead.

### Mount (`mount.`) and targeting (`sphere.`)

| Key | What it is | Notes |
| --- | --- | --- |
| `mount.set.requiresCrew=0` | The gun fires with no gunner. | Pair with `sphere.set.constrainTargets=0`. Pointless on Rockets and Crew Weapons. The mod gives a gun with 0 engagement range 3000 m, and lets a gun that cannot elevate (player mortars) lob. |
| `mount.set.seatsRemoved` | Not a real field: removes this many gunner seats. | At least 1 seat stays. Add `min_seats=2` to the affix. |
| `mount.set.gunSad` / `gunHappy` | Lowest and highest aim angle, in degrees from level. Negative is below level. | For example `gunSad=-5`, `gunHappy=30` aims from 5 degrees down to 30 up. Use `set.`. |
| `mount.set.barrage` | 1 = the gun lobs its shots and does not check that a target is inside its elevation limits. | The game's own enemy mortars use it. The mod sets it on crewless player mortars. |
| `sphere.set.constrainTargets=0` | The gun picks any enemy in range, not only marked targets. | |

### Torpedo stats (no prefix, on `slot=torpedo` affixes and torpedo Uniques)

| Key | What it is | Notes |
| --- | --- | --- |
| `damage` | Warhead damage. | Depth charges are torpedo types too; add `bases=Torpedo` to keep an affix off them. |
| `damageRange` | Warhead blast radius, metres. | |
| `thrust` | Engine force. This is what makes a torpedo faster. | Pair with `terminalVelocity`. |
| `terminalVelocity` | Only used to aim the game's own radar homing ahead of the target. It does **not** set the speed. | |
| `despawnDistance` | Run length, metres. | |
| `hitboxRadius` | How far from a hull the armed torpedo goes off. | |
| `detectionByEntityChanceMultiplier` | How easily enemies spot it. 0 = never spotted, never dodged. | |
| others | `armingTime`, `detectionDistance`, `idleDepth`, `radarGuided`, `radarArcAngle`, `radarRange`, `unitMass`, `drag` | |

Use `mul.` on torpedo stats. In co-op, a `set.` of `damage`, `damageRange`, `thrust`, `terminalVelocity`,
`despawnDistance` or `hitboxRadius` on another player's torpedo is dropped.

### Finding other field names

- The game's Dump files: `<game>\Boat Crew_Data\GameData\Definitions\Dump\{Guns,Projectiles,Torpedoes,Entities}\*.BCI`.
  Each `key: value` line is a field name and its stock value. With the mod installed, the game writes them only at a
  launch where `Dump\Guns` is missing or holds no non-empty file. To get fresh ones (after a game update, say), delete
  the `Dump` folder and start the game. At that launch the files are 0 bytes for about 2 minutes, and a save loaded in
  that time may load slowly.
- Mount and targeting fields are not in the Dump. Their names come from a tool that lists the game's code (an IL2CPP
  dumper), or from trial and error with the log.
- With `debug=1` in `drops.ini`, `weaponmod.log` has `catalogue:` lines that list the base gun names per slot family
  (written once per family, when a boat with that slot is first built).

## Effect (`fx`) keys

How `fx` values work:

- The value is used exactly as written.
- 0, or no key, means off, unless a default is listed.
- For a key with a default, 0 means "use the default". You cannot set such a key to 0.
- If a gun has the same `fx` key twice, only the first one counts. The values are not added.
- A misspelled `fx` name is accepted and does nothing.

Unless a row says otherwise, these work on found guns and Uniques on your own boat only, not on stock guns and not on
another co-op player's guns.

### On kill

| Key | What it does | Value |
| --- | --- | --- |
| `killAmmo` | A kill refills this share of the gun's ammo (`Salvaged ammo`). | 0-1 (1 = full). Half for plane kills. Does nothing on Crew Weapons (they have endless ammo). |
| `killRepair` | A kill heals your most damaged hull part that is not destroyed by this share of its max HP. | 0-1. Half for plane kills. |
| `killRP` | A ship kill pays this many RP (`Bounty: +N RP`). Planes pay nothing. | RP, rounded. |
| `rally` | Each kill gives every downed crew member this many seconds more before they bleed out. | Seconds. |
| `overkill` | When this gun's hit sinks a ship, this share of the leftover damage hits the nearest other enemy within 300 m. Once per death. Off on a co-op client. | Fraction, for example 0.5-1.0. |

These keys have not been tested with torpedo kills.

### Damage conditions

| Key | What it does | Value |
| --- | --- | --- |
| `giantSlayer` | Damage multiplier against Rare and Elite enemies. An affix with it does not roll while Rare/Elite enemies are off. | Multiplier, for example 1.4-1.8. |
| `salvo` | Damage multiplier for the gun's first magazine each battle (at least 6 shots). | Multiplier, for example 1.6-2.2. |
| `closeBonus` | Damage multiplier on hits closer than `closeDist`. | Multiplier. |
| `closeDist` | Range for `closeBonus`. | Metres, default 400. |
| `longBonus` | Damage multiplier on hits farther than `longDist`. Ships and planes. | Multiplier. |
| `longDist` | Range for `longBonus`. | Metres, default 1000. |
| `vetPerKill` | The first gunner to get a kill with this gun is bonded to it. Each of their later kills adds this much damage while they man it. Lost if they die, go missing or are captured. Needs a gunner. | Fraction per kill, for example 0.03-0.06. |
| `vetCap` | Kills that count for `vetPerKill`. | Default 10. |
| `mark` | A hit marks the ship: all your guns, stock ones too, do this much extra damage to it. | Fraction, for example 0.15-0.30. |
| `markTime` | How long the mark lasts. Each hit restarts it. | Seconds, default 8. |
| `brittle` | Drawback: the hull part of this gun's slot takes this times the damage. | Multiplier above 1. |

The bonuses from `giantSlayer`, `salvo`, `closeBonus`, `longBonus` and `vetPerKill` are added together as
`(multiplier - 1)` and capped at +200% per hit. `mark` multiplies on top of that. If a gun has both `closeBonus` and
`longBonus`, the close one is checked first.

### Crits and chains

| Key | What it does | Value |
| --- | --- | --- |
| `critChance` | Chance per shot of a critical hit (x `critMult`). | 0-1. |
| `critMult` | Damage multiplier of a crit. | Default 3. |
| `nthShot` | Every Nth shot each battle is a critical hit (x `nthMult`). | Whole number. |
| `nthMult` | Damage multiplier of the Nth-shot crit. Scales direct-hit damage, not the blast. | Default 3. |
| `chain` | Most leaps per shot. A shot that hits leaps to the nearest other enemy (ship or shore target) within 400 m. If none is near, it hits the same target again while it is afloat. | Whole number, shipped 6. |
| `chainChance` | Chance of the first leap. | 0-1, default 1. |
| `chainDamage` | Each leap's damage as a share of the shot it leapt from. | Default 0.5. |
| `chainDecay` | Each further leap's chance is the previous one times this. | Default 1 (no decay). |

Crits and chains work on any gun that fires shells, rockets and crew weapons included. Not on torpedoes.

### Shells and homing

| Key | What it does | Value |
| --- | --- | --- |
| `seek` | Shells steer toward their target at this turn rate and keep their speed. | Degrees per second, for example 60-90. |
| `kick` | Each shell shoves your boat backward, plus a little lift, with a boom. The shove brings the boat up to this backward speed; if it is already moving back that fast, nothing is added. | Metres per second. |
| `saveAmmo` | Chance a shot uses no ammo. | 0-1. |

### Crew and gunner

| Key | What it does | Value |
| --- | --- | --- |
| `allKnowing` | While you aim this gun by hand, your crew fire at every enemy in sight, not only marked ones. Only works on hand-aimed slots (Utility Weapon, Rockets). | Above 0 = on. |
| `steady` | Each fresh hit on a ship adds a stack. A hit on your crew then has stacks x this chance of not throwing them overboard (max 95%). Shared by the whole boat. | Fraction per stack, for example 0.04-0.08. |
| `steadyCap` | Most stacks. | Default 10. |
| `steadyDecay` | Seconds for one stack to fade. | Default 3. |

`rally` and `vetPerKill` (above) are also crew effects.

### Torpedoes

These work on found torpedoes (`slot=torpedo` affixes or torpedo Uniques) and do nothing on guns.

| Key | What it does | Value |
| --- | --- | --- |
| `torpSeek` | The torpedo steers onto the nearest enemy ship ahead (within 75 degrees and 2000 m). Turns off the game's own radar homing on it. | Degrees per second, for example 20-35. |
| `chomp` | Look: a yellow ball with a chomp sound. `2` = the same ball wearing a bow; its `torpSeek` prefers a ship no other homing torpedo is after. | 1 or 2. |
| `skim` | Look: the torpedo skips across the surface like a flying fish. The real torpedo stays at its depth. Cancels `leap`. | Above 0 = on. |
| `crawl` | Look only: a commando crawling on the water. "Never spotted" needs `set.detectionByEntityChanceMultiplier=0` as well. | Above 0 = on. |
| `leap` | Look: the model leaps out of the water about every this many seconds. The torpedo itself runs on unchanged. | Seconds, at least 2. |
| `dud` | Chance per launch that the torpedo never goes off and runs to the end of its range. | 0-1. |
| `torpScale` | Size of the torpedo's model. Looks only; the hit size stays stock. | Default 1. |

### Looks and economy

| Key | What it does | Value |
| --- | --- | --- |
| `tracerColor` | Tracer colour. Ignored if the gun also has `proj.set.style`. | 1 green, 2 purple, 3 cyan, 4 orange, 5 pink, 6 white. |
| `gunScale` | Size of the mounted gun. Above 1.7, crew seats stay at the stock spots so they can reach. | Default 1. |
| `priceCut` | The found gun or torpedo costs this share less RP. | Strictly between 0 and 1. |
| `usesCut` | Cuts the gun's missions by this share when it is rolled (at least 1 left). Does nothing on a Unique, and nothing when `[drops] uses=0`. | Strictly between 0 and 1. |

Internal keys, do not use: `fx.set.paint`, `fx.set.crewOffsetX`, `fx.set.crewOffsetY`, `fx.set.crewOffsetZ`,
`fx.set.pivotOffsetX`, `fx.set.pivotOffsetY`, `fx.set.pivotOffsetZ`, `fx.set.smoke`, `fx.set.raft`, `fx.set.dave`.
They are written by the mod itself or only work on its built-in items.

## Families and base guns

### Families

Gun families: `Tub Turret`, `Utility Weapon`, `Heavy Weapon`, `Heavy+ Weapon`, `Medium Weapon`, `Rockets`,
`Crew Weapons`.

Torpedo families: `New Standard Torpedo Slot`, `Rear Torpedo Slot`, `Sub Chaser Side Slot`. The code also knows
`Sub Chaser Depth Charge Rack Slot`, `Secondary Slot` and `Depth Charge Slot`, but no shipped template uses them.

### Base guns

Stock gun names used in the shipped templates (for `base`, `fragment_from` and `sound_from`):

`30 Cal Dual MG (Lewis)`, `M1919 Browning`, `M2 Browning`, `20 mm Oerlikon`, `20 mm Oerlikon Twin`, `40 mm Bofors`,
`40 mm Dual Bofors`, `M45 Meat Chopper`, `20 mm Elco Thunderbolt`, `3-inch Gun Player`, `5-inch 25 Gun Player`,
`M3 37 mm AT`, `M4 37 mm Autocannon`, `M2 60 mm Mortar`, `M1A1 75 mm Howitzer`, `M2 107 mm Mortar`, `Mousetrap Mk20`,
`X50 Rocket Launcher`, `Mk50 Rocket Launcher`, `Mk50 Modded Launcher`, `M1918 BAR`, `Bazooka`,
`M1919 Browning Handheld`, `M7 Grenade Launcher`.

Stock torpedo choices: `Mk 13 Torpedo x1`, `Mk 14 Torpedo x1`, `Mk 18 Torpedo x1`, `Mk 24 Torpedo x1`,
`Mk 8 Torpedo x1`, `Mk 15 Torpedo x1`, `Mk 24 Torpedo x2`. These are the launcher choice names weaponmod.log lists
under `torpedo slot ... offers`.

The mod's own guns, for `built_from` (as used in the shipped templates):

`Twin Vickers K`, `Twin Vickers .50`, `Twin Type 93`, `2 cm Flak 38`, `Type 96 25 mm`, `M4 Barge Buster`,
`Breda 20/65 Mod. 40`, `Madsen 20 mm`, `Polsten 20 mm`, `Twin MG 34`, `Twin DShK`, `2 cm Flak 30`,
`Solothurn S-18/100`, `QF 2-pdr Pom-pom`, `3.7 cm Flak M42`, `QF 6-pdr Molins`, `8.8 cm Flak 36`,
`Type 96 25 mm Triple`, `2 cm Flakvierling 38`, `8 cm Type 3`, `10 cm Type 98 Twin`, `QF 4.7-inch Mk IX`,
`Type 96 25 mm Twin`, `M1 81 mm Mortar`, `M18 57 mm Recoilless`, `Type 92 70 mm`, `7.2-inch Woofus`, `Land Mattress`,
`Thompson M1928`, `Johnson M1941 LMG`, `Boys AT Rifle`, `T-34 Turret 76 mm`, `1.1-inch Chicago Piano`,
`QF 2-pdr Single`, `QF 2-pdr Octuple`, `3.7 cm SK C/30`, `Breda 37/54 Twin`, `10.5 cm SK C/32`, `155 mm M1 Long Tom`,
`MG 151/20 Drilling`, `Holman Projector`, `7.5 cm Pak 40`, `45 mm 21-K`, `Type 1 47 mm AT`, `Blacker Bombard`,
`380mm RW 61`, `16-M-8 Katyusha`, `M-13 Katyusha`, `4.5-inch Beach Barrage Rocket`, `20 cm Naval Rocket`, `Hedgerow`,
`M2 Stinger`, `M1 Garand`, `Bren Mk I`, `PIAT`, `Type 89 Knee Mortar`.

A pack's own `[item]` guns can be used in `built_from` too, by their `name`.

Torpedo side-grades: `21-inch Mk VIII`, `Mk 14 Magnetic`, `45 cm Whitehead`, `45 cm Whitehead x2`, `Type 93 Long Lance`.

weaponmod.log prints each of the mod's guns with its final numbers in a `turret gun / side-grade` line.

## A full example pack

Save as `BoatCrewMod\packs\salvage_yard.ini`.

```ini
# Salvage Yard: one extra template, four affixes, one replaced affix, one Unique.

# Another Bofors entry. Templates are always added, so Bofors drops get a bit more common.
[template]
label=Bofors
family=Heavy Weapon
base=40 mm Bofors
weight=0.5

# A gun effect with a trade-off in its text.
[affix]
name=Scavenger
kind=good
position=suffix
title=of Scrap
no_scale=1
roll=0.20-0.40
text=kills refill {val}% of its ammo, -10% damage
fx.set.killAmmo=$r
proj.mul.BaseDamage=0.9
proj.mul.SplashDamageBase=0.9

# A drawback.
[affix]
name=Sticky Breech
kind=bad
roll=1.2-1.5
text=reload {abs}% slower
mul.reloadCooldown=$r

# A look.
[affix]
name=Hefty
kind=cosmetic
no_scale=1
roll=1.15-1.30
text=oversized gun ({pct}% size)
fx.set.gunScale=$r

# A torpedo effect. bases=Torpedo keeps it off depth charges.
[affix]
name=Long Legs
kind=good
slot=torpedo
bases=Torpedo
position=suffix
title=of the Deep
roll=1.3-1.8
text={pct}% range
mul.despawnDistance=$r

# Replaces the built-in Rapid with a smaller roll. A replacement must repeat every key it needs.
[affix]
name=Rapid
kind=good
not_families=Rockets
roll=1.10-1.30
text={pct}% fire rate
mul.roundsPerMinute=$r
mul.shotCooldown=1/$r

# A Unique on a stock gun. A [template] with base=40 mm Bofors exists, so it can roll.
[unique]
name=The Bookkeeper
base=40 mm Bofors
uses=8
line=every 4th shot is a x3 critical hit
line=kills refill 50% of its ammo
flavor=Every round accounted for.
fx.set.nthShot=4
fx.set.nthMult=3
fx.set.killAmmo=0.5
```

## A folder pack example: a new gun with its own model and sound

A pack that adds one gun, makes found copies of it drop, and adds a Unique built on it. The mod ships it, ready to
try, in `BoatCrewMod\packs\.examples\dragon-guns` (with a `[pack]` description and an `[affix]` too). That copy is
never read: copy the folder to `BoatCrewMod\packs\dragon-guns` and restart the game to use it. Lay it out like this:

```
BoatCrewMod\packs\dragon-guns\
  guns.ini
  models\dragon_cannon.obj
  models\dragon_cannon.mtl
  sounds\dragon_roar.wav
```

The model is your own `.obj` file, made as described in
[Custom gun models](../README.md#custom-gun-models-experimental). The gun is a copy of the 3-inch gun
(`base=3-inch Gun Player`). `model_keep` leaves the 3-inch's stand, base and hand crank in place, so your model only
needs the gun itself. The sound is any short `.wav`, `.ogg`, `.mp3` or `.flac` file.

`guns.ini`:

```ini
# Dragon Guns: one new gun, found copies of it, and a Unique built on it.

# The gun itself. It shows in the refit list of every Heavy and Heavy+ slot, for 4000 RP.
[item]
name=Dragon Cannon
family=Heavy Weapon,Heavy+ Weapon
base=3-inch Gun Player
price=4000
model=dragon_cannon
model_keep=Stand,US_3in_base,Bofors Hand Crank
sound=dragon_roar
description=A 3-inch gun dressed as a dragon. Fires half again as fast, and every shot roars.
# Change both: the stat card reads roundsPerMinute, the gun fires by shotCooldown.
mul.roundsPerMinute=1.5
mul.shotCooldown=0.667

# Found Dragon Cannons, one template per slot family: a template only drops on a boat that has its family. A found
# one fits every slot the Dragon Cannon fits. Each takes the gun's stats, model, sound and price, with its rolled
# effects on top.
# weight only splits the mod guns' fixed share of drops (mod_gun_share) between them. 0.3 is what most of the mod's
# own guns use (a few use 0.5 or 0.2), so this one drops as often as each of those.
[template]
label=Dragon Cannon
family=Heavy Weapon
base=3-inch Gun Player
built_from=Dragon Cannon
weight=0.3

[template]
label=Dragon Cannon
family=Heavy+ Weapon
base=3-inch Gun Player
built_from=Dragon Cannon
weight=0.3

# A Unique on the gun. It rolls only on the templates above (same built_from) and keeps the gun's model and sound.
[unique]
name=Old Hoardkeeper
built_from=Dragon Cannon
uses=8
# uses=8: it lasts 8 missions. line= and flavor= are only the text on its card; the lines after them do the work.
line=+50% blast radius
line=kills refill all of its ammo
flavor=It has been sleeping on a pile of shells.
proj.mul.SplashDamageRange=1.5
fx.set.killAmmo=1
```

To check it:

1. Start the game. `weaponmod.log` should have `packs\dragon-guns\guns.ini: 1 gun(s) of its own` and
   `packs\dragon-guns\guns.ini: 2 templates, 0 affixes, 1 uniques (0 replace earlier ones)`.
2. In the refit screen, the Dragon Cannon is in the list of any Heavy or Heavy+ slot. Fit it (4000 RP): the boat shows
   your model.
3. In battle, each shot plays the roar. The first shot writes
   `gun sound: 'Dragon Cannon' fired; it plays packs\dragon-guns\sounds\dragon_roar on each shot`.

To share the pack, zip the `dragon-guns` folder. Players unzip it into their own `BoatCrewMod\packs`.

## Checking your pack

`BoatCrewMod\weaponmod.log` has one line per pack file, with how many templates, affixes and Uniques it holds and how
many replace earlier ones, plus a `replaces the earlier 'X'` line for each replacement. A file with `[item]` blocks also
has a `<file>: N gun(s) of its own` line, written earlier in the log. Look for these lines:

| Log line | Means |
| --- | --- |
| `<file>: item 'X' repeats an earlier name; ignored` | An `[item]` named like a gun the mod ships or an earlier pack added. Rename it. |
| `<file>: an [item] is missing name, family or base; ignored` | A gun block without one of its three required keys. |
| `<file>: unknown key 'k'` | A key in an `[item]` that is neither a gun key nor a valid edit. |
| `<file>: item 'X' has the name of a stock gun; ignored` (or `of one of your found guns`) | Rename the gun. |
| `item 'X': base gun 'Y' not found in family 'Z'; a hidden placeholder keeps its position` | That slot family does not offer the `base` gun, or `base` lists a different number of guns than `family`. The gun does not show in that family. Written when a boat with that slot is built. |
| `gun model: <path> not found; 'X' keeps its look` | The `.obj` is in neither the pack's `models` folder nor the shared one. |
| `gun sound: 'v' could not be loaded from <path> (FMOD result n)` | The sound file is missing or not a format the game can read. The gun keeps only its normal sound. Written on its first shot. |
| `gun sound: 'X' fired; it plays v on each shot` | The sound works. Written once per gun per game start. |
| `<file>: unknown template key 'k'` (or `affix`, `unique`) | A key that is neither a block key nor a valid edit. It is ignored. Usually a typo, like `txt`. |
| `unknown section ...; its lines are skipped` | A `[...]` block name the pack reader does not know. |
| `<file>: template 'X' is missing a required key; skipped` | A pack `[template]` without `label`, `family` or `base`. It is dropped. |
| `<file>: 'X' is missing a required key (copy the whole block); it replaces nothing` | An `[affix]` or `[unique]` without a required key. It is dropped. `X` is empty when the name is the missing key. In `drops.ini` a `[template]` logs this line too, as `label (family)`. |
| `<file>: two blocks for 'X'; the last one counts` | The same file has two `[affix]` or two `[unique]` blocks with that name. In `drops.ini` also two `[template]` blocks with the same label and family. |
| `roll 'v' is not lo-hi` | The `roll` value did not parse. The affix uses `1-1`. |
| `family_weight 'p' is not Family:number` | A bad `family_weight` pair. |
| `'X': built_from 'Y' is not one of the mod's own guns; it is a plain <base>` | A misspelled `built_from`. |
| `edit 'f': no such field on <Class>` | A misspelled stat field. The gun is built without that edit. The line repeats every time the gun is built. |
| `edit 'f': unsupported field type ...` | `mul.` on a true/false or other non-number field, or a field the mod cannot write. |

A block missing a required key is logged (see the table), but it is still counted in the pack's line. The required
keys: `label`, `family` and `base` on a template; `name` and an edit line on an affix; `name`, an edit line and `base`
or `built_from` on a Unique.

Things the log does **not** tell you:

- A pack gun's `family` with a typo loads fine, but the gun never shows in any refit list.
- A misspelled `fx.` name is accepted and does nothing.
- A Unique with no matching `[template]` loads fine but never rolls.
- An affix with `min_seats` never rolls until a boat carrying that base gun has been loaded this session.
