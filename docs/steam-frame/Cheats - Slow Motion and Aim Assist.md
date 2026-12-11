# Cheats: slow motion and aim assist (design)

Status: implemented on branch `cheats-slowmo` (2026-12-10), checked on the Mac with Medieval Madness (a dry run 0.7° from the real
flip before any calibration, slow motion in and out, the line drawn); headset test pending. Where the code differs from this design, an
*Implemented:* note says so. Two new aids for the **Cheats** section of the table's menu, next to the drain bumpers
([Outlane Deflectors](Outlane%20Deflectors.md)):

- **Slow motion near the flippers**: the whole game slows down (½× by default) while a ball comes down to the flippers, and goes back
  to normal speed once it has left them. The table's sounds are muted while slowed and a slow-motion sound effect plays instead.
- **Aim assist**: while a ball rolls on a flipper, a line on the playfield shows where the ball would go if the flipper were fired now,
  up to the first thing it would hit.

Both only work while **Cheats** is on (off by default, see the README), have a mappable button, and mark the game as *Assisted* in the
scores. They are made to be used together: slow motion gives the time to read the aim line.

## 1. What the player sees

### Menu (under Cheats, shown only while Cheats is on)

| Item | Kind | Default | Notes |
| --- | --- | --- | --- |
| Drain bumpers (existing) | switch | off, per table | unchanged |
| **Slow motion near the flippers** | switch | off | for all tables (a reflex aid of the player, not of the table) |
| **Slow motion speed** | slider 25 % to 90 %, step 5 % | 50 % | the speed of the game while slowed; shown as "50 % (½×)" |
| *Pressing [KEY] switches slow motion near the flippers* | line | | [KEY] replaced by the button mapped now, as for the drain bumpers; "not mapped: set one in Controls" otherwise |
| **Aim assist** | switch | off | for all tables |
| *Pressing [KEY] switches the aim assist* | line | | same rule |
| Status line | line | | only when a table cannot have them: *No pair of bottom flippers found on this table: slow motion and aim assist are not available* |

Turning a switch on during a game takes effect at once; turning **Cheats** off stops both at once (the game ramps back to normal speed).

### Buttons

Two new input actions, mappable in **Controls** (and **Input Settings** in the classic menu) like *Toggle Outlane Deflectors*:

- **Toggle Slow Motion**. Default on the Steam Frame: **left d-pad down**, the d-pad of the left controller has no role during a game
  (README, Controllers). Set with the same check as the X and Y defaults (`InputManager::CheckXRDefaultMapping`): if the player already
  gave it to another action, it stays theirs and *Toggle Slow Motion* starts unmapped. No default keyboard key.
- **Toggle Aim Assist**. Default: **left d-pad up**, same check. No default keyboard key.

A press during a game, with Cheats on: the switch flips, saved, with a notice (*Slow motion near the flippers on (games are marked as
assisted)* / *off*; *Aim assist on ...* / *off*). With Cheats off: nothing. On a table without a pair of bottom flippers: the notice
says it is not available. The Controller Buttons tutorial and the README's controller table get the two rows.

### Scores

A game during which either aid was **on** (switched on, with Cheats on), even for a moment, is recorded as *assisted*, as for the drain
bumpers: notice *Score saved (assisted)*, *Assisted* badge on the Scores page, asterisk in the lobby. "On" and not "triggered": with slow
motion on, a game where no ball ever reached the flippers does not exist. `ScoreTracker` asks one function, `AnyCheatActive()`
(deflectors, slow motion, aim assist), where it asks the deflectors today (`ScoreTracker.cpp:392`, `:430`).

## 2. Slow motion

### 2.1 The game clock

VPX simulates the table in steps of 1 ms of game time, catching up with the real clock at each frame
(`PhysicsEngine::UpdatePhysics(now)`, called from `player.cpp:1872`). It already has a way to move the game clock away from the real
one: `PhysicsEngine::SkipTime(us)` shifts the whole game forward without simulating the gap (used for pauses and for main thread
stalls, `player.cpp:1871`).

Slow motion uses it at each frame: with `dt` the real time since the last frame and `s` the current speed (1 = normal, 0.5 = half),
`SkipTime(dt × (1 - s))` before `UpdatePhysics(now)`. Game time then advances by `dt × s` per frame.

- **The physics is not changed at all**: the same 1 ms steps, the same flipper strength, the same collisions; there are only fewer steps
  per real second. A shot at ½× is the same shot as at 1×, seen slower. No table can play differently because of it.
- Everything that runs on game time slows with it, by the same factor:
  - the balls, flippers, toys, drop targets, spinners;
  - the script's timers and `GameTime` / `PreciseGameTime`, so the whole game of an original table;
  - **the ROM**: `core.vbs` gives PinMAME the game time at each frame as its time fence (`Controller.TimeFence = PreciseGameTime`,
    `core.vbs:2742`), and PinMAME never runs past it. The emulated machine slows with the ball: ball save, mode timers, kickouts and
    the DMD stay in step with the playfield;
  - the lamps, flashers and DMD that the script and the ROM drive.
- Stays at real speed: the headset view, the controllers, the menu, the rendering (no camera effect), the VR room, PuP and backglass
  videos.
- The input is read at real speed and applied at game time: at ½× the player's button presses are placed twice as finely in the game.
- The catch-up limit of `player.cpp:1868` keeps working (it compares the real clock with the game clock, which already includes the
  skips).
- CPU: half the physics steps per real second at ½×, so slow motion costs less, not more.

New fork class `src/steamframe/SlowMotion.{h,cpp}`, owned by `Player` like `m_outlaneDeflectors`, created in
`GameSession::CompleteSession` next to it. `SlowMotion::Update(now)` is called on the logic thread right before `UpdatePhysics(now)`
(one guarded line in `player.cpp`, CRLF): it reads the balls, chooses the target speed, advances the ramp, calls `SkipTime`, sets the
audio gain and drives the sound effect.

### 2.2 The zone around the flippers

Made at table start from the **bottom pair of flippers**, found as for the drain bumpers (the lowest mirrored pair in the lower half,
`OutlaneDeflectors.cpp:420-450`; moved into a shared helper `FindBottomFlippers(table)`). No pair: slow motion and aim assist are not
available on the table (status line, log). Upper flippers are not taken into account (see 6).

- **Reach of a flipper**: the area its rubber sweeps between rest and full stroke (the circle sector of radius length + end radius
  around its pivot, between its start and end angles), grown by the ball radius, so that a ball the flipper can touch is inside.
- **Zone**: the reach of both flippers, plus the gap between their tips (a ball going down the middle can still be saved), grown by a
  margin of **40 VPU** sideways and upward (about 2 cm). The outlanes stay outside: a ball going down an outlane cannot be played, so it
  does not slow the game (with the drain bumpers on, the ball comes back through the inlane and enters the zone normally).
- **Left out**: the shooter lane (the plunger's lane, found as for the drain bumpers), balls held in a kicker or a lock
  (`m_lockedInKicker`), and balls above the playfield (on a ramp or a wire ramp passing over the flippers: z more than one ball
  diameter above the playfield) until they drop back on it.

### 2.3 When it slows down

A fast ball crosses a 40 VPU margin in a few ms, too late to help. So the trigger is a **prediction**: the game slows down when a ball is
expected to reach the zone within a **lead time of 0.35 s** of game time, or is already in it.

For each ball in play, at each frame:

- it is in the zone, or
- it moves toward the player (y speed > 0) and, following its current speed with the table's gravity along the playfield slope
  (`y(t) = y + vy t + ½ g t²`, `x(t) = x + vx t`), it reaches the top of the zone within 0.35 s, at an x inside the zone. Walls on the
  way are ignored (a ball deflected away simply ends the slow phase early; one deflected toward the flippers is caught by the next
  frame's prediction). The upward look-ahead is capped at 600 VPU above the pivots, the lower third of most tables.

The lead time includes the ramp in (2.4): the game is fully slowed before the ball reaches the flippers.

**Back to normal speed** when no ball meets the conditions any more, after a **release delay of 150 ms** of game time. The delay keeps a
ball that bounces off a flipper's rubber and falls back from switching the speed twice in a row. A ball hit by a flipper leaves the zone
upward fast: the start of the shot is slowed, then the game speeds back up as the ball travels: the "bullet time" look.

Only while a game is running when the score tracker knows it (attract mode never slows); otherwise as soon as a ball is in play.

### 2.4 Ramp in and out

The speed never jumps: an instant change from 1× to ½× looks like a stutter, and the ball seems to brake against something.

- **Ramp in**: **120 ms** of real time, from the current speed to the chosen one. Short, so that it is done before the ball arrives.
- **Ramp out**: **250 ms** of real time, longer and gentler: the eye follows the ball speeding up.
- Both on a smoothstep curve (slow start, slow end). A new trigger during a ramp out turns it around from the current speed, without
  going back to 1× first.
- At 90 frames per second a ramp in is about 11 frames, enough to look continuous; the speed is updated at each frame.

### 2.5 Cradling

A ball held on a raised flipper sits in the zone: without a rule the whole game (ROM, lamps, other balls) would crawl as long as the
player holds it, which helps nobody and makes the ROM's timers drag.

- **Cradled**: the ball is touching a flipper that is held up at its end of stroke, and its speed has stayed under **50 VPU/s** for
  **150 ms**. Then the game ramps back to normal speed (ramp out), with the slow-motion sound effect's exit (2.6).
- **Released**: as soon as the cradled ball moves again faster than that (the flipper is dropped for a post pass or a drop catch, or
  another ball knocks it), the game ramps in again, with no prediction needed: it is already in the zone. These are exactly the moments
  where slow motion helps most.
- A ball resting against a **lowered** flipper or rolling down it is not cradled (it moves): the game stays slow, and the aim assist
  shows its line (3).
- **Multiball**: the game is slowed if **any** ball meets the conditions of 2.3 and is not cradled. Two balls cradled, one coming down:
  slow.

### 2.6 Sound

Owner's choice: the table's sounds are **muted** while the game is slowed, and a **slow-motion sound effect** plays instead, to give
the sense that time slows down and to help the focus.

**Muting.** A fork gain stage in `AudioPlayer`, `SetTableGain(float)`, multiplied with the main volume on every output of the table:
its sound effects (playfield and backglass devices), the haptic device, the music, and every audio stream (PinMAME, AltSound, PuP).
The gain follows the speed: `gain = smoothstep((s - f) / (1 - f))`, with `f` the chosen slow speed. It reaches 0 when the game is fully
slowed and comes back with the ramp out, so the sound fades rather than cuts. The controller vibrations are kept.

The ROM produces half as much sound at ½×: its stream underruns, which plays silence (`AudioStreamPlayer`: "a live stream never ends,
underruns play silence") and leaves no backlog: when the speed comes back, the ROM's sound is in time at once. A table sound that
started before or during the slow phase comes back where it is when the gain comes back.

**The effect.** Three short sounds, made for the fork (no licensed asset: generated by a script in `steamframe/tools/`, so that they can
be changed and are ours to ship), in `src/assets/sounds/`:

- **Enter** (~350 ms): a descending whoosh (noise band-passed, its center falling from about 3 kHz to 200 Hz) over a soft low thump
  (50 Hz, fast decay), so that the "time drops" with the ramp in.
- **Hold** (a seamless loop of a few seconds): a low, muffled drone (55 Hz and its fifth, slow tremolo) and a soft heartbeat at about
  55 beats a minute, low in level: the sound of focus, not of action.
- **Exit** (~200 ms): the whoosh rising back, short.

Played head-locked (not spatialized: it is the player's state, not a place of the table), at a fixed level under the main volume
setting, through a path the table gain does not touch. Enter plays at the start of the ramp in and crossfades into the hold loop; exit
plays at the start of the ramp out and the loop fades out over 150 ms. Slow phases are short (often under a second) and come several
times per ball, so: if the next ramp in starts less than 400 ms after an exit, the enter whoosh is skipped and the hold loop simply comes
back (no whoosh at every bounce); a phase shorter than the enter sound fades it and plays the exit.

### 2.7 Limits

- **Tables without the time fence**: a table carrying its own old copy of `core.vbs`, without `TimeFence`, leaves the ROM at real speed
  while the ball slows: playable, but the ROM's timers (ball save, modes) run twice as fast as the playfield. *Implemented:* not
  detected nor logged yet; the sweep (5) would give their number.
- **Scripts on real time**: script code that reads the real clock (VBScript `Timer`, `Now`), FlexDMD or UltraDMD animations, and PuP
  video timings stay at real speed.
- **Analog nudge**: the sensor of a cabinet is read at real speed; its filter is in game time. To check with a cabinet; the controller
  nudges (bumpers, left stick) are impulses and are not affected.
- **Tilt**: not detected (no generic way); a tilted game still slows near the flippers, harmlessly.

## 3. Aim assist

### 3.1 What it shows

While a ball is on a **lowered** flipper (touching it, or rolling down it, or within a few VPU of its rubber and moving toward it), a
thin line on the playfield shows the path the ball would take if that flipper were fired **now**: from where it would leave the
flipper, along its path at ball-center height, to the **first point where it would hit something** (a post, a wall, a target, a ramp
entrance, the other flipper). A small ring marks that point. The line follows the ball at each frame: as the ball rolls down the flipper,
the line sweeps across the playfield, and the player fires when it points at the shot they want.

- Shown for each flipper of the bottom pair that has a ball on it (two balls, two lines).
- Not shown for a **cradled** ball (flipper held up): firing "now" does nothing there. Once the player drops the flipper, the ball rolls
  and the line appears; with slow motion on, there is time to choose the moment.
- Fades in over 100 ms and out as soon as the ball leaves the flipper or the flipper moves; never shown while the flipper is raised.
- Look: a 4 mm wide ribbon, slightly above the playfield, unlit and bright (cyan, so that it is not taken for a part of the table, as
  the drain bumpers are red), dashed, fading with distance; the ring at the first hit. Drawn with depth test (hidden under ramps), not
  in the reflections.

### 3.2 How the path is computed: a dry run of the flip

The shot cannot be read from a formula: it depends on where the ball is on the flipper, its speed and spin, the flipper's strength,
EOS torque and elasticity, all of which the physics engine already knows how to combine. So the aim assist **runs the physics of the
flip on copies**, without touching the real game:

1. **Flip phase.** A copy of the ball (`HitBall`, position, velocity, angular momentum) and a copy of the flipper's collider and mover
   (`HitFlipper` / `FlipperMoverObject`, current angle and speed), with its solenoid on, simulated in 1 ms steps with the engine's own
   ball and flipper code, until the ball leaves the flipper (or 300 ms). The copies only collide with each other and with the static
   colliders around the flipper.
2. **Flight.** From there the ball's path at constant gravity along the slope (a straight line on fast shots, a slight curve on slow
   ones), in steps of 2 ms, tested against the colliders of the table with their own `HitTest` (static quadtree and dynamic parts:
   drop targets as they are now, the other flipper at rest) until the first hit, or 2000 VPU.
3. The points of 2 are the line; the hit point is the ring.

**Dry run**: the copies must not have side effects. `HitFlipper::Collide` and the mover fire script events (`Hit`, `Collide`, `EOS`,
`BOS`: `hitflipper.cpp:407`, `:1057`), the fork's rumble (`:1075`), and the collisions touch hit counters. A guarded `m_dryRun` flag
on the copies skips all of that (upstream file, `VPX_STEAM_FRAME` branch). The flight phase only calls `HitTest`, which computes a time
of contact without changing anything. The flipper's random **scatter** (`m_scatter`) is left at 0 in the dry run: the line is the
average shot.

Cost: about 100 to 300 small steps per flipper with a ball, at most once per frame, a fraction of a millisecond on the logic thread.
Nothing when no ball is on a flipper.

### 3.3 Accuracy

The dry run reproduces VPX's physics, not the table's script. Modern tables (VPW, nFozzy physics) **change the shot in their script**:
flipper "tricks" change the strength and the EOS torque while the button is held, and the polarity and velocity corrections rewrite the
ball's speed in the flipper's `Collide` event according to where it was hit. The raw line can then be off by a few degrees, which is a
lot over 1.5 m of playfield.

So the aim assist **calibrates itself on the real flips**:

- each real flip with a ball on the flipper is recorded: where the ball was on the flipper (from the pivot to the tip, in 20 bins),
  its speed, the predicted direction of the dry run, and the direction the ball actually took once it left the flipper (measured from
  the real ball, a few ms later);
- per flipper and per bin, the average difference (angle and speed) is kept and applied to the next lines, with more weight as flips
  are added;
- saved per table (in the table's settings folder), so that a table played often is precise from its first ball.

Until a bin has a few flips, the line is drawn with a **faint cone** around it, its width the expected error; the cone narrows as the
calibration improves. The log gives the error per flipper (`[AimAssist] left flipper: 37 flips, error 0.8°`). *Implemented:* the log gives
each measured flip (`[AimAssist] Left flip at 55% of the flipper: 0.73 degrees from the dry run`); the calibration file is
`aim-assist.json` in the preferences folder, keyed by the table's file name; the line starts at the ball. The release delay of slow
motion is 80 ms (150 ms kept the game slow after a ball had clearly left the flippers).

*Added after the first headset test:* **Aim assist delay** (`Player.AimAssistDelay`, menu slider 0 to 200 ms, 10 ms by default since the
second headset test, 100 ms at first). The
line was the shot of a flip at the very moment it is drawn, but the press comes later (reaction, input, ROM, coil) while the ball keeps
rolling. The dry run now lets the ball roll on the lowered flipper for the delay, then fires: the line is the shot of a press that
long after it is seen. The delay is real time, turned into game time by the current slow-motion speed. The calibration still
compares the real flips with a dry run without delay (made each frame alongside), so it keeps measuring the script's corrections only.
Checked on the Mac (MM, slow motion 50 %): the line at each moment matched the undelayed shot 50 ms of game later within about 1°.

### 3.4 Limits

- Bottom pair of flippers only (as slow motion); upper flippers later (6).
- The first hit only: what the ball does after it is not shown (a deliberate limit: past the first bounce the path depends on too much).
- Spin (english) from the rubber is in the dry run; the scatter is not.
- Tables whose script moves the ball by hand after a flip (rare) are not predicted.

## 4. Settings and code

| Setting (`Settings_properties.inl`, fork block) | Kind | Default | Saved |
| --- | --- | --- | --- |
| `Player.SlowMotion` | bool | false | application |
| `Player.SlowMotionSpeed` | float 0.25 to 0.9 | 0.5 | application |
| `Player.AimAssist` | bool | false | application |

- `src/steamframe/SlowMotion.{h,cpp}`: zone, trigger, cradle, ramps, audio gain, sound effect.
- `src/steamframe/AimAssist.{h,cpp}`: dry run, calibration, line mesh (a dynamic vertex buffer updated per frame, as the ball trails of
  `ball.cpp`), its render call next to the balls'.
- `src/steamframe/BottomFlippers.{h,cpp}` (shared helper, from `OutlaneDeflectors.cpp`).
- Upstream files, guarded by `VPX_STEAM_FRAME`: `player.cpp` (the `Update` call, CRLF), `hitflipper.h/.cpp` (`m_dryRun`),
  `AudioPlayer.h/.cpp` (table gain, the effect's path), `InputManager.h/.cpp` (the two actions and their defaults).
- `Launcher.cpp` (`AddHomePageTableItems`): the items of 1 under Cheats, with the [KEY] lines from `GetMappingLabel`.
- `ScoreTracker.cpp`: `AnyCheatActive()`.
- `steamframe/tools/slowmo-sounds.py` and `src/assets/sounds/slowmo-{enter,hold,exit}.ogg`.
- Docs: README (Cheats section, controller table), Controller Buttons tutorial, `docs/Steam Frame Branch.md`, this document.

## 5. Plan and checks

Work on a branch `cheats-slowmo` in its own worktree, as for the drain bumpers; Mac first, then the Frame dev slot.

1. **Slow motion without sound**: clock, zone, trigger, ramps, cradle, menu, button, assisted flag. On Medieval Madness on the Mac,
   with a log line per transition (`[SlowMotion] slow: ball 2 in 0.21 s` / `normal: cradled` ...) and the live ball control: balls
   dropped from the inlanes, the slingshots and the center at several speeds; a cradle, a post pass and a drop catch; the castle
   multiball; the ROM's ball save measured in real time (5 s of game at ½× = 10 s). **Feel check on the Frame by the owner before going
   on**: the switching may feel good or distracting, and the lead time, margin and ramps are tuned there.
2. **Sound**: the table gain, the three effect sounds and their sequencing; listened in the headset (level, fatigue over a long game).
3. **Aim assist**: dry run (raw line) on a table without script corrections first, then on MM with the calibration; check the line
   against real shots filmed with the frame recorder of `xr-sim`.
4. **Library sweep** on the Frame (the headless sweep of the drain bumpers): for each table, bottom pair found or not, ROM time-fenced or
   not, in the doc.
5. Docs, and the owner's test of the whole on the Frame.

## 6. Open questions and later ideas

- Global switches (proposed) or per table, as the drain bumpers?
- The default buttons (left d-pad down and up): to confirm in the headset that the thumb reaches them while holding the flippers.
- A visual cue while slowed (a slight vignette or desaturation) on top of the sound: not planned unless the sound alone is not enough.
- Upper flippers in the zone and the aim assist (tables such as Twilight Zone, Attack from Mars): the same code with more flippers.
- A "duck to -18 dB" setting instead of the mute, if the mute dips feel too frequent.

## 7. Rewind (added 2026-12-10)

Asked after the first headset test: a button that runs time backward to recover a missed shot, up to 10 seconds, and, with slow motion
on, a slowdown as a ball heads for the drain, to leave time to choose to rewind.

- **What goes back.** Only the balls (position, speed, spin, orientation) and the flippers (angle, speed). The ROM has no save state and
  the script's state cannot be restored, so points, lights, modes, dropped targets and toys stay as they are.
- **Recording.** `Rewind::Update`, on the logic thread before slow motion and `UpdatePhysics`, records a snapshot every 4 ms of game
  time on a timeline that leaves out the time spent rewinding; 10 s are kept. Only the balls the table has not counted are recorded:
  a ball leaves the history (removed from every snapshot) when it is caught by a kicker, enters a trigger or a kicker below the bottom
  flippers' tips (outside the shooter lanes: the drain switch, whose Hit event tells the script and the ROM; on Medieval Madness the
  kicker sw35), or rests past the tips for a second (a table that reads its trough otherwise). A ball past the tips that has not reached
  the drain switch can still be brought back (owner's request after the first version, which stopped at the tips). The history is
  cleared when the table releases or creates a ball: the balls cannot go back past a moment the table has counted. A press with only a
  drained ball says "the ball has drained".
- **Holding the button.** The game clock is frozen (the real time skipped with `SkipTime`, so the physics, the script's timers and
  PinMAME stop), and the balls and flippers are shown at the recorded moments, blended between snapshots, going back at the game's pace,
  then up to 3x after 2 s of holding. Their speed is shown as zero (rolling sounds of the script stay quiet). The flippers' Animate event
  is fired, since tables that draw their own flippers (VPW) do it from there and the game time does not move. The table's sounds are
  muted (by slow motion when the table has it, otherwise by the rewind) and `rewind-loop.wav` plays, its pitch rising with the speed.
- **Letting go.** The balls and flippers take the recorded snapshot at or just before the moment shown, speed included; the later
  history is dropped and the game clock starts again (`rewind-end.wav`). A ball change while frozen (by a script timer) stops the rewind
  and puts the balls back as they were.
- **Drain watch.** With the rewind and slow motion on, a ball below the flipper pivots going down (faster than 0.3 VPU/VPT), outside the
  shooter lanes (plunger x range grown by the ball), keeps the game slowed, until it reaches the drain switch or stops.
- **Limits.** A table that tells the ROM about the drain other than through a trigger or kicker below the flippers (a switch set from
  a script timer reading the ball's position) could let a ball be rewound in the second before it rests: the ROM would then have a ball
  in play it believes drained. Toys moved by the ball meanwhile (a spinning disc, a magnet's hold)
  are not rewound. Checked on the Mac with Medieval Madness: the ball went back along its path with the game time frozen, and resumed
  with its recorded speed; the drain watch held the slowdown down the middle until the ball stopped.
