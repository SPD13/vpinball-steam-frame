# SPIKE 2 Tables with VPMU

The tables of Stern's SPIKE 2 machines (Godzilla, Rush, Iron Maiden, JAWS, Star Wars, Deadpool, The Mandalorian and about 25 more) play
the real game, with its rules, its LCD and video clips, its sounds and its settings, through **VPMU**, a plugin that comes with the game.
Chicago Gaming's remakes (Medieval Madness, Attack From Mars, Cactus Canyon, Monster Bash) play the same way. A table needs two things,
and the Frame makes both from the **VPMU** page of the browser: the game's **ROM set**, made from the SD card image of your machine, and
a **table made for VPMU**, published so or converted from a table made for PinMAME.

[![SPIKE 2 tables with VPMU: the video](img/vpmu-video.jpg)](https://youtu.be/8jkbyk_3pjQ)

**▶ [Watch the video](https://youtu.be/8jkbyk_3pjQ)** (4:09): the same steps in the browser and in the headset, with Star Wars LE (Stern
2017) and Medieval Madness (Williams 1997). The text below follows it. Full reference, with the sets made on a computer, the list of the
tables that can be converted and how it works: [Stern SPIKE 2 Tables](../steam-frame/Stern%20SPIKE%202%20Tables.md).

> [!IMPORTANT]
> **No ROM set or game software comes with the game, with VPMU or with its tools.** You obtain the SD card image of your machine
> yourself. Never share a ROM set: it is the maker's software. A table, and its converted copy, are their authors' work: keep them for
> your own use.

## 1. Open the VPMU page

In the game, turn **Wi-Fi upload** on (table picker, **Add tables from a browser**) and open the address it shows in the browser of a
phone, tablet or computer on the same network. The **VPMU** page is in the menu at the top of every page.

It has two parts: **ROM sets from SD card images** on the left, **Convert tables for VPMU** on the right, with the tables of your
library sorted by what VPMU can do with them.

![The VPMU page](img/vpmu-01-page.jpg)

## 2. Make the ROM set from the SD card image

1. Under **ROM sets from SD card images**, click **Choose the SD card image** and pick the game's image, the `.sdcard.raw.zip` file
   (or the `.sdcard.raw` in it). Here, `star_wars_le-1_31_0.Release.8G.sdcard.raw.zip`: Star Wars Limited Edition, code 1.31.0.
2. The image uploads to the Frame. Keep the page open until the upload ends: it is several gigabytes (4.1 GB here) and takes a while
   over Wi-Fi.

![The image uploading](img/vpmu-02-uploading.jpg)

3. The Frame then makes the set with the VPMU app, which recognises the machine and the code version and checks every ROM in it. Its
   progress shows on the page. **Stop** ends it.

![The set being made](img/vpmu-03-making.jpg)

4. *ROM set added to the ROM folder*: the set, here `swars_131h.zip`, is in the ROM folder. It is named after the game and its code
   version (`h` for the Limited Edition), as tables ask for it. The image is deleted, whether the set could be made or not.

![The set added to the ROM folder](img/vpmu-04-set-added.jpg)

The Frame needs room for the image while the set is made (the image plus a set of about the same size). One set is made at a time.

## 3. Add a table made for VPMU

A table made for VPMU is uploaded as any other table: **Add table** on the **Tables** page opens the **Files** page, where
**Upload File** takes the `.vpx` (or a `.zip` of the table's folder). Here, *Star Wars LE (Stern 2017) v0.93 VR TFC MOD*, whose script
runs the game with VPMU and asks for the set `swars_131h`.

![Uploading the table](img/vpmu-05-upload-table.jpg)

On the **Tables** page, the table carries a blue **VPMU** tag: it runs on VPMU.

![The VPMU tag](img/vpmu-06-tag.jpg)

The **VPMU** tab lists only the tables that run on VPMU. It shows once the library has one.

![The VPMU tab of the browser](img/vpmu-07-tab.jpg)

A table made for VPMU needs no conversion: the VPMU page lists it under **Ready for VPMU**, with its set (here *ROM set swars_131h: in
the ROM folder*).

## 4. Play it from the VPMU tab

In the headset, the table picker had no VPMU tab before the upload:

![The picker before the upload](img/vpmu-08-picker-before.jpg)

It now has one, after **Newly added**, with Star Wars LE and its **VPMU** tag:

![The VPMU tab in the headset](img/vpmu-09-picker-tab.jpg)

The table's page says it: *Runs on VPMU: the game of a Stern SPIKE 2 or Chicago Gaming machine, from its ROM set*. Select **Play**.

![The table's page](img/vpmu-10-table-page.jpg)

VPMU boots the machine's own program, as the real machine does: the table takes a few seconds longer to start. This table loads VPMU
the older way (it uses `spike2.vbs`), so VPMU shows a notice on the glass: *This table's script is out of date for this version of
VPMU*. It still plays; a newer version of the table will remove the notice. The copies the VPMU page converts (step 5) start the new
way, without it.

![The machine booting, and VPMU's notice](img/vpmu-11-notice.jpg)

Insert coins (Star Wars LE asks for two per credit), press **Start** and play the real game: its rules, its modes, and the video clips
on the LCD.

![Star Wars LE on VPMU](img/vpmu-12-game.jpg)

The game's settings, audits and high scores are saved when you leave the table, as in the machine. The Frame's leaderboards do not
record the games of VPMU tables yet.

## 5. Convert a table on the Frame

Tables made for PinMAME do not start VPMU. The right part of the VPMU page converts them: **vpmu-patcher**, which comes with the game,
makes a copy, `<table> (VPMU)`, beside the table. Only its script changes; the table itself is left as it is.

- **Can be converted**: the tables of SPIKE 2 games made for PinMAME that vpmu-patcher knows (none in this library).
- **Williams and Bally tables that can play a remake instead**, folded under the list: Medieval Madness, Attack From Mars, Cactus
  Canyon, Monster Bash. They play the original game with PinMAME and need nothing. Their copy plays Chicago Gaming's remake instead,
  another program with its own rules, whose set is made from the remake's software.
- **Ready for VPMU**: the tables that already run on VPMU (Star Wars LE).

![The conversion lists](img/vpmu-13-convert.jpg)

Open the remakes group and tick **Medieval Madness (Williams 1997)**. Its line says what its copy plays and the set it needs: *ROM set
mmr_300: in the ROM folder*. Keep **Show VPMU's display on the table's DMD flashers that have no link** ticked, as it is by default.
Leave **Lamp fades** off unless you want to check the table's flashers after.

![Medieval Madness ticked](img/vpmu-14-mm-ticked.jpg)

Click **Convert selected**. A few seconds later, the copy is in the library: *Converted: Medieval Madness (Williams 1997) VPW v1.0.1
(VPMU).vpx*. The log lists each change made to its script. Converting again replaces the copy.

![The copy made](img/vpmu-15-converted.jpg)

In the headset, the copy is in the **VPMU** tab, beside Star Wars LE:

![Both tables in the VPMU tab](img/vpmu-16-picker-both.jpg)

**Play** it: the remake's program starts on the table's DMD, here Medieval Madness Remake 3.0.0, with its own rules and its colour
display. The original table still plays the Williams game with PinMAME.

![The Medieval Madness Remake on VPMU](img/vpmu-17-mm-game.jpg)

## 6. The VPMU tab in the browser

The browser's **Tables** page has the same **VPMU** tab as the headset, and the same tags: here both tables, the one made for VPMU and
the converted copy.

![The VPMU tab of the browser, with both tables](img/vpmu-18-web-tab.jpg)

## If it does not work

| What happens | What to do |
|---|---|
| "The table can not work: ROM set missing" | The set the table names is not in the ROM folder: make it from the SD card image of that game and code version (step 2). |
| A table of a SPIKE 2 game does not start its game though the set is there | The table is made for PinMAME: convert it (step 5), or play its ` (VPMU)` copy. |
| The game's code version differs from the set | Each table works with the set it names: make the set of that version. |
| A new table is missing from the VPMU page's lists | Click **Scan the library again**. |
| The copy's display stays blank | Convert it again with **Show VPMU's display on the table's DMD flashers that have no link** ticked. |

More cases in [Stern SPIKE 2 Tables](../steam-frame/Stern%20SPIKE%202%20Tables.md#7-if-it-does-not-work).
