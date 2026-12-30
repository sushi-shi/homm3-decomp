#ifndef HOMM3_ERA_GENERATION_SETTINGS_H
#define HOMM3_ERA_GENERATION_SETTINGS_H
#include "rmg.h"

#include <string>
#include <vector>

class button;
namespace Era {

// The pages of the window "Generation Settings".
enum GenerationPage {
    NoPage = -1,
    PlacePage, LearningPage, IncomePage, BankPage, DwellingPage, PrisonPage, WogPage, TreasurePage,
    BoxPage,
    GenerationPages
};
void updateBoxCategory(button& category, bool expanded);
// Resolve a raw generation rule after its variants have inherited the type defaults.
void generationRule(TRmgKindRule& rule);

// What a Pandora's Box holds, in the order of its page.
enum BoxContent { GoldBox, ExperienceBox, SpellBox, CreatureBox, BoxContents };
// A box of spells packs the first and last level and the schools into its variant.
enum { LeastLevelShift = 8, MostLevelShift = 4, LevelMask = 15 };
BoxContent boxContent(int variant);

// One kind of treasure: what the game and the mods say about it, and what the player chose.
struct GenerationEntry {
    TRmgKind kind;
    int subtype;
    int number;             // its place among the kinds of its type
    int page;
    int typeLimit;          // the most objects of its type on a map
    std::vector<TObjectType> pictures;
    TRmgKindRule standard;
    TRmgKindRule chosen;

    explicit GenerationEntry(const TRmgTreasure& treasure);
    // The popup names the object. Its row can also list the contents.
    std::string objectName() const;
    std::string name() const;
    // Of the file with the settings.
    std::string section() const;
    // The nearest rule that the generator can follow.
    TRmgKindRule limited(const TRmgKindRule& rule) const;
    TRmgKindRule random() const;
    // Of the settings window, NoPage for a kind it does not show.
    static int pageOf(int type, int subtype);
};

class GenerationSettings {
public:
    std::vector<GenerationEntry> entries;
    int page;               // the one that was open last
    // Each map gets settings of its own. Only the dice of the HD mod switch it on.
    bool alwaysRandom;

    // The settings of this profile, read when somebody asks for the first time.
    static GenerationSettings& get();
    static void release();
    bool editable(int index) const
    {
        return unsigned(index) < GenerationPages && m_editable[index];
    }
    void read();
    // An older preset may point to a page that no longer accepts changes.
    int openingPage() const;
    // False: the file cannot be written.
    bool save() const;
    bool savePage() const;
    void apply(TRmgExtension& extension) const;

private:
    static GenerationSettings& cached();
    std::bitset<GenerationPages> m_editable;
    GenerationSettings();
    void populate();
};

// The settings dialog and the generator share the same object catalogue.
bool readGeneration(TRmgExtension& extension);
}
#endif
