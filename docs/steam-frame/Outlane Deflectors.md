# Outlane deflectors: an optional aid that keeps the ball out of the outlanes

*2026-12-06. Branch `outlane-deflectors` (from fork `master` 4e7c418dd), worktree `vpinball-deflectors/`. Built and checked on the Mac
(section 6); deployed to the Frame's dev slot for the owner's headset test (Medieval Madness first). Paths are relative to the `vpinball` clone.*

## 1. Summary

- **What it does.** On request, a small red wedge caps the top of each outer drain lane (outlane) of the table being played. Its top edge
  slopes down from the outer wall to the post between the outlane and the inlane: a ball heading into the outlane rolls or bounces along
  it, over the post, into the inlane, and reaches the flipper instead of draining. Red, so that nobody takes it for a part of the table.
- **Generic.** The outlanes are found from the collision geometry of the table (section 3): no data per table is needed. Tables the
  detection gets wrong can be given a placement by hand (section 4).
- **Optional, live, per table.** Off by default. Switched in the menu of the table (This table › *Outlane deflectors*, with a status
  line) or with the *Toggle Outlane Deflectors* action (X of the right controller by default), and saved for the table. Off, the wedges
  are hidden and not collidable: the table plays as without the feature. On, a wedge only appears once no ball is in its way.
- **A cheat.** All of this only while *Cheats* is on (This table › *Cheats*, `Player.Cheats`, for all tables, off by default). Off, the
  action does nothing, the wedges never appear whatever the table's choice, and the switch of the deflectors is not in the menu. Under
  *Cheats*, a line names the button as it is mapped now: "Pressing Right X button makes drain bumpers appear to avoid draining on the
  sides" (`'X'` for a key; a hint to map one in Controls when none is).
- **Scores.** A game during which they were on is recorded as *assisted* (`"assisted": true` in `scores.json`): an *Assisted* badge on
  the web Scores page, an asterisk after the score in the lobby, "(assisted)" in the notification of the saved score. Assisted scores stay
  in the leaderboard of the table.
- **Cost.** The detection takes 5-11 ms when a table starts (Mac); two small primitives (12 triangles each) per table.

## 2. The parts

- `src/steamframe/OutlaneDeflectors.h/.cpp`: the detection, the wedges (two `Primitive`s added to the played table, with a red material
  of their own), the live switch, the recipes.
- `src/core/GameSession.cpp`: created in `CompleteSession`, once the script has initialized the table (tables whose options switch the
  outlane posts with `Collidable` in their init, as VPW tables do, are seen as they will be played), play still suspended; removed in
  `ShutdownTableSession` with the default cabinet. Only in Play mode, not in the lobby or the editor.
- `src/core/player.h/.cpp`: the member, and `Update()` each frame (logic thread), next to the default cabinet's.
- `src/core/Settings_properties.inl`: `Player.OutlaneDeflectors` (bool, off); the menu and the action save it as the table's override.
  `Player.Cheats` (bool, off), saved in the application settings by the menu (`OutlaneDeflectors::SetCheatsOn`).
- `src/input/InputManager.h/.cpp`: the action `OutlaneDeflectors` ("Toggle Outlane Deflectors"), `OpenXR;32` (X of the right controller)
  by default, left unmapped when X is already given to another action (as the passthrough's Y, `CheckXRDefaultMapping`).
- `src/steamframe/Launcher.cpp` (`AddHomePageTableItems`): *Cheats*, the line naming the button, and with the cheats on the switch and
  the status line, in the table's menu (classic home page and the new menu's *This table*).
- `src/steamframe/ScoreStore.h/.cpp`, `ScoreTracker.h/.cpp`, `ScoresPage.cpp`, `WebServerLibrary.cpp`, `src/assets/web/scores.js`,
  `styles.css`: the `assisted` flag.
- `src/assets/fixes/outlane-deflectors.json`: the shipped recipes; `src/steamframe/Backup.cpp` backs up the local one.

## 3. Detection

All in table units (VPU), on a grid of 2 VPU over the width of the table, from about 800 VPU above the flippers to the bottom. A cell is
closed when a ball whose center is there, on the playfield, would touch something: the grid is the space of the ball's center. The parts of
the table count with a ball of radius 23 (one cell less than the default 25): outlanes are often barely wider than the ball, and with the
exact size the cells along them closed here and there. The flippers count with the full radius.

1. **Bottom flippers.** The lowest pair in the lower half of the table, one on each side of the center pointing toward it at rest, at
   about the same height and mirrored (tables may hide other flippers: Medieval Madness has one under the apron). No pair: no deflectors.
2. **Colliders.** The static colliders of the physics engine, enabled ones only, without the parts the ball passes through or that move
   (triggers, kickers, gates, spinners, flippers, plungers, balls). Walls (`LineSeg`), posts (`HitCircle`), joints (`HitLineZ`) by their
   distance in the plane, with their height range against the ball's; mesh triangles (`HitTriangle`) by their 3D distance to the ball
   center, the near horizontal ones left out (floors, tops). The outer walls of the cabinet are included.
3. **Added blockers.** The two flippers wherever they swing, the line between their tips at rest (the drain between the flippers), and
   the shooter lane: the lowest plunger below the flipper pivots and right of the right flipper, over its own width, down to the bottom
   (other plungers are kickbacks at the bottom of an outlane: Terminator 2, Getaway, Lethal Weapon 3). The playfield is then cut from the drain except through the lanes outside the
   flippers.
4. **Drain.** A flood fill below the higher flipper pivot, from under the middle of the line between the tips.
5. **Upward sweep.** Row by row upward, the free runs reached from a marked cell of the row below are marked: a lane connected to the drain
   is marked up to where it joins something else; an inlane is not (it ends on the flipper), until it joins the outlane.
6. **Outlanes.** On each side, the lowest marked run narrower than 3 ball radii outside the flipper pivots (lanes may run diagonally
   toward the drain at the height of the flippers, where they look wide) is followed upward until its run takes in free cells that the row
   below had unmarked: the inlane, or, 150 VPU or more above the flippers, until its run reaches half a ball beyond the lane on its inner
   side (the outlane opens onto the playfield above the end of the inlane, which the other outlane has already marked: Judge Dredd, Addams
   Family, most VPW tables; nearer the flippers that is a lane from the drain widening into a wide outlane, where a wedge would sit at its
   bottom). The closed cells between them in the row below are the top of the separator (the post). One outlane per
   side. Not joining an inlane within 600 VPU (the shooter lane joins the marked playfield), joining on the outer side, or an outer wall
   more than 160 VPU away: left out, with the reason in the log.
7. **Wedge.** Top edge from the outer wall (8 VPU into it, found again at the height of the high end) down to the top of the separator,
   2 VPU above it, at 35°; 12 VPU thick below that edge, 40 VPU high.

The log tells what was found (`[OutlaneDeflectors] left outlane: lane x .. at y .., separator top (x, y), wedge (ax, ay) -> (bx, by)`, or
`None on this table (reason)`). With `VPX_OUTLANE_DEBUG=<folder>`, each table start writes `<table>.ppm` (the grid: closed cells grey,
added blockers blue, marked cells green, followed lanes yellow, wedges red, the shortest way from the drain to the playfield magenta) and
debug lines (the lanes followed, the parts closing a lane).

## 4. Recipes (tables the detection misses)

`src/assets/fixes/outlane-deflectors.json`, and `outlane-deflectors.json` in the preferences folder (same format; adds recipes, or
replaces or turns off a shipped one of the same id with `"disabled": true`):

```json
{ "recipes": [ { "id": "example", "match": { "files": ["part of the file name"] },
                 "deflectors": [ { "side": "left", "a": [ -3, 1424 ], "b": [ 73, 1477 ] },
                                 { "side": "right", "a": [ 867, 1419 ], "b": [ 787, 1475 ] } ] } ] }
```

`a` is the high end of the top edge (on the outer wall), `b` its low end (over the post), in the editor's coordinates; `depth` (12) is
optional. `"detect": false` without deflectors leaves a table without them. The coordinates of a detected table are in its log line, a
starting point for a recipe.

Shipped recipes: none yet.

## 5. Limits

- Two mirrored bottom flippers are needed; outlanes walled off into a kicker of their own, open outlanes without a separator, and
  raised playfields are not found.
- Placed once, when the table starts: a post moved later (an option changed during the game, a post raised by the script) leaves the
  wedge where it was.
- A kickback at the bottom of an outlane can no longer be reached while they are on.

## 6. Checks (Mac, 2026-12-06)

- **Medieval Madness VPW 1.0.1** (the owner's first table): both outlanes found (6-9 ms), the right shooter lane left out. Balls dropped
  above each wedge at rest and thrown fast into the outlane: on, every ball rolls along the wedge into the inlane and down to the flipper;
  off, the same drops drain down the outlanes. Switched on while a ball was crossing the wedge: the wedge appeared once the ball was clear,
  and the choice was saved in the table's ini. Screenshot: the red wedge at the top of each outlane.
- **Frame library sweep** (2026-12-06, the 143 tables of the owner's Frame, headless with the dev slot build, `VPX_OUTLANE_DEBUG`, each
  table stopped by its PID once the result was logged, about 15 s per table): the first detection found both outlanes on 71 tables, one
  on 52, none on 20. With the three fixes above (inner opening, ball one cell smaller, kickback plungers): both on 127, one on 7, none on 9;
  no table lost a wedge, and the 25 tables of the Mac copy keep or gain theirs. Debug images checked for the wedges far from the usual
  height: Alice, Futurama (now level with the left one), JAWS and Indiana Jones (the right inlane ends lower) look right; Fathom and Kings of
  Steel get theirs just above the flippers, where their outlane narrows into a lane: to be checked in the headset.
- **Left for recipes** (16 tables):
  - one side only: Andromeda (left: the left side seems to have no separate outlane), Goldeneye (right), Harry Potter (right), Mass Effect
    (right: a plunger inside the outlane is taken for the shooter lane), Masters of the Universe (left), Star Wars Empire Strikes Back
    (right), Evel Knievel (right);
  - none: Evel Knievel's family of tables whose outlanes drain by a path of their own instead of the drain between the flippers
    (Rocky, Super Mario Bros. Mushroom World, World Poker Tour, World JOKER Tour, Sonic The Hedgehog), lanes that never join an inlane
    (Robot Invasion, TOTAN, Stranger Things, whose `DebugWall` parts close both outlanes), and Tron Legacy VPW (no pair of bottom
    flippers found).
- **Cheats** (2026-12-06): off, the table's choice on and X pressed: no wedge, X ignored; turned on during the game, the wedges
  appeared, X switched them off, and the menu showed the deflectors switch and "Pressing 'X' makes drain bumpers appear..." (X mapped to
  the X key on the Mac); `Cheats = 1` saved in VPinballX.ini.
- **Quit with wedges**: the first builds aborted when a table with wedges quit (the script engine released a reference the wedges never
  gave it, see `OutlaneDeflectors::AddPart`); fixed, the same tables quit cleanly.
