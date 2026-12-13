# Making boat packs

This guide shows how to make a boat pack: a new player boat defined in a content pack. The short key reference is
the [`[boat]` section](CONTENT-PACKS.md#boat) of CONTENT-PACKS.md. This page explains each key, the model, the gun
slots, how to test a pack and how saves keep the boat.

Boat packs are a test feature. Pack boats are for single player.

## What a boat pack is

A boat pack adds one player boat (or several). Each boat is a copy of one of the six stock player boats, called its
**donor**: `PT-109`, `PT-6`, `PT-20`, `PT-95`, `PT-658` or `PC-461`. The copy gets a class of its own, its **id**, so
the game lists it next to the stock boats. The roster gives it to you for free. The stock boat stays as it was.

A pack can change:

- the type name on the roster card and the crew screen (`title`);
- the look: your own 3D model on the boat, with donor parts hidden under it (`model`, `hide`), and a roster card
  picture;
- the torpedo launchers and depth charge racks: take some off (`strip`);
- the guns: add gun slots, each a copy of one of the donor's own slots (`slots`);
- the hull HP (`hp`), the size of the whole boat (`scale`), the battle camera distance (`camera`) and how often hits
  throw the crew overboard (`overboard`).

What stays the donor's:

- **The crew deck.** The crew walk on the donor's walk map (the game's nav mesh for the deck), so they can only go
  where the donor's deck is. A new walk map would have to be baked in the Unity editor. Nobody has done that for this
  mod, so a pack cannot have one.
- **The crew count.** Added slots add gun seats, not crew.
- **The supply crate spots, the engine and the handling.** With `scale`, the hull, its colliders and its float points
  grow too, but the boat's mass and engine power do not. So a big boat is slow to handle: at 5x, in an older test
  build, it handled very slowly. How a scaled boat rides and turns has not been measured.
- **The shape that shells hit and the boat floats on.** The model is looks only: it has no colliders.
- **The gun choices of each slot.** A copied slot offers what its source slot offers.

## What has been tested

In the game, so far only on copies of the PT-109 (plus one PC-461 placeholder):

- Both example packs load and fight battles. Their models show on the boat in battle and in the loadout screen. Their
  titles and pictures show on the roster card, and the brig's also in the crew screen header.
- The added gun slots get crew and fire. The stripped torpedo tubes are gone.
- `scale=1.5`: the crew walk the bigger deck and stay normal size.
- `camera`, and `hp` (seen in the log).
- `overboard=0.05`, in one battle: one crew member was thrown overboard by a blast, against seven in a battle before
  the key existed.
- A save whose pack is missing loads the boat as a `(pack missing)` placeholder (seen with a PC-461 copy).

Not tested yet:

- A model, `hide`, `strip` or `slots` on any donor other than the PT-109. The PC-461 has only run as a placeholder.
- Switching between two copies of one donor over a long play, and three or more copies of one donor.
- Co-op.
- Removing a pack and putting it back.
- Loading a save that has a pack boat in the game without the mod.
- A boat in a single-file pack, and several `[boat]` blocks in one file.

## Folder layout

```
BoatCrewMod\packs\my-boat\
  boat.ini                         the [boat] block
  models\my_hull.obj               the model (model=my_hull)
  models\my_hull.mtl               its colours
  models\my_hull_silhouette.png    the roster card picture
```

- The mod reads every `.ini` file in `BoatCrewMod\packs`, and in each folder directly inside it. Deeper folders are not
  searched for `.ini` files. The file can have any name; the examples use `boat.ini`.
- A folder whose name starts with `.` is skipped. So `BoatCrewMod\packs\.examples` is never read.
- Files are read in name order, once, when the game starts. Restart the game after you change a pack.
- The `models` folder is optional. Without `model=` the boat keeps the donor's look.
- A `[boat]` block works only in a pack. In `drops.ini` it is ignored, and the log says so.
- One file can hold several `[boat]` blocks. Each `[boat]` line starts a new boat (not tested in game).
- A single `.ini` file in `BoatCrewMod\packs` can hold a boat too (not tested in game). Its model is looked up only in
  the shared `BoatCrewMod\models`.
- A pack file can also hold `[item]`, `[template]`, `[affix]` and `[unique]` blocks.

How lines are read (the same as in every pack):

- A line that starts with `#` or `;` is a comment. There are no comments at the end of a line: `hp=2 # tough` is
  refused, because the value is `2 # tough`.
- Keys are case-sensitive. `ID=` is an unknown key.
- The block header must be exactly `[boat]`. `[Boat]` is logged as an unknown section and its lines are skipped.
- Spaces around a key or a value are ignored.

## The example packs

The mod comes with two boat packs, switched on: `BoatCrewMod\packs\pt-gunboat` and `BoatCrewMod\packs\pirate-brig`.
A copy of each is also kept in `BoatCrewMod\packs\.examples` (in the source repository:
[packs/.examples](../packs/.examples)) as a template. That folder is never read.

- `pt-gunboat` (id `PT-109B`): a PT-109 with its four side torpedo tubes taken off and four more gun tubs. Each new tub
  stands in a drum from the pack's model, on the stock hull.
- `pirate-brig` (id `PT-Brig`): a PT-109 under a brig's hull, masts and sails, 1.5 times the size, with four broadside
  gun tubs. The sails are hidden in battle.

Both boats are in the roster from the first start. Check `BoatCrewMod\weaponmod.log` as described in
[Testing your pack](#testing-your-pack).

Don't edit them in place. Unzipping a new release over the game puts the shipped `boat.ini` and models back.
(`install.ps1` only adds a pack folder that is missing.) To make your own boat, copy one to a new folder name and give
it a new `id`. To switch an example boat off, use the PACKS tab in Mod Options and restart the game. It stays off
after you update the mod. Sail another boat first, and read [Saves](#saves): a boat whose pack is off becomes a
placeholder.

You can use both examples at once: their ids differ. The gunboat's id `PT-109B` is the class the old `drops.ini` test
keys gave their extra boat, so a save made with those keys keeps its boat. Guns in its added slots come back only
where the old `extra_boat_slots` used the same Names.

## The `[boat]` keys

| Key | Required | Value | Default |
| --- | --- | --- | --- |
| `id` | yes | 3 to 24 letters, digits or `-`, with at least one letter | |
| `donor` | yes | `PT-109`, `PT-6`, `PT-20`, `PT-95`, `PT-658` or `PC-461`, with these capitals | |
| `title` | no | Any text | The donor's type name |
| `model` | no | An `.obj` file name | None: the donor's look |
| `hide` | no | Part names, comma-separated | See [What to hide](#what-to-hide) |
| `strip` | no | Launcher names, comma-separated | None |
| `slots` | no | `Name:From:x:y:z`, entries separated by `;` | None |
| `hp` | no | 0.1 to 20 | 1 |
| `scale` | no | 0.5 to 6 | 1 |
| `camera` | no | 0.5 to 12 | Follows `scale` |
| `overboard` | no | 0 to 1 | 1 |

### How values are read

- A number must be a plain number: `1.5`, not `1,5` or `1.5x`.
- A number that is out of range or not a number is refused. The log says so, and the key goes back to its default,
  even if an earlier line in the block set it.
- When a key is in a block twice, the last line counts.
- A refused `id` or `model` keeps the value of an earlier line.
- A second `slots=` line replaces the first one.
- `grant=` is no longer needed: the roster gives you every pack boat. The log says so; delete the line.

### `id`

The boat's class. The game and your saves know the boat by it.

- 3 to 24 characters: letters `A-Z` and `a-z`, digits and `-`, with at least one letter. `PT-Brig` works. `PT` (too
  short), `123` (no letter), `PT 109` (a space) and `PT_109` (an underscore) are refused.
- It must not be a stock class (`PT-109`, `PT-6` and so on, in any capitals). If it equals the donor, the block is
  dropped at start. If it equals another stock class, the boat is refused once the game has its boats.
- If two blocks use one id (in any capitals), the first one read counts and the later ones are dropped. Pack files are
  read in name order. This is the opposite of `[affix]` and `[unique]`, where the last one counts. The first block wins
  even if it is refused later (a misspelt donor or a stock id): then no boat has that id this session.
- **Never change an id once a save has the boat, not even its capitals.** See [Saves](#saves).

### `donor`

The stock boat it copies, by class.

- Write it exactly, with the same capitals: `pt-109` is refused. Another pack boat's id cannot be a donor.
- It is checked once the game has its boats. A bad donor gives
  `extra boat: <id> (<file>) REFUSED: donor 'x' is not a stock player boat (player boats: ...)`.
- The donor decides the hull, the walk map, the crew, the crate spots, the engine, the starting loadout, the slots you
  can copy and the launcher names for `strip`. The hull HP starts from the donor's.

### `title`

- The type name on the roster card, and the title of the boat's header on the crew screen. Nothing else shows it: not
  the loadout screen and not the battle screen.
- Without it, the donor's name stays (`Elco 80'` on a PT-109).
- The boat's own name on the card, such as `PT-108 LIL' DUCK`, comes from the game, as for any new boat.

### `model` and `hide`

`model=my_hull` hangs `my_hull.obj` on the boat. `hide=` names the donor parts that are hidden under it. Both are
explained in [Making the model](#making-the-model).

Where the file is found:

1. In a folder pack, `packs\<folder>\models\my_hull.obj`, if it is there.
2. Otherwise `BoatCrewMod\models\my_hull.obj`.

`.obj` is added when the name does not end in it. A sub-folder works: `model=ships\brig`. A value that starts with
`packs\` is read from `BoatCrewMod` itself, so `packs\other\models\x` uses another pack's file. A value with `..` or
`:`, or one that starts with `\` or `/`, is refused.

The `boats:` line in the log shows where the mod looks. `model packs\my-boat\models\my_hull` means it found the file
in the pack. `model my_hull` means it did not, and it looks in `BoatCrewMod\models`.

### `strip`

Takes torpedo launchers or depth charge racks off the copy: `strip=Name,Name`.

- Each name must be the launcher's object name in the game data, exact, with the same capitals. The names for each
  donor are in [Reference: the stock boats](#reference-the-stock-boats).
- On the PT-658 the object names differ from the save names: use `Forward Left`, not `Torpedo Launcher FL`.
- Depth charge racks are launchers too, so they can be stripped.
- A stripped launcher is switched off and leaves the loadout. It is not saved, and it no longer counts toward the
  boat's RP value.
- The log has `gunboat (battle boat): launchers 6 -> 2, ...`. Names that matched nothing are listed after
  `not found among launchers:`. If no name matches at all, the normal log says nothing. So check that the line is
  there.

```ini
strip=Torpedo Launcher Side Tube FL,Torpedo Launcher Side Tube FR,Torpedo Launcher Side Tube RL,Torpedo Launcher Side Tube RR
```

### `slots`

New gun slots, each a copy of one of the donor's slots:
`slots=Name:From:x:y:z;Name:From:x:y:z`. See [Placing gun slots](#placing-gun-slots).

### `hp`

Hull HP multiplier, 0.1 to 20. Default 1.

- It multiplies the HP multiplier of the donor's boat type. The PT-109 type has x1.25, so `hp=2.5` gives every hull
  part x3.12. The log says `extra boat: PT-Brig: 13 hull parts at x3.12 HP (type x1.25, hp x2.50; ...)`.
- It acts only while you sail this boat. The game resets the multipliers at each battle start, and the mod sets them
  again within half a second.
- Current HP is scaled by the same ratio, so nothing is healed.
- The hull parts of the added slots get it too, on top of their own double HP.

### `scale`

Size of the whole boat, 0.5 to 6. Default 1.

- Everything on the boat grows: hull, colliders, float points, deck, seats, guns, added slots, the model and the kill
  marks. The crew are kept at normal size.
- The walk map still fits the bigger deck, because the crew's positions are worked out in the boat's own frame. This
  works in game at 1.5. An older test build ran a boat at 5x: it floated and fought, but the crew looked tiny on it,
  and it handled very slowly, because its mass and engine are not scaled. The crew walk was not checked at 5x.
- The model and the slot positions are written in the donor's unscaled size. `scale` multiplies them.
- The loadout screen shows the boat at the donor's size.
- The battle camera zooms out by the same factor, unless `camera` is set.
- Helm view (`Insert` in battle) lifts the eye on a boat bigger than 1. This is not tested yet.
- In battle the log writes `extra boat: <id> scaled x1.50 riding at y ...` every 5 seconds. It shows how high the
  boat floats.

### `camera`

Battle camera zoom-out, 0.5 to 12. Without it, the camera follows `scale`.

- It multiplies the donor's largest camera distance and its far bonus. On a PT-109 that is 27 m and 6 m.
- `camera=1` keeps the stock camera, even on a scaled boat.
- The total is capped at 425 m, because the game snaps the camera back above that.
- A refused value logs `0 is used`, which means: follow `scale`.
- Each battle on the boat opens zoomed out once.
- The log says `extra boat: PT-Brig camera x2.50: defaultMaxCameraDistance 27.0 -> 67.5, far bonus 6.0 -> 15.0`.

### `overboard`

The share of hits on this boat's crew that can still throw a crew member overboard, 0 to 1. Default 1, the game's own
rules.

- It acts on hits of more than 3 damage on the crew of the pack boat you sail, direct hits and blasts. Only this share
  of those hits keeps the game's overboard chance. For the other hits the mod sets that chance to 0 for that one hit:
  the hit still hurts, but throws no one overboard. `0.05` keeps one hit in 20.
- A big boat draws fire from big guns, and their blasts can empty its deck. Both examples use `0.05`.
- It changes only the roll of a hit. Crew who go over the side as the boat tilts or sinks, and gunners thrown off when
  their gun mount is destroyed, are not affected.
- It needs the mod's crew hit hook. The log at start must have
  `gun effects: Sure-Footed ready (CrewMember.hitFlash detoured)`. If it says `Sure-Footed is off`, `overboard` does
  nothing.
- After a battle the log has
  `boat pack, last battle: N hits on the crew, M kept off the overboard roll (<id> overboard=0.05)`. It is written when
  the battle ends, so not when the game closes mid-battle. This line has not been seen in a log yet.

### A full example

The gunboat example, `BoatCrewMod\packs\pt-gunboat\boat.ini`, with comments:

```ini
[boat]
# The class and save name. Never change it once a save has the boat.
id=PT-109B
donor=PT-109
title=PT Gunboat
# models\gunboat_tubs.obj, .mtl and _silhouette.png in this pack's folder.
model=gunboat_tubs
# No part has this name, so nothing is hidden: the drums stand on the stock hull.
hide=none
hp=3
# Two tubs per side. Port copies Left Turret, starboard copies Right Turret.
slots=Gun Tub Port Fore:Left Turret:-2.2:0.9:-2.4;Gun Tub Stbd Fore:Right Turret:2.2:0.9:-2.4;Gun Tub Port Aft:Left Turret:-1.7:0.9:-8.8;Gun Tub Stbd Aft:Right Turret:1.7:0.9:-8.8
# The four side torpedo tubes come off. The depth charge racks stay.
strip=Torpedo Launcher Side Tube FL,Torpedo Launcher Side Tube FR,Torpedo Launcher Side Tube RL,Torpedo Launcher Side Tube RR
overboard=0.05
```

## Making the model

### The frame

- Metres. 1 unit = 1 m.
- The origin is the donor boat's own origin (its root).
- +Y is up, +Z points to the bow, +X points to starboard. The mod hangs the model with no turn and no mirror, so the
  `.obj` coordinates are used as they are.
- Use the donor's unscaled size. `scale` grows the model with the boat.
- On a PT-109: Main Gun Fore is at z +6.45, Main Gun Aft at z -10.26, Right Turret at x +1.30, and the deck at y 1.1.

Put your deck at the donor's deck height (see the [reference](#reference-the-stock-boats)). The crew walk at that
height whatever your model shows. Only the PT-109's 1.10 has been checked in game, with the pirate brig's deck.

Keep the hull close to the donor's hull outline. Shells hit the donor's hull shape, not yours, so shots pass through
any part of your model that sticks out beyond it.

### The .obj file

The game's own OBJ loader reads the file. From its code:

- It reads `v`, `vn`, `vt`, `f`, `o`, `g`, `usemtl` and the first `mtllib` line. Other lines are ignored.
- Faces can be written `v`, `v/vt`, `v//vn` or `v/vt/vn`. Triangles and quads work. Larger polygons are split as a fan
  from their first corner, so triangulate any polygon that is not convex.
- Negative (relative) indices do not work: they put the corner at 0, 0, 0. Write normal indices, counted from 1.
- If any face of a part has no normal, the loader works out smooth normals for the whole part and drops the normals
  the file gave. A part is every object merged under one name (see [Part names](#part-names)).
- The back of a face is not drawn. Wind each face so that the normal `cross(b - a, c - a)` points out of the hull,
  the usual OBJ rule. The loader keeps the file's corner order, and the mod undoes the loader's mirror. The mod's own
  gun models (`tools/make_turret_models.py`) use this rule with one-way faces and show correctly in game. A one-way
  boat model has not been tried yet. The example scripts write every face twice, once each way round. That shows from
  both sides in game, but doubles the triangles.
- There is no limit on vertices or triangles. But only the first 128 parts get their `.mtl` colour; later parts keep
  the loader's material. Each part is drawn separately, with no lower-detail versions. The examples have 1344 and
  7180 triangles.
- The file is read once per game start. Restart the game after you change it.

### Part names

Each `o` (or `g`) name becomes a part. The loader cuts a name at its last underscore: `hull_0` and `hull_1` both
become `hull`, and are merged into one part. A name that ends in `_LOD` and digits keeps its underscore. A name with
no underscore stays as it is. This comes from the loader's code, and matches the game: the pirate model has 16
objects and loads as 7 parts.

Names that do something, by how they start (lower case, exact, only among the first 64 parts):

- `sails`: switched off during a battle on the boat you sail, and back on outside battle. Sails hide the deck from the
  battle camera.
- `masts`, `sails`, `rigging` and `flag`: switched off in the loadout screen, where the slot cameras look down from 6
  to 13 m above the deck.

Every other part is always shown.

### Materials and colours

- The mod reads `<model>.mtl` next to the `.obj`, with the same name, whatever the `mtllib` line says. Name the `.mtl`
  like the `.obj`.
- Keep the `mtllib` line naming this same `.mtl` (`mtllib my_hull.mtl`). The game's loader reads that line, not the
  mod. It uses the file for every material the mod does not replace: a part's second and later materials, and parts
  past the 128th. Without the line, those come out in the loader's plain default material, not their `Kd` colour.
- The gun-model rules in the README do not apply to a boat model: no `game.<name>` materials, no `stand`, `barrel` or
  `yaw` part names, no `model_scale` or `model_material`.
- For each part it takes the part's first material, finds `newmtl <name>` in that file, and reads the `Kd r g b` line
  under it (three numbers from 0 to 1, with a capital `K`). The part gets a plain lit colour of that value.
- There is no texture, shine, transparency or glow. A `Kd` line always wins, so a textured material with a `Kd` line
  loses its texture. A material without a `Kd` line keeps the loader's own material (not tested on boats).
- Only a part's first material is replaced. Its other materials keep the loader's material in their `Kd` colour,
  which shades differently (from the code, not checked in game). So give each part one material, and give each
  object a name without an underscore. The pirate example has merged parts with several materials (hull, deck, tubs,
  flag); its colours look right in game, but the shading is mixed.
- Material names must have no spaces.
- The examples call their materials `kd.<name>`. That is only a habit: any name with a `Kd` line works.
- The paint and camo choices in the loadout screen change only the donor parts you did not hide, not your model (from
  the code, not checked in game).

### What to hide

`hide` acts only when a model is set and loaded. Without a model, nothing is hidden.

- **`hide` not set, donor `PT-109`:** a built-in list hides the PT-109's hull and deck dressing: every part whose name
  starts with `PT-109_Body`, `PT-109_Frame`, `PT-109_FloorAndWalls`, `Ship_Structure_Intake`, `Ship_Decor_Radar`,
  `Rigged PT-Antenna`, `Ship_Decor_LifeBoat`, `FlagHorizontal`, `BoatObject_PANEL`, `BoatObject_Display`,
  `BoatObject_Throttle`, `PT-109_ROPE`, `Ship_Decor_LifeRing`, `Ship_Decor_Cargo_Net` or `WM kill marks`. The log
  says `48 stock meshes hidden in 23 parts`. It leaves the rudders, the wheel, the three propeller shafts, three deck
  hatches and the engine inside the hull. The hatches are on the centre line at z 4.1, 8.7 and -11.7, each about
  0.7 m square, with tops at y 1.22 to 1.27. So your model should cover them, or set `hide=PT Boat,Decor` (see the
  table below).
- **`hide` not set, any other donor:** nothing is hidden.
- **`hide=Name,Name`:** exact part names, with the same capitals, anywhere under the boat. Every part with that name
  is hidden, with everything under it. A name that no part has, such as `none`, hides nothing. The gunboat uses
  `hide=none`, so its drums stand on the stock hull.

Notes:

- Hidden parts are only not drawn. Their colliders, the floating and the crew deck stay.
- Hull parts often come in detail levels: `PT-109_Body_LOD0` to `_LOD3`. An exact name hides one level only. List
  every level, or name the group above them.
- Never hide these groups of the boats: `Weapon Systems` (the guns), `Targeting` (the aim and range circles),
  `Crew`, `Launchers`, `Resources`, `Hull Components`, `Physics Points`, `Nav`, `Misc`, `Camera Point`,
  `Customization Camera` (`Camera Positions` on the PC-461), `Color Schemes` and `Commands`. Do not hide `Model`
  either: many gun parts have that name.

Lines that hide a donor's whole look, read from the game data (not tested; if the engine shows, add
`PT Engine Mounter`, or `Sub Chaser Engine Mounter` on the PC-461):

| Donor | `hide=` |
| --- | --- |
| PT-6 | `PT Boat,Decor,FlagHorizontal American` |
| PT-20 | `PT Boat,Decor` |
| PT-95 | `PT Boat,Decor,FlagHorizontal American` |
| PT-109 | `PT Boat,Decor` |
| PT-658 | `PT Boat,Decor,FlagHorizontal American,Rigged PT-Antenna` |
| PC-461 | `PC-461,Decorations,FlagHorizontal American,Searchlight` |

**Kill marks.** The mod paints kill tallies on the player boats' hulls.

- A PT-109 copy with a model and `hide` not set gets no tallies: the hull they hang on is hidden.
- Any other pack boat gets them on the donor's hull part. If `hide` hides that hull, the tallies may float where the
  old hull side was (not tested). A model hull at least as wide covers them. `kill_marks=0` in `drops.ini` hides all
  tallies.

### The roster card picture

- File: `<model>_silhouette.png`, next to the `.obj`. For example `models\pirate_hull_silhouette.png`.
- Size: exactly 512 x 171 pixels. The mod cuts that rectangle from the image. A smaller image will most likely fail,
  and from a larger one only the bottom-left 512 x 171 shows (not tested).
- Style, like the stock pictures: pure white, with the shape in the alpha channel (transparent background). A side
  view with the bow to the right.
- It shows on the roster card and in the crew screen header.
- It is used only with `model=`. Without the file, the card keeps the donor's picture and the log says
  `boat roster: ... missing or unreadable ...`.
- It is read once per game start. Restart the game after you add or change it.

`tools/silhouette.py` draws one from your model:

```
python tools/silhouette.py <model.obj> <out.png> [yaw]
```

- It needs Pillow (`pip install pillow`).
- It draws a side view, turned `yaw` degrees off the side (default 30) so square sails show.
- It draws only your `.obj`. If your model stands on the donor's hull (`hide=none`), the hull is missing from the
  picture. The gunboat's picture was drawn from the game's own PT-109 meshes plus the drums, with a script that is not
  in the repository.

### Worked examples

Two scripts in `tools` write the example models. Run them from the repository root:

```
python tools/pirate_hull.py <folder>
python tools/gunboat_tubs.py <folder>
python tools/silhouette.py <folder>/pirate_hull.obj <folder>/pirate_hull_silhouette.png
```

- `pirate_hull.py` writes `pirate_hull.obj` and `pirate_hull.mtl`, the same files as in the example pack. It needs no
  packages. It shows how to build a hull, deck, rail, gun tubs on the slot spots, masts, rigging, sails and a flag in
  the PT-109 frame, with boxes and cylinders.
- `gunboat_tubs.py` writes `gunboat_tubs.obj` and `.mtl`. It uses the pirate script's mesh helper. It checks each drum
  against the hull half-width typed next to it in its `TUBS` table. Update that number when you move a drum.
- Both scripts name their objects `<part>_<n>`, one per material, and the loader merges them back (see
  [Part names](#part-names)).

### From Blender (not tested)

Nobody has tested a Blender export in the game. These settings follow from the frame above:

- Export as Wavefront OBJ with scale 1 and the default axes (Forward -Z, Up Y). Tick Normals, Triangulate Faces,
  Materials and Apply Modifiers.
- With these settings, the bow must point to Blender's -Y, and up is Blender's +Z.
- Blender's +X becomes the game's +X, which is starboard. But in Blender, looking from the stern to the bow, +X is on
  your left. So either build the boat mirrored (starboard at +X), or build it the usual way, then scale X by -1, apply
  the scale and recalculate the normals outside before you export.
- A point from this guide, game (x, y, z), is Blender (x, -z, y) in the mirrored build. For example the PT-109's
  Right Turret at (1.30, 0.93, 0.55) is Blender (1.30, -0.55, 0.93), and the deck at y 1.1 is Blender Z 1.1.
- Give each object a name without underscores and one material.
- Blender most likely writes `Kd` as linear colour values, so colours may come out darker in game than in Blender.
  Check them in game. If they are too dark, edit the `Kd` lines in the `.mtl` to the colour you want.

## Placing gun slots

```ini
slots=Name:From:x:y:z;Name:From:x:y:z
```

- `Name` is the new slot's name. The loadout screen shows it as the row title, and the save keeps the slot's gun under
  it.
- `From` is the donor slot to copy. It is the slot's object name in the game data. That is not the slot's save name,
  and it may differ from what the loadout screen shows. Use the From column in the
  [reference](#reference-the-stock-boats). Only gun slots can be copied, not launchers or crates.
- `x`, `y`, `z` place the new slot, in metres, in the boat's frame and the donor's unscaled size (see
  [The frame](#the-frame)). Each must be from -20 to 20.
- Separate entries with `;`. An entry may have a sixth field; it is ignored.
- A bad entry is skipped and listed in the log. The good entries are still added.

### What a copied slot gets

- **The source's family and guns.** A copy of `Left Turret` offers the tub guns, the mod's tub guns included. It
  starts empty (`None`).
- **The source's facing.** You cannot turn a copy. Each gun's turning and elevation limits count from that facing, so
  a copied rocket rack fires only where its source points. So do utility guns with a turn limit, such as the
  37 mm Anti-Tank Gun (12 degrees each way) and the 75 mm Howitzer. Tub guns turn all the way round, except on the
  PT-20.
- **Never mirrored.** A copy always gets scale 1. On every PT boat, `Left Rockets` is the starboard rack mirrored (x
  scale -1 in the game data), so a copy of `Left Rockets` is built like `Right Rockets` (not tested). Copy
  `Right Rockets` for a starboard rack.
- **Its own hull part.** It is invisible and has twice the HP of the source slot's part, because added slots usually
  stand at the hull edge, where shells land.
- **Its own camera point** for the loadout screen: the source slot's view, moved with the slot and looking the same
  way. So copy a slot from the same side as the new spot, as both examples do. A copy on the other side looks at its
  slot across the boat (not tested).
- **Its own row** in the loadout screen and **its own entry** in the save. Its gun counts toward the boat's RP value.
- **No crew.** The crew count stays the donor's. Rocket racks need no crew; most other guns need one gunner each, and
  some two. With two Bofors, a bow gun and six tub guns, the gunboat has 11 gun seats for its 14 crew, who also steer,
  load and repair. With more seats than free hands, some guns stay unmanned. In a test all four added tubs got gunners
  and fired.

**Slot conflicts.** Utility, rocket, main gun, Heavy+ and Medium slots, launchers and crates carry the game's conflict
boxes. When two of them overlap, the game resets the one picked earlier to `None`, and `Player.log` says `CONFLICT!`.
A copy of such a slot brings its box along, so place it clear of other slots, launchers and crates (the crate spots are
in the [reference](#reference-the-stock-boats)). Tub slots have no
conflict box, so tub copies are the easy choice. This comes from the game data and notes; it has not been tested with
copies.

### Names

- A Name must be new, and used once in the line.
- It must not be the object name of a donor slot (the From column). The mod refuses that one and logs
  `'<Name>' is already a slot of the donor; not added (pick another name)`.
- It must not be any of the donor's save names either: the Save name column, plus `Hull Camo`, the engine mounter
  (`PT Engine Mounter`, or `Sub Chaser Engine Mounter` on the PC-461), the launchers and the crates. The mod does not
  check this. Two slots with one save name would probably break saving (not tested). For example `Main Gun` on a
  PT-109 copy passes the mod's check but repeats the aft gun's save name.
- A Name cannot contain `:` or `;`.
- Do not use an earlier added slot's Name as a `From`.
- **Never rename a slot** once a save has the boat. Its gun is saved under its name, so a renamed slot starts empty.

### Position and height

- The position is in the donor's frame and its unscaled size. On a 1.5x boat, `x=-1.3` ends up 1.95 m from the middle.
- For the height, start from the source slot's own `y`, and change it only by how much the deck rises or falls
  between the two spots. On the PT-109 the tub slots sit about 0.2 m below the deck (y 0.9 on a deck at 1.1). Both
  examples use `y` 0.9.
- The -20 to 20 range is in unscaled metres. The PC-461 is 59 m long, so its last 9 m at each end cannot get a slot.
- Keep the gun's seat on the walk map. The seat stands about 0.38 m from the slot centre for a machine gun and
  0.32 m for the 20 mm (game data). Keep the deck within about 0.4 m of the slot on the walk map, or the crew may not
  reach the seat. The gunboat's spots are all on it. Three of the pirate brig's four spots are partly off it; one
  of those, `Turret Port 1`, still got a gunner in a test battle.
- Added slots do not change the walk map. The crew walk through your drums and tubs.
- If you model a tub, keep it inside the hull edge.

### Reference: the stock boats

Measured from the game data (`data.unity3d`). All positions are in the boat's frame, unscaled, in metres. `+-x` means
the port (Left, L) one is at -x and the starboard (Right, R) one at +x. Faces is the slot's turn in degrees: 0 = bow,
90 = starboard, -90 = port, 180 = aft.

In game, only the PT-109's `Left Turret` and `Right Turret` have been used as From, and only its side tubes have been
stripped.

The crate spots below are the supply crate systems' positions. Each stack of crates spreads about a metre around its
spot.

| Donor | Deck height y | Hull collider x | Hull collider z |
| --- | --- | --- | --- |
| PT-109 | 1.08 to 1.14 | +-3.09 | -12.13 to 11.79 |
| PT-6 | 1.1 to 1.2 | -2.74 to 2.72 | -12.37 to 12.34 |
| PT-20 | Slopes up evenly: about 0.75 at z -11, 1.1 at z -2, 1.6 at z 5, and 1.8 from z 8 to the bow | +-3.10 | -12.02 to 11.36 |
| PT-95 | 1.98 aft to 2.20 fore (2.3 on the cabin top, z 1 to 3) | -2.96 to 2.93 | -10.66 to 12.95 |
| PT-658 | 1.85 aft to 2.33 fore | +-3.54 | -10.62 to 13.19 |
| PC-461 | Main deck 2.46 aft to 2.99 (z 4), upper deck 5.55 to 5.84 (z 2 to 10), forecastle 3.25 to 4.37 (z 10 to 28) | +-3.47 | -29.51 to 29.62 |

#### PT-109

| From | Save name | Family | x, y, z | Faces |
| --- | --- | --- | --- | --- |
| `Utility Weapon` | `Utility Weapon Slot` | Utility Weapon | 0, 2.25, 8.35 | 0 |
| `Main Gun Fore` | `Main Gun Fore` | Heavy Weapon | 0, 2.28, 6.45 | 0 |
| `Left Rockets` | `Rocket Slot Left` | Rockets | -1.95, 1.13, 2.29 | 0 |
| `Right Rockets` | `Rocket Slot Right` | Rockets | 1.95, 1.13, 2.29 | 0 |
| `Right Turret` | `Turret Slot Right` | Tub Turret | 1.30, 0.93, 0.55 | 13 |
| `Left Turret` | `Turret Slot Left` | Tub Turret | -0.83, 0.91, -4.86 | 173 |
| `Main Gun Aft` | `Main Gun` | Heavy Weapon | 0, 2.21, -10.26 | 180 |

Launchers (for `strip`): `Torpedo Launcher Side Tube FL` and `FR` at (+-2.67, 1.56, -0.87),
`Torpedo Launcher Side Tube RL` and `RR` at (+-2.05, 1.47, -8.84), `Depth Charge Launcher L` and `R` at
(+-2.88, 1.48, 5.56).

Crate spots: (-1.29, 1.01, -3.28), (1.18, 1.06, -3.90), (-0.24, 1.26, -6.11), (0, 1.23, 8.69), (-2.06, 1.23, 5.65)
and (2.08, 1.23, 5.49).

Note that `Left Turret` faces aft: a copy of it faces aft too.

Where the crew can stand on the PT-109's deck (the walk map, every metre along z):

| z | Walkable x |
| --- | --- |
| -12 to -9 | Full width: -1.80 to 1.80 at z -12, widening to -2.15 to 2.15 at z -9 |
| -8 | -2.25 to -0.85, 0.85 to 2.25 |
| -7 | -2.30 to 2.30 |
| -6 | -2.40 to -1.55, -0.90 to 0.30, 0.95 to 2.40 |
| -5 | -2.50 to -1.50, -1.30 to -0.45, 1.30 to 2.50 |
| -4, -3 | -2.65 to -1.30, 1.30 to 2.65 |
| -2 | -2.70 to -1.65, 1.65 to 2.70 (plus thin strips at +-1.30 to +-1.50) |
| -1 | -2.75 to -1.85, -1.30 to 1.30, 1.85 to 2.75 |
| 0 | -2.80 to -1.55, -0.95 to 0.25, 2.05 to 2.80 |
| 1 to 3 | -2.90 to -1.55, 1.55 to 2.90 (2.10 to 2.85 at z 1) |
| 4 to 7 | Full width: -2.90 to 2.90 at z 4, narrowing to -2.55 to 2.55 at z 7 |
| 8 to 11 | Full width: -2.35 to 2.35 at z 8, narrowing to -0.65 to 0.65 at z 11 |

#### PT-6

| From | Save name | Family | x, y, z | Faces |
| --- | --- | --- | --- | --- |
| `Utility Weapon` | `Utility Weapon` | Utility Weapon | 0, 2.20, -12.24 | 180 |
| `Left Rockets` | `Left Rocket` | Rockets | -0.56, 1.03, 7.04 | 0 |
| `Right Rockets` | `Right Rocket` | Rockets | 0.56, 1.03, 7.04 | 0 |
| `Left Turret` | `Left Turret` | Tub Turret | -1.16, 1.02, 2.64 | -90 |
| `Right Turret` | `Right Turret` | Tub Turret | 1.16, 1.02, 2.64 | 90 |
| `Empty Weapon (1)`, `Empty Weapon (2)` | the same | - | | |

The two empty slots offer only `None`, so a copy of one is useless. The PT-6 has no main guns.

Launchers: `Torpedo Launcher Rear RL`, `Torpedo Launcher Rear RR`, `Torpedo Launcher Rear Depth FL` and
`Torpedo Launcher Rear Depth FR`, all at (+-1.14, 1.57, -8.47); `Depth Charge Launcher L` and `R` at
(+-2.30, 1.47, 7.04).

Crate spots: (-0.77, 1.15, 0), (0.61, 1.15, 0), (0, 1.23, -3.96), (0, 1.21, 9.73) and (+-1.25, 1.21, -7.76).

#### PT-20

| From | Save name | Family | x, y, z | Faces |
| --- | --- | --- | --- | --- |
| `Utility Weapon` | `Utility Weapon Slot` | Utility Weapon | 0, 2.92, 9.10 | 0 |
| `Main Gun Fore` | `Main Gun Fore` | Heavy Weapon | 0, 2.66, 7.61 | 0 |
| `Left Rockets` | `Rocket Slot Left` | Rockets | -1.89, 1.30, 1.46 | 0 |
| `Right Rockets` | `Rocket Slot Right` | Rockets | 1.89, 1.30, 1.46 | 0 |
| `Left Turret` | `Turret Slot Left` | Tub Turret | -0.76, 1.12, -1.39 | 0 |
| `Right Turret` | `Turret Slot Right` | Tub Turret | 0.76, 1.12, -1.39 | 0 |
| `Main Gun Aft` | `Main Gun` | Heavy Weapon | 0, 2.05, -8.23 | 180 |

The PT-20's tub guns cannot turn all the way round. Copies keep that limit.

Launchers: `Torpedo Launcher Side Tube FL` and `FR` at (+-2.52, 1.50, -1.62), `Torpedo Launcher Side Tube RL` and
`RR` at (+-1.87, 1.24, -8.78), `Depth Charge Launcher L` and `R` at (+-2.48, 1.98, 6.48).

Crate spots: (-1.11, 1.16, -3.26), (1.11, 1.10, -3.90), (0.11, 0.91, -10.28), (0, 1.73, 4.85), (-1.80, 1.38, 1.22)
and (1.81, 1.43, 1.57).

#### PT-95

| From | Save name | Family | x, y, z | Faces |
| --- | --- | --- | --- | --- |
| `Utility Weapon` | `Utility Weapon` | Utility Weapon | 0, 3.31, 10.71 | 0 |
| `Main Gun Fore` | `Main Gun Fore` | Heavy Weapon | 0, 3.35, 9.00 | 0 |
| `Left Rockets` | `Left Rockets` | Rockets | -2.44, 2.14, 7.68 | 0 |
| `Right Rockets` | `Right Rockets` | Rockets | 2.44, 2.14, 7.68 | 0 |
| `Left Turret` | `Left Turret` | Tub Turret | -1.10, 2.34, 1.10 | -90 |
| `Right Turret` | `Right Turret` | Tub Turret | 1.10, 2.34, 1.10 | 90 |
| `Main Gun Aft` | `Main Gun` | Heavy Weapon | 0, 3.11, -8.08 | 180 |

Launchers: `Torpedo Launcher Side Tube FL` and `FR` at (+-2.63, 2.57, 3.78), `Torpedo Launcher Side Tube RL` and
`RR` at (+-2.45, 2.44, -3.76), `Depth Charge Launcher L` and `R` at (+-2.09, 2.23, -8.79).

Crate spots: (+-1.57, 2.13, -1.94), (0.02, 2.11, -4.62), (0, 2.28, 6.97), (0.90, 2.27, 1.75) and (1.24, 2.01, -6.04).

#### PT-658

| From | Save name | Family | x, y, z | Faces |
| --- | --- | --- | --- | --- |
| `Utility Weapon` | `Utility Weapon` | Utility Weapon | 0, 3.45, 12.22 | 0 |
| `Main Gun Fore` | `Main Gun Fore` | Heavy Weapon | 0, 3.44, 9.80 | 0 |
| `Left Rockets` | `Left Rocket` | Rockets | -2.50, 2.28, 7.85 | 0 |
| `Right Rockets` | `Right Rocket` | Rockets | 2.50, 2.28, 7.85 | 0 |
| `Left Turret` | `Left Turret` | Tub Turret | -1.90, 2.16, 3.43 | -90 |
| `Right Turret` | `Right Turret` | Tub Turret | 1.90, 2.16, 3.43 | 90 |
| `Main Gun Aft` | `Main Gun` | Heavy Weapon | 0, 3.08, -8.30 | 180 |

Launchers: `Forward Left` and `Forward Right` at (+-3.18, 2.46, 1.23), `Rear Left` and `Rear Right` at
(+-2.70, 2.36, -5.43), `Depth Charge Launcher L` and `R` at (+-2.00, 2.11, -10.09). Their save names are
`Torpedo Launcher FL`, `FR`, `RL` and `RR`, but `strip` needs the object names.

Crate spots: (1.83, 2.10, -2.04), (-1.85, 2.09, -1.94), (-0.06, 2.09, -5.27), (0.02, 2.42, 10.79), (-0.05, 2.27, 8.20)
and (-2.16, 2.27, 7.03).

#### PC-461

| From | Save name | Family | x, y, z | Faces |
| --- | --- | --- | --- | --- |
| `Heavy+ Weapon Slot Fore` | `Main Gun Fore` | Heavy+ Weapon | 0, 4.88, 18.76 | 0 |
| `Medium Weapon Slot Left` | `Medium Weapon Slot Left` | Medium Weapon | -1.75, 5.74, 7.03 | -105 |
| `Medium Weapon Slot Right` | `Medium Weapon Slot Right` | Medium Weapon | 1.75, 5.74, 7.03 | 105 |
| `Heavy+ Weapon Slot Left` | `Main Gun Left` | Heavy+ Weapon | -1.60, 3.90, -4.29 | -160 |
| `Heavy+ Weapon Slot Right` | `Main Gun Right` | Heavy+ Weapon | 1.60, 3.80, -7.77 | 165.5 |
| `Heavy+ Weapon Slot Aft` | `Main Gun Aft` | Heavy+ Weapon | 0, 3.68, -14.15 | 180 |
| `Empty Weapon Slot`, `Empty Weapon Slot (1)`, `Empty Weapon Slot (2)` | the same | - | | |

The three empty slots offer only `None`, so a copy of one is useless. The PC-461 has no tub slot, so every copy
brings a conflict box. Its save also has the names `Rocket Slot Left` and `Rocket Slot Right`, with no slot object:
avoid them too.

Launchers: `Sub Chaser Rear Launcher L` and `R` at (+-1.05, 2.40, -23.29), `Sub Chaser Side Launcher L` and `R` at
(+-1.05, 2.40, -18.51).

Crate spots: (0, 2.49, -16.25), (-1.40, 2.78, -7.79), (0.58, 2.78, -2.22) and (0.76, 3.84, 21.05) on the main deck and
forecastle; (0.03, 5.57, 3.28) and (0.03, 6.57, 11.08) higher up.

## Testing your pack

1. Put the pack in `BoatCrewMod\packs\<name>` and start the game.
2. Open `BoatCrewMod\weaponmod.log`. Each game start adds to the end of the file, after a line with
   `---- BoatCrewWeaponMod <version> pid=...`, so read from the last such line. (`install.ps1`, for builds from source,
   moves the old log to `weaponmod.prev.log` when it installs.)
3. At start, look for one `boats:` line per boat. It shows how the mod read the block:

   ```
   boats: PT-Brig from packs\pirate-brig\boat.ini: copy of PT-109, title 'Pirate Brig 118'', model packs\pirate-brig\models\pirate_hull, hide (the PT-109 hull list), strip -, 4 added slots: Turret Port 1, Turret Port 2, Turret Stbd 1, Turret Stbd 2, hp x2.50, scale x1.50, camera x2.50, overboard 0.05
   ```

   Then `extra boat: on, N boat(s): ...` with every boat and its donor.
4. Once the game has its boats, each boat logs what was built on it:

   ```
   extra turrets (battle boat): systems 7 -> 11, CustomSlots 21 -> 25: 'Gun Tub Port Fore' at (-2.2, 0.9, -2.4) from Left Turret (5 mounts, 0 model meshes hidden); ...
   gunboat (battle boat): launchers 6 -> 2, CustomSlots 25 -> 21, off: 'Torpedo Launcher Side Tube FL' 'Torpedo Launcher Side Tube FR' ...
   extra boat look: 'packs\pt-gunboat\models\gunboat_tubs' on PT-109B (0 stock meshes hidden in 0 parts; model 1 parts, 1 in Diffuse colours, 0 kept the importer's material)
   extra boat: registered PT-109B from packs\pt-gunboat\boat.ini as playerCrafts[7] (...)
   ```

   In the `extra boat look:` line, `kept the importer's material` counts parts that found no `Kd` colour.
5. Open the roster. The boat is there, with its title and picture. The log says
   `boat roster: card ... label '<title>', silhouette ok` (`silhouette stock` means no picture was used). This line is
   written at most once every 10 seconds, so with several pack boats you may see only one. On the crew screen it says
   `crew header: <id> shows '<title>', picture ok`.
6. Open the loadout screen with the boat selected. Each added slot is a row named after its Name. Fit a gun in each.
   The log says `showroom: Awake relabelled ...`, `loadout rows: pool 8 -> 12 rows` and
   `extra turrets (loadout screen): ...`.
7. Fight a battle. The crew man the added slots. Every 30 seconds, `fore diag:` lines list each added slot with its gun
   and its seats. With `hp`, the log has `extra boat: <id>: N hull parts at x... HP (...)`.
8. Save and load. The log has `boat save: <id> '<boat name>' saved as <donor> + MOD_BOAT` and, after loading,
   `boat load: owned-boat entry ... : <donor> -> <id>`. Only the first three `boat save:` lines of a session are
   written, for whichever boats they are. To check another boat, restart and save with it first, or look for
   `CustomParameter_MOD_BOAT` in the save.

With `debug=1` in `drops.ini`, the log has more lines.

### Problem messages

| Log line | Means |
| --- | --- |
| `<file>: unknown boat key 'k'` | A key the mod does not know. Keys are case-sensitive. |
| `<file>: boat key hp: '50' is not a number from 0.1 to 20; 1 is used` | A number out of range, or not a plain number. The key is back at its default. The same for `scale`, `camera` and `overboard`. |
| `<file>: boat key id: 'PT 109' is not 3-24 letters, digits or '-' with a letter` | A bad id. An earlier good `id=` line stays; without one, the block is dropped. |
| `<file>: boat key model: 'x' is not a file name inside BoatCrewMod` | The name has `..` or `:`, or starts with `\` or `/`. |
| `<file>: boat key slots: slots skipped (not Name:From:x:y:z, or a repeated name): '...'` | These entries were skipped. The other entries are added. |
| `<file>: boat key grant: grant is no longer needed; the roster grants new boats` | Harmless. Delete the line. |
| `<file>: [boat] '<id>' not used: no usable id=` | The block has no good `id`. It is dropped. |
| `<file>: [boat] '<id>' not used: no donor=` | The block has no `donor`. It is dropped. |
| `<file>: [boat] '<id>' not used: id is the donor's class` | Pick another id. |
| `<file>: [boat] '<id>' not used: repeats the id of an earlier boat (<file>)` | Another pack, earlier in name order, has this id (in any capitals). |
| `drops.ini: a [boat] block belongs in a pack (BoatCrewMod\packs); ignored` | Move the block to a pack. |
| `<file>: unknown section [Boat]; its lines are skipped` | The header is misspelt. It must be `[boat]`. |
| `extra boat: <id> (<file>) REFUSED: the id is a stock boat's class (...); pick another id` | The id is a stock class. The boat is off for the session. |
| `extra boat: <id> (<file>) REFUSED: donor 'x' is not a stock player boat (player boats: ...)` | The donor is misspelt or has other capitals. The boat is off for the session. |
| `extra boat: the save hook is off (hull camo save lookups); the extra boats are off` | No pack boat works this session, so that no save holds a class the game cannot load. Report it. |
| `extra boat: the load hook failed; ...`, `boat load: faults; ...`, `boat save: faults; ...` or `extra boat: could not hook CraftCustomizationManager.Awake; ...` | Back up your saves now, and report it with the log. A later save may hold the pack id as a boat's class, lose a pack boat's key, or change the donor's loadout instead of the pack boat's. |
| `boat load: '<obj>' (<name>) carries MOD_BOAT=<id> but no pack has boat <id>; kept as a placeholder copy of <donor>`, then `extra boat: registered <id> (PLACEHOLDER: its pack is missing) ...` | A saved pack boat has no pack this session: the pack was removed, or the id changed. See [Saves](#saves). |
| `boat load: '<obj>' carries MOD_BOAT=<id>, which is not a usable boat here; left as <donor>` | The boat is refused this session (see `REFUSED` above), or its id changed only in capitals. With `, key kept` at the end, the save keeps its key. Without it, this boat has lost the key. See [Saves](#saves). |
| `boat load: owned-boat entry '...' carries MOD_BOAT=<id> but that boat is not registered; left as <donor>, key kept` | The boat could not be added this session. The save keeps its key. Look for an earlier `REFUSED` or fault line. |
| `extra turrets (battle boat): no 'X' to copy for 'Name'` | `From` is not a slot object of the donor. Use the From column in the reference. |
| `extra turrets (battle boat): 'Name' is already a slot of the donor; not added (pick another name)` | The Name is the object name of a donor slot. |
| `extra turrets (battle boat): 'X' has no CustomSlot; 'Name' not added` | That slot cannot be copied. |
| `gunboat (battle boat): ... not found among launchers: 'X'` | These `strip` names matched no launcher. |
| `extra boat look: <path>.obj not found; <id> keeps the <donor> look` | The model file is not there. Nothing is hidden either. |
| `gun model: loading <path> failed; '<id>' keeps its look` | The loader could not read the file. |
| `boat roster: <path> missing or unreadable (...); the <id> card keeps the <donor> picture` | The picture is missing, or is not an image the game can read. |
| `boat roster: Sprite.Create failed for <path>` | The picture is probably smaller than 512 x 171. A larger one does not fail: its bottom-left 512 x 171 is used (not tested). |
| `loadout rows: no row pool ...; the extra slots may break the list` | Report it. |
| `extra boat look: fault while applying the model; the copy may show both looks` | Report it. |
| Any other line with `MISSING PIECES`, `fault`, `failed` or `could not`, or `extra turrets (...): no Weapon Systems ...` | A part of the feature switched itself off, or a boat, slot or look was not added. Report it with the log. |

Things the log does not tell you:

- A `strip` list in which no name matches writes nothing (only with `debug=1`).
- A `hide` name that matches nothing is not reported. Check the `stock meshes hidden` count.
- A slot Name that repeats one of the donor's save names is not caught.
- The picture file is checked only when the roster or the crew screen first needs it.

## Saves

How a pack boat is saved:

- As its donor's class plus the key `MOD_BOAT=<id>` (stored as `CustomParameter_MOD_BOAT`). When the save loads, the
  mod turns the entry back into the pack boat.
- Added slots are saved under their Name (`SLOT~<Name>`), like stock slots. This was seen in a real save.
- Stripped launchers are not saved.

Rules:

- **Never change an id.** The old id comes back as a placeholder titled `<old id> (pack missing)`, and the new id is a
  new boat from the roster.
- **Never change only the capitals of an id.** That is worse: no placeholder is made. The old boat loads as one more
  stock donor boat, and the id with the new capitals is a new boat from the roster. The save keeps the old key only as
  long as you do not sail or refit that boat (from the code; not tested).
- **Never rename a slot.** Its gun choice is lost.
- **Do not change the donor** once a save has the boat. It has not been tested.
- **Back up your saves** before you try a new pack on a campaign you care about:
  `<game folder>\Boat Crew_Data\GameData\GameSaves`, and `BoatCrewMod\saves`.

When you remove a pack:

- The boat stays in your save. It loads as a plain copy of its donor, titled `<id> (pack missing)`, with the donor's
  look and no added slots. This works in game.
- Its added slots are not on the boat, but the save keeps their entries (`SLOT~<Name>`). In a test, a placeholder
  that was not sailed kept them over several saves. Sailing the placeholder drops them (tested): when the pack is on
  again, the added slots are back with their stock gun, and you fit your guns again. The guns themselves stay in your
  inventory; only the choice of which slot holds them is lost. The boat's own (stock) slots keep their guns.
- Its stripped launchers come back, with no saved choice. What the game puts in them is not known.
- If you put the pack back, the boat comes back with its model, slots and strip. The added slots get their saved guns
  back if the save still has them (not tested).

Other cases:

- A boat logged as `REFUSED` (a misspelt donor, or an id that is a stock class) loads as its donor. The save keeps
  its key as long as you do not sail or refit that boat: fix the pack and restart, and it comes back. A boat you sail
  or refit loses the key, and the next save makes it a plain donor boat for good (from the code; not tested).
- A block dropped at start because it has no `donor` counts as missing: a saved boat with its id loads as a
  `(pack missing)` placeholder.
- A lost boat (in the save's list of lost boats) keeps its id as its class. So does the save's info file
  (`Save_N.BCI`, line `CraftClass: <id>`) when a pack boat is your active boat. How the game treats either without
  the mod, or with the pack removed, has not been tested. The placeholder has only been seen for a boat that was not
  the active one.
- Without the mod (not tested): each pack boat loads as one more copy of its donor. According to notes, the game keeps
  the `MOD_BOAT` key when it saves, so the boat can come back when you install the mod again. If you own both the
  donor and a copy of it, their loadouts may get mixed.

## Limits and gotchas

- **Scale and the walk map.** The walk map is not changed by `scale`. It still fits because the crew's positions are
  worked out in the boat's frame. Crew walking tested at 1.5 only.
- **The first id wins.** If two packs use one id (in any capitals), only the first in file name order counts.
- **Packs before `drops.ini`.** Packs are read before `drops.ini`, so a pack boat wins over a boat from the old
  `drops.ini` keys with the same id.
- **Read at start.** Packs are read once, when the game starts.
- **Co-op is not supported.** The mod has no co-op code for pack boats. From the code: other players most likely see
  your boat as its donor. The mod's co-op gun and torpedo sync counts slots and launchers by their place on the boat,
  and added slots and `strip` change those places. So a partner without the same pack would get them mixed up. None of
  this has been tested. Use stock boats in co-op.
- **Several copies of one donor.** All copies of a donor share the donor's walk map. Only one boat of a donor's family
  is active at a time. After you switch, the mod moves the walk map to the boat you sail within 5 seconds; until then
  `Player.log` may say `Navigation object ... is missing`. Two PT-109 copies and the stock PT-109 have been used in one
  session. Switching between two copies over a long play, and three or more copies of one donor, have not been tested.
- **Kill tallies are per donor.** A pack boat's kills count toward its donor's tally. The stock boat and its copies
  show the same tally.
- **The loadout list.** With added slots, the mod adds rows to the loadout screen's list and spaces them out. The
  spacing is worked out for the PT-109. On other donors the rows may be laid out wrong (not tested).
- **32 slots.** Every slot gets the mod's guns when it first wakes. But several mod features look only at a boat's
  first 32 gun slots (from the code): which slot families drops are rolled for, the inventory window, adding guns
  again after an inventory change, automated utility guns, All-Knowing and the co-op sync. The PT boats have 7 and the
  PC-461 has 9, so this only matters with very many added slots.
- **The title** shows only on the roster card and the crew screen header.
- **The model is looks only.** Shells, floating and the crew deck are the donor's.

## Sharing your pack

- Zip the pack's folder, for example `my-boat` with `boat.ini` and `models`. Players unzip it into their own
  `BoatCrewMod\packs`, so that the file ends up at `BoatCrewMod\packs\my-boat\boat.ini`.
- Pick an id that other packs are unlikely to use. If two packs share an id, only the first in name order counts, and
  saves know the boat by its id.
- Keep folder and file names to plain English letters, digits, `-` and `_`.
- Tell players that pack boats are a test feature for single player, and to back up their saves first.
- In an update, never change the id, the donor, a slot Name or a slot's From. The save keeps a slot's gun as its place
  in the From slot's gun list. You can change the title, the model and its picture,
  `hide`, `hp`, `scale`, `camera`, `overboard` and slot positions, and you can add slots. A slot you remove, or a
  launcher you add to `strip`, loses its saved choice.

## The old `drops.ini` keys

Before boat packs, a test build made one extra boat from `extra_boat=<donor>` and `extra_boat_<key>` lines in the
`[drops]` section of `drops.ini`. They still work and make one more boat with the id `<donor>B`, read after all packs.
Two things changed:

- Without `extra_boat_slots`, the boat no longer gets the four broadside tubs that older test builds added
  (`Turret Port 1`, `Turret Port 2`, `Turret Stbd 1` and `Turret Stbd 2`). To keep the guns saved in them, list them
  in `extra_boat_slots` or in a pack. The `pirate-brig` example's `slots=` line has the same four, at the same spots.
- `extra_boat_grant` is ignored. The roster gives you the boat.

Use a pack instead.
