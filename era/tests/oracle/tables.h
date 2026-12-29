/* What the scripts and mods make of the tables that every rule and window
 * reads: creatures, artifacts, spells, skills, heroes and all texts. Both
 * programs include this file. Rows and columns have the names of the port's
 * headers; the original has the same layout (include/Game/armygrp.h,
 * artifact.h, sskilltraits.h, herotraits.h, herospec.h, textresource.h).
 *
 * A column is its kind, how many of them follow each other, and its name:
 * i a number, x flags, h a short, b a byte, f a float, s a text. */
typedef struct {
    const char* symbol;     /* the variable that points to the table: how its name in the port begins */
    unsigned at;            /* and where it is in h3era.exe */
    const char* name;
    int rows, size;
    const char* columns;
} Table;

static const Table tables[] = {
    {"?akCreatureTypeTraits@@3", 0x6747B0, "creature", 197, 116,
     "i town,i level,s sample,s sprite,x attributes,s name,s plural,s ability,i7 cost,i fightValue,i value,"
     "i growth,h horde,i hitPoints,i speed,i attack,i defense,i damageLow,i damageHigh,i shots,i spells,"
     "i wanderingLow,i wanderingHigh"},
    {"?akArtifactTraits@@3", 0x660B68, "artifact", 171, 32,
     "s name,i cost,x slots,i class,s description,i combo,i part,b disabled,b spells"},
    {"?akSpellTraits@@3", 0x687FA8, "spell", 81, 136,
     "i karma,s sample,i effect,x flags,s name,s short,i level,i school,i4 mana,i power,i4 bonus,i9 chance,"
     "i4 value,s4 description"},
    {"?akSSkillTraits@@3", 0x67DCF0, "skill", 28, 16, "s name,s3 description"},
    {"?akHeroClassTraits@@3", 0x67DCEC, "class", 18, 64,
     "i town,s name,f aggression,b4 first,b4 chance,b4 chanceFrom10,b28 skill,b9 tavern"},
    {"?akHeroTraits@@3", 0x67DCE8, "heroType", 156, 92,
     "i sex,i race,i class,i skill1,i mastery1,i skill2,i mastery2,b book,i spell,i stack1,i stack2,i stack3,"
     "s small,s large,b original,b expansion,b special,i unused,s name,i low1,i high1,i low2,i high2,i low3,i high3"},
    {"?akHeroSpecificAbilities@@3", 0x679C80, "specialty", 156, 40,
     "i kind,i subject,i attack,i defense,i damage,i from,i to,s short,s medium,s long"},
    {"?akArtifactSlotTraits@@3", 0x660B64, "slot", 19, 8, "s name,i type"}
};

/* The texts: lines, or lines of cells. */
enum { LINES, CELLS };
static const struct { const char* symbol; unsigned at; int kind; } tableTexts[] = {
    {"?CreatureGenerator_1_Names@@3", 0x6913A0, LINES},
    {"?ExtraInfoText@@3", 0x6913B8, LINES},
    {"?CreatureGenerator_4_Names@@3", 0x69168C, LINES},
    {"?AdventureEventText@@3", 0x696A68, LINES},
    {"?RandomSignText@@3", 0x696A6C, LINES},
    {"?ArtifactEventText@@3", 0x696CC0, LINES},
    {"?RandomTavernText@@3", 0x6972E4, LINES},
    {"?TurnDurationText@@3", 0x69FB70, LINES},
    {"?LCDescriptions@@3", 0x69FC50, LINES},
    {"?VCDescriptions@@3", 0x69FC84, LINES},
    {"?ResourceNames@@3", 0x6A5390, LINES},
    {"?MineNames@@3", 0x6A5438, LINES},
    {"?HeroBioText@@3", 0x6A5820, LINES},
    {"?CampaignRegionNames@@3", 0x6A5C8C, CELLS},
    {"?GameText@@3", 0x6A5DC4, LINES},
    {"?CampaignDialog@@3", 0x6A5EC8, CELLS},
    {"?HallText@@3", 0x6A5F14, LINES},
    {"?mine_event_text@@3", 0x6A5FE4, LINES},
    {"?SpecialBuildingText@@3", 0x6A60A8, CELLS},
    {"?ArrayText@@3", 0x6A60AC, LINES},
    {"?DwellingText@@3", 0x6A62F0, CELLS},
    {"?g_keymasterTentColorTable@@3", 0x6A62F4, LINES},
    {"?TownText@@3", 0x6A62F8, LINES},
    {"?NeutralBuildingText@@3", 0x6A65D0, CELLS},
    {"?PrimaryStatNames@@3", 0x6A6C5C, LINES},
    {"?AdvObjNames@@3", 0x6A6CB0, LINES},
    {"?custom_camp_text@@3", 0x6A6CE0, LINES},
    {"?CreditsText@@3", 0x6A74B8, LINES},
    {"?HelpText@@3", 0x6A7580, CELLS},
    {"?PlayerColors@@3", 0x6A7584, LINES},
    {"?OVText@@3", 0x6A75B8, LINES},
    {"?CastleText@@3", 0x6A7770, LINES},
    {"?TerrainNames@@3", 0x6A7774, LINES},
    {"?HeroText@@3", 0x6A7830, LINES},
    {"?HighScoreDefaults@@3", 0x6A7850, CELLS},
    {"?TownNameText@@3", 0x6A7DF4, CELLS},
    {"?TavernText@@3", 0x6A7DF8, LINES},
    {"?SecondarySkillLevelNames@@3", 0x6A7F68, LINES}
};

static const char* tableText(const char* text)
{
    return !text ? "none" : IsBadReadPtr(text, 1) ? "?" : field(text);
}

/* "variable" gives the address of a table's variable by its symbol or place. */
static void recordTables(unsigned (*variable)(const char* symbol, unsigned at))
{
    int i, row, k, cell;
    for (i = 0; i < (int)(sizeof(tables) / sizeof(tables[0])); ++i) {
        const Table* t = tables + i;
        const char* base = *(const char**)variable(t->symbol, t->at);
        for (row = 0; row < t->rows; ++row) {
            const char *p = base + row * t->size, *column = t->columns;
            while (column) {
                char kind, label[32], name[64];
                int count = 1, size, used = 0;
                sscanf(column, "%c%n", &kind, &used);
                column += used;
                if (*column != ' ') count = atoi(column);
                sscanf(strchr(column, ' ') + 1, "%31[^,]", label);
                column = strchr(column, ',');
                if (column) ++column;
                size = kind == 'b' ? 1 : kind == 'h' ? 2 : 4;
                p = base + (p - base + size - 1) / size * size;
                for (k = 0; k < count; ++k, p += size) {
                    sprintf(name, count > 1 ? "%s.%d.%s.%d" : "%s.%d.%s", t->name, row, label, k);
                    if (kind == 's') record("table\t%s\t%s", name, tableText(*(const char**)p));
                    else if (kind == 'f') record("table\t%s\t%g", name, *(const float*)p);
                    else record(kind == 'x' ? "table\t%s\t%x" : "table\t%s\t%d", name,
                                kind == 'b' ? *(const signed char*)p : kind == 'h' ? *(const short*)p : *(const int*)p);
                }
            }
        }
    }
    for (i = 0; i < (int)(sizeof(tableTexts) / sizeof(tableTexts[0])); ++i) {
        const char* text = *(const char**)variable(tableTexts[i].symbol, tableTexts[i].at);
        int length = (int)strcspn(tableTexts[i].symbol + 1, "@");
        const char** line;
        if (!text) continue;        /* only campaigns load it */
        line = *(const char***)(text + 0x20);
        for (row = 0; line + row < *(const char***)(text + 0x24); ++row) {
            const char** cells;
            if (tableTexts[i].kind == LINES) {
                record("table\ttext.%.*s.%d\t%s", length, tableTexts[i].symbol + 1, row, tableText(line[row]));
                continue;
            }
            cells = *(const char***)(line[row] + 4);
            for (cell = 0; cells + cell < *(const char***)(line[row] + 8); ++cell)
                record("table\ttext.%.*s.%d.%d\t%s", length, tableTexts[i].symbol + 1, row, cell,
                       tableText(cells[cell]));
        }
    }
}
