# Cheats

Aids to practise a table, or just to have fun: **drain bumpers** that keep the ball out of the outlanes, **slow motion** while a ball
comes down to the flippers, and an **aim assist** line that shows where a ball on a lowered flipper would go. They are off by default,
each has its own button on the controllers, and a game played with one of them is marked as *assisted* in the scores.

[![Cheats: the video](img/cheats-video.jpg)](https://youtu.be/jn8qLhFvtic)

**▶ [Watch the video](https://youtu.be/jn8qLhFvtic)** (2:01): the same steps in the headset, on Medieval Madness. The text below follows it, with
more details. Full reference: [Cheats](../../.github/README.md#cheats) in the README, and the design notes
[Outlane deflectors](../steam-frame/Outlane%20Deflectors.md) and
[Cheats: slow motion and aim assist](../steam-frame/Cheats%20-%20Slow%20Motion%20and%20Aim%20Assist.md).

## 1. Without cheats

On each side of the flippers, the outer lanes (the **outlanes**) lead straight to the drain: a ball that goes down one is lost.

![A ball down the left outlane, without cheats](img/cheats-01-outlane.jpg)

## 2. Turn the cheats on

During a game, open the menu: **This table**. Switch **Cheats** on. It is off by default, and while it is off none of the aids works,
whatever their own switches say: the table plays as it was made.

![This table: Cheats on](img/cheats-02-menu.jpg)

With Cheats on, the aids appear under it:

| Item | Default | What it does |
|---|---|---|
| **Outlane deflectors** | off, saved for each table | The drain bumpers. The line under it says how many outlanes the game found on this table. |
| **Slow motion near the flippers** | off, for all tables | The game slows down while a ball comes down to the flippers. |
| **Slow motion speed** | 50 % | The speed of the game while slowed, 25 to 90 %. |
| **Aim assist** | off, for all tables | A line shows where a ball on a lowered flipper would go. |
| **Aim assist delay** | 10 ms | The line shows the shot of a press that much later than now. |
| **Rewind** | off | Holding the left d-pad left takes the balls back up to 10 seconds (not shown in the video). |

Under each switch, a line names the button that switches it during a game (step 6).

![Further down: Aim assist and its delay](img/cheats-03-menu-aim.jpg)

Select **Resume** to go back to the game.

## 3. Drain bumpers

With the drain bumpers on, a **red wedge** caps the top of each outlane. A ball heading into the outlane rolls along it, over the post,
into the inlane, and reaches the flipper instead of draining. They are red so that nobody takes them for a part of the table.

![The same ball, with the drain bumpers: over the post, into the inlane](img/cheats-04-bumpers.jpg)

The game finds the outlanes by itself, from the shape of the table: no setup per table. A wedge only appears once no ball is in its way.

**X** on the right controller switches them off and on at any time of the game. A notice on the glass says so: *Outlane deflectors off*,
*Outlane deflectors on (games are marked as assisted)*. The choice is saved for the table.

![X: the notice on the glass](img/cheats-05-x.jpg)

## 4. Slow motion near the flippers

With slow motion on, the whole game slows down while a ball comes down to the flippers, and speeds back up once the ball has left them.
The game sees the ball coming, so it is already slowed when the ball gets there.

- **Everything in the game slows**: the balls, the flippers, the toys, the script's timers, and the ROM of the table (ball save, modes and
  the display stay in step with the ball). The table's sounds are muted while slowed, and a slow-motion sound plays instead.
- **The physics is not changed**: a shot at 50 % is the same shot as at full speed, seen slower.
- **The rest stays at full speed**: your view, the controllers, the menu, the VR room.

![Slow motion: the ball coming down to the flippers](img/cheats-06-slow.jpg)

**Down on the left controller's d-pad** switches it off and on during a game, with a notice on the glass. Its speed is in the menu
(**Slow motion speed**, 25 to 90 %).

## 5. Aim assist

While a ball rolls on a lowered flipper, a **cyan line** shows where the ball would go if the flipper were fired now, up to the first
thing it would hit. It moves as the ball rolls down the flipper: fire when it points where you want.

![The aim line, before the flip](img/cheats-07-aim.jpg)

It is made to go with slow motion, which gives the time to read the line and pick the moment. **Up on the left controller's d-pad**
switches it during a game. With **Aim assist delay** (10 ms by default), the line shows the shot of a press made that much after you
see it.

## 6. The buttons and the scores

| Button | During a game, with Cheats on |
|---|---|
| Right controller, **X** | Drain bumpers on or off |
| Left controller, d-pad **down** | Slow motion on or off |
| Left controller, d-pad **up** | Aim assist on or off |
| Left controller, d-pad **left** (held) | Rewind |

With Cheats off, these buttons do nothing. You can give the actions other buttons in **Controls**.

![The three buttons](img/cheats-08-buttons.jpg)

**Assisted scores.** A game played with an aid on, even for a moment, is recorded as *assisted*: the notice says *Score saved
(assisted)*, the score gets an asterisk in the lobby and an *Assisted* badge on the browser's Scores page. Assisted scores stay in the
table's leaderboard. Switching **Cheats** off stops every aid at once.
