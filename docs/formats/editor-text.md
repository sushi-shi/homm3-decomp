# Translation files from the editors

[Format index](README.md) | [Installed text](text.md) | [Maps](maps.md) | [Campaigns](campaigns.md)

Export from the document you intend to translate. The file has no
record counts or field IDs. Both importers walk a copy of the open
document, using its current objects, flags and order to decide which
lines to expect. Moving an object or adding a prologue after export can
make the old file fail to load. A failed parse leaves the open document
unchanged.

Both editors open a Windows text stream. Each physical line ends in
CR LF. A line break inside a description, biography or message travels
as one tab and becomes a line break again on import. Preserve empty
lines, punctuation and headings. Both editors export and import UTF-8.
A file with invalid UTF-8 leaves the open document unchanged.

```text
   <label>          text supplied by the editor in its own language
   blank            one empty line
   field X          two lines, as below

                    <X>:
                    value on one physical line

   example value    Look north.TABThen turn left.
   after import     Look north.
                    Then turn left.
```

Here TAB stands for byte 09. The angle brackets and the word `blank`
are notation. Use the actual localized labels from the export.

## Map editor

[MapDoc.cpp](../../src/Editor/MapDoc.cpp) handles the file.
[GameMap.cpp](../../src/Editor/GameMap.cpp) controls the order. The
section labels, including the final one, come from the
[editor strings](../../src/Editor/MapEditorText.cpp). The numbers at
right index `akGeneralStringImp`. They are absent from the file.

```text
   ===== <map name> =====                              139
   name
   blank
   ===== <map description> =====                       140
   description
   blank
   ===== <rumors> =====                                141
     repeat   blank, field Name, field Text
   blank
   ===== <timed events> =====                          142
     repeat   blank, field Name, field Message
   blank
   +-- Shadow of Death maps only
   | ===== <heroes> =====                              247
   | repeat   blank, field Name and/or field Biography
   | blank
   +--
   ===== <objects> =====                               143
     repeat   blank, object heading, object fields
   blank
   ===== <end of file> =====                           148
```

Every repeated part can be empty. The section heading and the blank
line at the end of that section remain. [Rumors](../../src/Editor/Rumor.cpp)
keep their stored order. Map-wide [timed events](../../src/Editor/TimedEvent.cpp)
are sorted by first occurrence, preserving the order of ties. The
heroes section visits hero IDs in order. A prototype contributes only
the name or biography that differs from its default, or both.

### Object headings and fields

For each layer, surface first, visit objects in the layer's object ID
order. Only objects for which `hasText()` is true contribute a heading.

```text
   (x, y, layer) ***<object type name>***

   anchor (10, 7)    trigger offset (2, 1)    surface layer 0
       . . .                                  x = 10 - 2
       T . .                                  y =  7 - 1
       . . @        heading starts with       (8, 6, 0)
```

An object without a trigger uses its anchor. Spaces after the commas,
the space after the closing parenthesis and both sets of stars are
checked on import. The common field labels are Name (144), Message
(145), Text (146) and Biography (209).

| Object | Lines after the heading |
| --- | --- |
| [Hero](../../src/Editor/Hero.cpp) | Custom Name, then custom Biography for Armageddon's Blade and later. Omit each field that uses its default. |
| [Monster](../../src/Editor/Monster.cpp) or [treasure](../../src/Editor/ObjectSpecializations.cpp) | One Message field when the message is nonempty. |
| [Pandora's Box](../../include/Editor/BlackBox.h), [sign or ocean bottle](../../src/Editor/ObjectSpecializations.cpp) | One Message field even when empty. |
| [Quest location](../../src/Editor/QuestLocation.cpp) | A single Message label followed by one line per nonempty quest message, in slot order. No placeholders for skipped slots. |
| [Town](../../src/Editor/Town.cpp) | Its custom Name if present, then the visiting hero and local events as below. |

```text
   town with a visiting hero who has text
       blank
       <visiting hero label with hero type>:             147
       hero fields

   town with local events
       blank
       <timed events>:                                   142
       repeat   blank, field Name, field Message
```

Both blocks can occur together. Local events follow their stored order.

The importer turns tabs in map, rumor, event, hero and town names
into spaces. It truncates map names to 30 characters, map descriptions
and rumor texts to 300, hero names to 12, town names to 14 and signs
to 150. The 300-character limit on timed event, monster and treasure
messages applies to Restoration of Erathia maps. A rumor needs a
nonblank name and text. Timed event names and custom hero and town
names must also contain a nonspace character.

## Campaign editor

[CampaignFile.cpp](../../src/CampaignEditor/CampaignFile.cpp) opens the
file. [Campaign.cpp](../../src/CampaignEditor/Campaign.cpp) walks
scenarios in order, skipping each region without an attached map.
The [campaign strings](../../src/CampaignEditor/CampaignEditorText.cpp)
supply the field labels. The campaign name has a 60-character limit, its
description 300 and each region description 600.

```text
   field Name                                           45
   blank
   field Description                                    46
   blank

   repeat for each scenario with a map
       blank
       <map name> - <region name>
       blank
       field Right click text                           47
       if the scenario has a prologue
           blank
           field Prologue                               48
       if the scenario has an epilogue
           blank
           field Epilogue                               49
       blank
```

There are **two** empty lines before each map name. One closes the
preceding block and one opens this one. The map and region names
identify the block and must match exactly. Only the text of an
existing prologue or epilogue changes. Its movie and music survive
the import. This file ends after the final blank line.
