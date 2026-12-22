# HD adventure map

The HD edition adds the adventure map features below. Each needs the HD
data folder, `_HD3_Data`, beside the executable; without it the map looks
and plays as in the original game. Settings are keys of
`_HD3_Data\Settings\sod.ini`; the [HD fixes](hd-fixes.md) are listed
separately.

## Object messages in the status panel

Setting: `UI.AdvMgr.SkipMapMsgs` (on by default), also the System
Options checkbox "Show object messages", which takes the place of
"Spell Book Animation": ticked, the messages come as dialogs; clear, they
go to the panel. The choice is saved at once. A right click on the box
names it.

When the player's hero visits most map objects, the news no longer comes
in a dialog with an OK button. The status panel at the bottom right shows
it for seven seconds instead, and the hero walks on:

- a message without a picture is shown whole, in a small font;
- a message with pictures shows its first line over one or two pictures,
  each with its caption (an amount, an artifact, spell or skill name);
- a few objects show a short title instead: a spell scroll, an artifact
  picked up (its picture and name), the Magic Well and Magic Spring (the
  spell points gained), an empty Pyramid or Warrior's Tomb, an empty
  creature bank of the undead, and the creatures raised by Necromancy
  after a battle;
- a Shrine whose spell the hero cannot learn and a Witch Hut whose skill
  the hero cannot learn show the message's first line and the spell or
  skill.

Objects that ask a question still do. Three questions are skipped as if
the player had said yes: a creature dwelling opens its recruit window at
once (except a dwelling whose first creature is of the lowest level and
waiting, which join for free, so the question still matters), and so do
the Refugee Camp and the War Machine Factory. The recruit windows can be
closed without buying, as before. The battle's tactics hint is not shown
either. Messages that HD leaves as dialogs stay dialogs: treasure chests
and other choices, Scholars, the Idol of Fortune except on odd weekdays,
map events, the Eye and Hut of Magi, and the like.

Nothing here changes what a visit does: the panel only replaces the
dialog, and the setting is not saved in games or sent to other players.
