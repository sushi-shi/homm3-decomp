#include "text.h"
#include "va.h"
#include "includes.h"

#include <algorithm>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "seerhut.h"

#include "advmgr.h"
#include "ai_player.h"
#include "creaturetype.h"
#include "game.h"
#include "hero.h"
#include "herospec.h"
#include "kb.h"
#include "quest.h"
#include "map_io.h"
#include "resourcemanager.h"
#include "seerhuttext.h"
#include "terrain.h"
#include "textresource.h"
#include "winmgr.h"

void AI_join_decision(hero* current_hero, TCreatureType creature, short amount);
void do_monster_join_dialog(hero* currentHero, TCreatureType creature,
                            int amount);

// DC dialog ownership changed with the quest representation. In the old
// TSeerHut (dc0x12d238..0x12d4dc), one artifact and text-row byte drive
// progress/proposal, acceptance/refusal and immediate-reward prompts.
// Complete doSeerEvent0x573670 loads the quest pointer and invokes its
// virtual slots 5/4 for proposal/progress. The artifact quest owns its vector
// of requirements and generated/custom text in0x56f8a0/0x56fbc0. The hut
// marks visits before checking satisfaction, then uses one completion offer;
// declining it returns, without the old separate refusal/acceptance dialogs.
// Thus DoAlreadyHaveProposalDialog and the two acknowledgement helpers
// belong to the retired single-artifact interaction, not missing wrappers.
//
// DC SaveSeerList0x12d7e8/LoadSeerList0x12d854 are static methods that
// always select gpGame's seer pool and check each old record result. Complete
// NewfullMap::save0x4fdf40/load0x4fdbc0 operate on this map's +0x60 pool.
// Both retain the two-byte count; load passes saveVersion and registers each
// new polymorphic quest in this map's +0xb0 object-data pool. Those receiver
// and ownership changes supersede the old global static list interfaces.

// --- retail's virtual quest family ------------------------------------
// The Dreamcast port has no counterpart for any of these: its TSeerHut
// carries the quest inline and switches on a type word. Retail's ten quest
// classes each own a 15-slot vtable, and the slots reconstructed below are
// the ones whose bodies are self-identifying.

// Slot 2 is the "does this hero satisfy the quest" predicate, and the
// bodies here name their own classes: the experience quest compares the
// short at hero+0x55 (hero::level), the be-hero quest the dword at hero+0x1a
// (hero::id), and the belong-to-player quest the signed byte at hero+0x22
// (hero::owner) - three different widths at three fields hero.h already
// names, each matching its class. Slot 8 is the type discriminator, a bare
// constant; all ten leaf bodies read 1..9 in vtable address order, which is
// the h3m quest-type enumeration (see quest.h).

// Slots 11 and 12 are the two deserializers, and they come as a family: each
// leaf reads its own payload through TAbstractFile slot 1 and then chains to
// the base body (0x56cd00 / 0x56ce50). The two differ by encoding width at
// every class that has both - be-hero reads a short in slot 11 and a byte in
// slot 12, the experience quest a short and a dword - which is what fixes
// slot 11 as the savegame reader (it also carries the format version) and
// slot 12 as the h3m reader.

// Retail-only rows: no Dreamcast roster entry corresponds to any of them.

// The AI's resource valuation, 0x526cc0: player index in ecx, a seven-entry
// cost vector in edx, summed against the per-player multiplier table the
// same 0x168-byte player stride reaches. Declared here rather than pulled in
// from a header - seerhut.cpp is its only consumer in this tree.
int AI_resource_cost(long player, const int* costs);

type_quest* createQuest(int questType, bool seerHut);

std::string format_string(const char* format, ...);

// The seven localized resource names come from the ai_player.h declaration.
// src/Game/text.cpp owns DATA(0x006a5e64) and the spare eighth pointer.

// cDirections holds the nine compass phrases describing a quest monster's
// map region, in clockwise order: north, north-east, east, south-east,
// south, south-west, west, north-west, then centre.

// Retail's object opens with this helper (0x56c960), right behind its
// terrain masks (moved from seerhuttext.cpp).
// Two `+=` statements in an if/else; the return is the ordinary copy
// construction of the accumulator.
VA(0x0056c960, 0x216)
MAC_ADDRESS(0x163f0c, 0xe8)
OD_ADDRESS(0x65ce30, 0xe1)
std::string joinTextList(const std::vector<std::string>& items)
{
    int i;
    std::string result;

    for (i = 0; i < items.size(); ++i) {
        if (i > 0) {
            if (i == items.size() - 1)
                result += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                result += DATA_COMPGEN(0x0066032c, seerHutListSeparator, ", ");
        }
        result += items[i];
    }

    return result;
}

VA_COMPGEN(0x0056cbe0, 0x21, SCALAR_DELETING_DTOR, type_quest)

VA(0x0056cb80, 0x5F)
MAC_ADDRESS(0x163ff4, 0x98)  // sole callee of all nine factory arms
OD_ADDRESS(0x65cf50, 0xa5)
type_quest::type_quest(bool seerHut)
{
    m_seerHut = seerHut;
    m_textVariant = rand() % 3;
    m_limit = -1;
}

// The common virtual base destructor. Its three std::string members unwind
// in reverse order.
VA(0x0056cc10, 0xA0)
MAC_ADDRESS(0x16408c, 0x78)
OD_ADDRESS(0x65d070, 0x6e)
type_quest::~type_quest()
{
}

// The base bodies of slots 1, 3, 9 and 10 are out-of-line definitions in
// SoD 3.1's /Od order (getAIPaymentValue between the destructor and
// hasExpired, the other three behind it), which Mac's object keeps too:
// `li r3,0; blr` at 0x164104 and three `blr` at 0x16416c. /OPT:ICF folds
// each with other out-of-line empty bodies and never with an inline one
// (LINK compares the COMDAT selection): retail's references land on
// inputManager::Main's `xor eax,eax; ret 4` (0x4ec560) for slot 1,
// t_start_bonus::setTown's `ret 4` (0x485d80, not the inline imbue's
// 0x454270) for slot 3 and textWidget::zBufferDraw's `ret 8` (0x5bc7e0,
// not the inline _Destroy's 0x404140) for slots 9 and 10. Docs:
// link-layout.md, "Fold survivors as a link step".
MAC_ADDRESS(0x164104, 0x8)
int type_quest::getAIPaymentValue(int player)
{
    return 0;
}

VA(0x0056ccb0, 0x44)
MAC_ADDRESS(0x16410c, 0x60)
OD_ADDRESS(0x65d120, 0x39)
bool type_quest::hasExpired() const
{
    if (m_limit < 0)
        return false;
    return m_limit < gpGame->get_current_turn();
}

// Slot 11's base body is the savegame counterpart of LoadFromMap: flag,
// text-table row, deadline, then the same three length-prefixed strings.
// Both bodies belong to Complete's replacement quest hierarchy; no Dreamcast
// type_quest procedure supplies a source dossier.

// Retail's EH states are 0 / -1 / 1 / -1 / 2: each returned string dies
// before the next read. The first two temporaries share [ebp-0x1c] and the
// third uses [ebp-0x2c]. Binding all three by const reference at function
// scope raises MAX to 49.7043% / 41.9271%, but keeps three objects alive
// together and contradicts those cleanups. Those peaks remain history; the
// expression lifetimes restore the two-slot layout and cleanup ordering.

MAC_ADDRESS(0x16416c, 0x4)
void type_quest::takePayment(hero* currentHero)
{
}

MAC_ADDRESS(0x164170, 0x4)
void type_quest::notifyHeroDefeated(int heroId, int player)
{
}

MAC_ADDRESS(0x164174, 0x4)
void type_quest::notifyMonsterDefeated(TQuestPosition where, int player)
{
}

// Retail calls the FIRST temporary's _Tidy and expands the other two, while
// retaining all three string assign calls. Those are the decisions of the
// /Od SoD 3.1 bodies (0x65d1d0, 0x65d360) once readLengthPrefixedString is
// the inline header function it is (map_io.h): C2 budget-tests and charges its
// body at each of the three reads and still emits the call, and the charges
// leave exactly retail's split. The closing release check that had stood in
// for them (two free accessor sites, flagged 2026-12-05) is gone; the
// customcampaign and game readers it had kept apart are exact in their SoD
// forms with the same header body.
VA(0x0056cd00, 0x14F)
MAC_ADDRESS(0x164178, 0x134)  // anchor-vtable 0x64174c slot 11 + the chain from all eight leaf Loads, retail-only
OD_ADDRESS(0x65d1d0, 0x137)
void type_quest::load(TAbstractFile* file, int version)
{
    m_seerHut = readValue<unsigned char>(file);
    m_textVariant = readValue<unsigned char>(file);
    m_limit = readLittleEndianValue<int>(file);
    m_proposalText = readLengthPrefixedString(file);
    m_progressText = readLengthPrefixedString(file);
    m_completionText = readLengthPrefixedString(file);
}

// Slot 12's base body: the h3m form. Same three strings, but only the
// deadline ahead of them - the selector and the table row are savegame-only,
// which is the split quest.h records between the two loaders.
// The current expression lifetimes match retail's 0x20 frame and EH states
// 0/-1/1/-1/2; the first two results reuse one slot and the third uses a
// second. See Load above for the inline boundaries and the preserved
// 41.9271% peak from the rejected longer-lived form.
// C2 measures cb=147, budget=1000 and six root candidates. The first _Tidy
// gets 200 units for its 152-unit body; the final three-argument assign gets
// 348 for its 307-unit body. Both expand, contrary to these retail sites.
// Making the existing ReadLengthPrefixedString definition visible is byte-
// and trace-neutral: C1 does not admit that body as an inline candidate.
// A value-returning forwarding reader retains an extra wrapper call and
// still expands the final assign (23.1563%). A read-into-string-reference
// helper and a shared three-string reader remain out of line, contrary to
// retail's expanded read/assign/cleanup sequence. Neither is retained.
// Individual proposal/progress/completion const-reference scopes preserve
// cleanup order but score 8.6146/9.2396/9.6667%, below the 10.50% expression
// body. A shared assignment helper taking const string& reproduces that
// expression body byte for byte; taking string by value remains called and
// removes the caller's EH sequence (33.5625%, 112 bytes versus retail 286).
// Directly reading the deadline member loses the incoming-slot scratch and
// scores 2.6771%. None supplies the missing inline boundaries.
// /Ob1 is byte-identical to the configured /Ob2 body. /Os retains all
// three _Tidy calls and uses __EH_prolog (30.4375%); retail retains only
// the first cleanup and emits its prologue inline. Neither policy explains it.
// 2026-10-08 trace: retail's split needs the first destructor's _Tidy budget
// below 152 (1000/7: at least two more root candidates after it, or 240
// units spent before it), the second at or above 152, and the final assign
// below 307. Three extra root sites costing 79..196 each, one per reader
// call, satisfy all four; no candidate source for them is known.
// Replay (2026-10-08): two free (<= 40) root candidates after the third
// operator= give exactly retail's split, as does one inside the third
// statement plus one anywhere after the first destructor. One alone, or any
// placed before the first destructor, does not. The body is below the
// 1000-unit floor, so caller cost (braces, locals) cannot substitute.
// 2026-12-04: the "three sites of 79..196, one per reader call" are the
// reader calls themselves if readLengthPrefixedString's body is saved in
// this unit: C2 budget-tests and charges a saved string-returning body and
// still emits the call (as it does for getTimeLimitText). Its body costs
// 193 (182 with a conditional expression; both byte-exact), inside the
// window. Defined `inline` in hero.h, load and loadFromMap are both exact
// and Mac stays exact. Not adopted: an ordinary function is saved only
// below 175 and only in its own unit, so this needs a header `inline`, and
// with the body visible everywhere its other callers move: SCampaign::load
// 99.02 -> 90.77 (its tail tolerates a charge of at most 40),
// game::readMapHeroSetups 100 -> 92.49 (at most 154), NewSMapHeader::Read
// 100 -> 94.46 (one more site divides its bitset copy's budget),
// ScenarioStruct::read 95.83 -> 52.84, against CampaignHeaderStruct::load
// 88.80 -> 93.15 and readMapPlayerSlot 96.59 -> 97.93 (whose call
// differences close completely at a cost of 60..158 and 41..177). All 19
// Mac sites call the one shared reader, and Windows passes it the result in
// ECX and the file in EDX (a free or static function, not a file member).
// 2026-12-11: adopted. Those callers were fitted to the uncharged reader;
// in their /Od SoD 3.1 forms all of them are exact with the inline header
// body (SoD form, 177 tuples), and the closing release checks are removed.
VA(0x0056ce50, 0x11E)
MAC_ADDRESS(0x1642ac, 0xe0)  // anchor-vtable 0x64174c slot 12 + the chain from all eight leaf LoadFromMaps, retail-only
OD_ADDRESS(0x65d360, 0x103)
void type_quest::loadFromMap(TAbstractFile* file)
{
    m_limit = readLittleEndianValue<int>(file);
    m_proposalText = readLengthPrefixedString(file);
    m_progressText = readLengthPrefixedString(file);
    m_completionText = readLengthPrefixedString(file);
}

// Mac retains this base writer; all nine derived quest writers call it after
// their own payload, including the folded be-hero save.
// The deadline is written through the by-value little-endian writer: retail
// stages it in the dead file argument home ([ebp+8] at 0x56cfa6), the slot an
// inlined writer's parameter takes and a function-scope local cannot (a named
// `int deadline` gets [ebp-8] and a 0x8 frame, 99.22%, and moves the eight
// derived writers that expand this body). Mac 0x1643f4..0x1643fc encodes the
// member straight into its output slot with stwbrx.
VA(0x0056cf70, 0xCD)
MAC_ADDRESS(0x16438c, 0x180)  // MAC_ABSTRACTION_FROM(tokens1:f18948c66898,25.7812): the staged deadline local is the canonical by-value little-endian writer (Windows 99.22% -> 100%); CodeWarrior homes the expanded helper's parameter in another slot (20.39% -> 17.79% measured on this tree).
void type_quest::save(TAbstractFile* file)
{
    writeValue<unsigned char>(file, m_seerHut);
    writeValue<unsigned char>(file, static_cast<unsigned char>(m_textVariant));
    writeLittleEndianCopy<int>(file, m_limit);
    writeText(file, m_proposalText);
    writeText(file, m_progressText);
    writeText(file, m_completionText);
}

// The base dialog getters append this deadline suffix. Retail reads the
// row-wide time-limit column (51), without questType's per-kind offset.
// This Complete-only caller has no Dreamcast source record; the text is
// constructed from the separator directly.
VA(0x0056d040, 0x1F7)
MAC_ADDRESS(0x16450c, 0x108)  // anchor-caller(both base dialog getters) + the row-column-51 read, retail-only
std::string type_quest::getTimeLimitText()
{
    int days = gpGame->get_current_turn();
    std::string text(DATA_COMPGEN(0x00660330, questTimeLimitSeparator, " "));
    days = m_limit - days;
    text += format_string(getTextColumn()->m_timeLimitFormat.c_str(), days);
    return text;
}

VA(0x0056d240, 0xCA)
MAC_ADDRESS(0x164614, 0x78)
OD_ADDRESS(0x65d680, 0xac)
std::string type_quest::getProgressDialogText()
{
    if (m_limit < 0)
        return m_progressText;
    return m_progressText + getTimeLimitText();
}

VA(0x0056d310, 0xCA)
MAC_ADDRESS(0x1646f4, 0x78)
OD_ADDRESS(0x65d760, 0xac)
std::string type_quest::getProposalDialogText()
{
    if (m_limit < 0)
        return m_proposalText;
    return m_proposalText + getTimeLimitText();
}

MAC_ADDRESS(0x16476c, 0x40)
type_experience_quest::type_experience_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_requiredLevel = 0;
}

VA(0x0056d3e0, 0x2A)
MAC_ADDRESS(0x1647ac, 0x34)
OD_ADDRESS(0x65d910, 0x3f)
std::string type_experience_quest::getRequirementText()
{
    return format_string(DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                         m_requiredLevel);
}

// All nine description getters use the fourth string in the selected quest
// text group directly (m_descriptionFormat).
VA(0x0056d410, 0x72)
MAC_ADDRESS(0x1647e0, 0x9c)
OD_ADDRESS(0x65d960, 0x4d)
std::string type_experience_quest::getQuestDescription()
{
    return format_string(questTexts().m_descriptionFormat.c_str(),
                         m_requiredLevel);
}

// All nine quest types define slot 8 after the description. Mac and the
// unoptimized SoD build retain that order. On Windows the constants 1,
// 2, 5, 6 and 7 share code with event_record.cpp's out-of-line get_type
// methods. Defining any of them in the class separates the two groups.
MAC_ADDRESS(0x16487c, 0x8)
int type_experience_quest::questType()
{
    return eQuestAchieveExperienceLevel;
}

VA(0x0056d490, 0x1A)
MAC_ADDRESS(0x164884, 0x1c)
OD_ADDRESS(0x65d9e0, 0x27)
bool type_experience_quest::isSatisfied(hero* currentHero)
{
    return currentHero->Level >= m_requiredLevel;
}

VA(0x0056d4b0, 0x9F)
MAC_ADDRESS(0x1648a0, 0x80)
OD_ADDRESS(0x65da10, 0x8b)
void type_experience_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, RES_EXPERIENCE,
                 m_requiredLevel, -1, 0, -1, 0, -1, 0);
}

VA(0x0056d550, 0x9B)
MAC_ADDRESS(0x164920, 0x80)
OD_ADDRESS(0x65dac0, 0x89)
void type_experience_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, RES_EXPERIENCE,
                 m_requiredLevel, -1, 0, -1, 0, -1, 0);
}

VA(0x0056d5f0, 0x35)
MAC_ADDRESS(0x1649a0, 0x7c)
OD_ADDRESS(0x65db70, 0x3c)
void type_experience_quest::load(TAbstractFile* file, int version)
{
    m_requiredLevel = readLittleEndianValue<unsigned short>(file);
    type_quest::load(file, version);
}

// SoD 3.1 (0x65dbc0) and Mac both place this between load and save.
// Complete keeps the identical reader in the monster quest.
VA(0x0056edf0, 0x2B)
MAC_ADDRESS(0x164a1c, 0x68)
void type_experience_quest::loadFromMap(TAbstractFile* file)
{
    m_requiredLevel = readLittleEndianValue<unsigned int>(file);
    type_quest::loadFromMap(file);
}

VA(0x0056d630, 0xE1)
MAC_ADDRESS(0x164a84, 0x68)
void type_experience_quest::save(TAbstractFile* file)
{
    writeValue<unsigned short>(file, m_requiredLevel);
    type_quest::save(file);
}

VA(0x0056d720, 0x23E)
MAC_ADDRESS(0x164aec, 0x14c)
OD_ADDRESS(0x65dc50, 0x151)
void type_experience_quest::setDefaultText()
{
    const TSeerHutQuestText& texts = questTexts();
    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              m_requiredLevel);
    if (m_progressText.length() == 0)
        m_progressText = format_string(texts.m_progressFormat.c_str(),
                              m_requiredLevel);
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              m_requiredLevel);
}

MAC_ADDRESS(0x164c38, 0x4c)
type_skill_quest::type_skill_quest(bool seerHut)
    : type_quest(seerHut)
{
    memset(m_requiredSkills, 0, sizeof(m_requiredSkills));
}

VA(0x0056d960, 0x22)
MAC_ADDRESS(0x164c84, 0x30)
OD_ADDRESS(0x65ded0, 0x3b)
std::string type_skill_quest::getRequirementText()
{
    return skillRequirementText(m_requiredSkills);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x16b58c, 0x60, IMPLICIT_DTOR, type_skill_quest)

VA(0x0056d990, 0xD3)
MAC_ADDRESS(0x164cb4, 0xb8)
OD_ADDRESS(0x65df20, 0x9e)
std::string type_skill_quest::getQuestDescription()
{
    return format_string(questTexts().m_descriptionFormat.c_str(),
                         skillRequirementText(m_requiredSkills).c_str());
}

MAC_ADDRESS(0x164d6c, 0x8)
int type_skill_quest::questType()
{
    return eQuestAchievePrimarySkillLevel;
}

// E:\gamedcs\seerhut.cpp
VA(0x0056da70, 0x60)
MAC_ADDRESS(0x164d74, 0xd0)  // anchor-vtable 0x6417c4 slot 2, retail-only
bool type_skill_quest::isSatisfied(hero* currentHero)
{
    for (int i = 0; i < kNumPrimarySkills; ++i) {
        if (currentHero->GetPrimarySkill(i) < m_requiredSkills[i])
            return false;
    }
    return true;
}

// Mac Complete retains this common skill-picture dialog at code0:0x164e44
// (three callers), taking text and four signed skill values after `this`.
// Windows Complete expands it in slot 5; preserve one ordinary source body.
// The picture descriptor lives for the whole body, as in the artifact
// helper: slot 4's retail frame (sub esp, 0x64) keeps the extra four bytes
// only this function-scope declaration produces (see slot 4's note).
MAC_ADDRESS(0x164e44, 0xc0)
void type_skill_quest::showSkillRequirementsDialog(
    const char* text, const signed char* skills)
{
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    for (int i = 0; i < kNumPrimarySkills; ++i) {
        if (skills[i] > 0) {
            resource.resource = 0x1f + i;
            resource.qualifier = 0x10000
                | static_cast<unsigned short>(skills[i]);
            dialogResources.push_back(resource);
        }
    }
    extended_dialog(text, dialogResources, -1, -1, 0);
}

// Slot 4 reports only the primary-skill requirements the visiting hero still
// lacks. A custom progress line takes the direct path; otherwise retail
// formats the missing-skill list into the table's progress column and appends
// the common deadline suffix before showing the same pictures.
// This Complete class has no Dreamcast counterpart; Mac 0x164f04 is the
// native reference and this body reproduces it byte for byte:
// - The comparison reads GetPrimarySkill(i) directly. A named `int have`
//   costs CodeWarrior a four-byte slot among the inlined callees' locals
//   (frame 0xa0 with `missing` at 0x94 instead of 0x90; 99.32%).
// - The default template is the group's second string, read through
//   questTexts() as the description getters read the fourth. A column
//   accessor with a switch costs CodeWarrior sixteen more frame bytes
//   (95.61%) and VC6 82 budget units.
// - Mac 0x164f28..0x164ff4 stores either the required byte or zero in
//   separate arms.
// Windows: retail calls the vector allocator constructor in both expanded
// copies of showSkillRequirementsDialog (0x56db88, 0x56dc08) and all four
// string _Tidy bodies. Those calls need skillRequirementText to be an inline
// candidate: saved by C1 (cost below 175), it is budget-tested and charged
// at 0x56dc13 although its string return keeps the call, and it counts
// among the sites that divide the first copy's budget. With that helper at
// 176 (never saved) this body measured 74.87%; with it saved, 100%, the
// helper's function-scope descriptor giving retail's 0x64 frame.
// Rejected spellings, all flat or lower before that fact was known: empty(),
// trailing or early return, named first-arm text, text.append(), direct-init
// locals, a textPointer local, size()/!= 0/bool guards, swapped arms
// (43.23%), a ternary loop (84.58%), the call in the condition, reversed
// comparison, aggregate descriptor init, reordered qualifier operands, and
// insert(end(), resource) (94.95%; Mac retains push_back).
VA(0x0056dad0, 0x28C)
MAC_ADDRESS(0x164f04, 0x250)  // anchor-vtable 0x6417c4 slot 4 + exact HD structural twin
void type_skill_quest::doProgressDialog(hero* currentHero)
{
    int i;
    signed char missing[kNumPrimarySkills];
    for (i = 0; i < kNumPrimarySkills; ++i) {
        if (m_requiredSkills[i] > currentHero->GetPrimarySkill(i))
            missing[i] = m_requiredSkills[i];
        else
            missing[i] = 0;
    }

    if (m_progressText.length() > 0) {
        // Windows consumes the returned string directly; Mac 0x165014..0x165028
        // keeps that same temporary alive through the dialog, without a copy.
        showSkillRequirementsDialog(getProgressDialogText().c_str(), missing);
    } else {
        std::string requirement = skillRequirementText(missing);
        std::string text = format_string(
            questTexts().m_progressFormat.c_str(), requirement.c_str());
        text += getTimeLimitText();
        showSkillRequirementsDialog(text.c_str(), missing);
    }
}

// Slot 5 presents one primary-skill picture for every positive requirement.
// The picture class advances from 0x1f with the skill index, while the
// qualifier packs the displayed value below a high-word one.
// Mac calls the shared skill-picture helper with the progress string as a
// temporary; this Complete quest has no Dreamcast counterpart.
// E:\gamedcs\seerhut.cpp
VA(0x0056dd60, 0xF5)
MAC_ADDRESS(0x165154, 0x54)  // anchor-vtable 0x6417c4 slot 5 + dialog picture rows, retail-only
void type_skill_quest::doProposalDialog()
{
    showSkillRequirementsDialog(
        getProposalDialogText().c_str(), m_requiredSkills);
}

VA(0x0056de60, 0x29)
MAC_ADDRESS(0x1651a8, 0x6c)
OD_ADDRESS(0x65e3f0, 0x39)
void type_skill_quest::load(TAbstractFile* file, int version)
{
    file->read(m_requiredSkills, sizeof(m_requiredSkills));
    type_quest::load(file, version);
}

VA(0x0056de90, 0x25)
MAC_ADDRESS(0x165214, 0x5c)
OD_ADDRESS(0x65e440, 0x35)
void type_skill_quest::loadFromMap(TAbstractFile* file)
{
    file->read(m_requiredSkills, sizeof(m_requiredSkills));
    type_quest::loadFromMap(file);
}

VA(0x0056dec0, 0xD7)
MAC_ADDRESS(0x165270, 0x5c)
OD_ADDRESS(0x65e490, 0x35)
void type_skill_quest::save(TAbstractFile* file)
{
    file->write(m_requiredSkills, sizeof(m_requiredSkills));

    type_quest::save(file);
}

// The single push_back is the unbraced body of its test. The braces cost two
// IL tuples and nothing else: with them this body measures 176, one over
// C1's limit for saving an ordinary function's body (cost below 175), and
// without them 174. Its own bytes are the same either way; its two callers
// below decide. Retail's setDefaultText (0x56e0d0) and doProgressDialog
// (0x56dad0) both need each call of this function budget-tested and charged
// (see their notes), which C2 does only for a saved body. This brace state
// is decided by those callers' retail decisions, not by a native scope
// record: the class is Complete-only (no Dreamcast scopes) and Mac's exact
// body is brace-blind. The loop's own braces are not decided by either
// caller (172 is exact too).
VA(0x0056dfa0, 0x124)
MAC_ADDRESS(0x1652cc, 0xc4)
OD_ADDRESS(0x65e4e0, 0xe9)
std::string type_skill_quest::skillRequirementText(
    const signed char (&skills)[4])
{
    int i;
    std::vector<std::string> requirements;
    for (i = 0; i < kNumPrimarySkills; ++i) {
        if (skills[i] > 0)
            requirements.push_back(format_string(
                DATA_COMPGEN(0x00683220, skillRequirementFormat, "%s %i"),
                gStatNames[i], m_requiredSkills[i]));
    }
    return joinTextList(requirements);
}

// The requirement list is built once and both assignments are plain
// operator= statements, as in the other quests. Retail keeps both
// assign(str, pos, n) calls and the first temporary's _Tidy, and expands
// the last two cleanups. The floor budget of 1000 less getTextColumn's 51
// leaves 949 / 3 = 316 >= 307 at the second assignment, so that assign
// expands (49.31%) unless 41..645 units are charged before it. The charge is
// skillRequirementText itself: a saved body (cost 174, see above) is
// budget-tested and charged at its call although the call stays. Mac
// 0x165390 retains the same 11 calls as this source.
// Rejected before that was known: a reference or row local inside
// questTexts (a shared edit: three exact functions fell), a second
// file-local copy of questTexts (a lever, removed), a qualified call through
// getRequirementText (96.81%, leaves the wrapper out of line and Mac falls
// to 48.46%), symmetric assign(...) calls and empty() guards (flat).
VA(0x0056e0d0, 0x169)
MAC_ADDRESS(0x165390, 0x144)  // anchor-vtable 0x6417c4 slot 14 + the shared text-table shape, retail-only
OD_ADDRESS(0x65e610, 0x116)
void type_skill_quest::setDefaultText()
{
    const TSeerHutQuestText& texts = questTexts();
    std::string requirement = skillRequirementText(m_requiredSkills);

    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                                     requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                                       requirement.c_str());
}

MAC_ADDRESS(0x1654d4, 0x4c)
type_defeat_hero_quest::type_defeat_hero_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_mapHero = 0;
    m_targetHero = -1;
    m_satisfiedMask = 0;
}

VA(0x0056e240, 0xF2)
MAC_ADDRESS(0x165520, 0x54)
OD_ADDRESS(0x65e850, 0x49)
std::string type_defeat_hero_quest::getRequirementText()
{
    return gpGame->GetHero(m_targetHero)->name;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x16b52c, 0x60, IMPLICIT_DTOR, type_defeat_hero_quest)

VA(0x0056e340, 0x8B)
MAC_ADDRESS(0x165574, 0xc8)
OD_ADDRESS(0x65e8b0, 0x5c)
std::string type_defeat_hero_quest::getQuestDescription()
{
    return format_string(questTexts().m_descriptionFormat.c_str(),
                         gpGame->GetHero(m_targetHero)->name);
}

VA(0x0056e3d0, 0x06)
MAC_ADDRESS(0x16563c, 0x8)
int type_defeat_hero_quest::questType()
{
    return eQuestDefeatHero;
}

VA(0x0056e3e0, 0x29)
MAC_ADDRESS(0x165644, 0x38)
OD_ADDRESS(0x65e950, 0x42)
bool type_defeat_hero_quest::isSatisfied(hero* currentHero)
{
    if (currentHero->playerOwner < 0)
        return false;
    return (m_satisfiedMask & (1 << currentHero->playerOwner)) != 0;
}

VA(0x0056e410, 0x99)
MAC_ADDRESS(0x16567c, 0x74)
void type_defeat_hero_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

VA(0x0056e4b0, 0x95)
MAC_ADDRESS(0x1656f0, 0x74)
void type_defeat_hero_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

VA(0x0056e550, 0x26)
MAC_ADDRESS(0x165764, 0x30)
void type_defeat_hero_quest::notifyHeroDefeated(int heroId, int player)
{
    if (player < 0 || heroId != m_targetHero)
        return;
    m_satisfiedMask |= 1 << player;
}

VA(0x0056e580, 0x6E)
MAC_ADDRESS(0x165794, 0xc0)
OD_ADDRESS(0x65eb60, 0x6f)
void type_defeat_hero_quest::load(TAbstractFile* file, int version)
{
    m_targetHero = readValue<short>(file);
    if (version < 30 || (version > 30 && version < 36)) {
        m_satisfiedMask = 0;
    } else {
        m_satisfiedMask = readValue<unsigned char>(file);
    }
    type_quest::load(file, version);
}

// The retail slot shares one body with the experience and monster quests:
// each reads a four-byte payload into its first derived field.
MAC_ADDRESS(0x165854, 0x68)
void type_defeat_hero_quest::loadFromMap(TAbstractFile* file)
{
    m_mapHero = readLittleEndianValue<unsigned int>(file);
    type_quest::loadFromMap(file);
}

VA(0x0056e5f0, 0xF4)
MAC_ADDRESS(0x1658bc, 0x8c)
OD_ADDRESS(0x65ec30, 0x48)
void type_defeat_hero_quest::save(TAbstractFile* file)
{
    writeValue<short>(file, m_targetHero);
    writeValue<unsigned char>(file, static_cast<unsigned char>(m_satisfiedMask));

    type_quest::save(file);
}

VA(0x0056e6f0, 0x29E)
MAC_ADDRESS(0x165948, 0x1e4)
OD_ADDRESS(0x65ec90, 0x1bc)
void type_defeat_hero_quest::setDefaultText()
{
    const TSeerHutQuestText& texts = questTexts();
    hero* targetHero = NULL;
    m_targetHero = kNumHeroes;
    while (--m_targetHero > -1) {
        targetHero = gpGame->GetHero(m_targetHero);
        if (targetHero->m_mapIdentifier == m_mapHero)
            break;
    }
    if (m_targetHero != -1 && m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              targetHero->name);
    if (m_targetHero != -1 && m_progressText.length() == 0)
        m_progressText = format_string(texts.m_progressFormat.c_str(),
                              targetHero->name);
    if (m_targetHero != -1 && m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              targetHero->name);
}

MAC_ADDRESS(0x165b2c, 0x50)
type_monster_quest::type_monster_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_defeatedBy = -1;
    m_position.x = -1;
    m_creatureType = -1;
}

// Both quest text operations use the canonical GetArmyName with a plural
// count.
VA(0x0056ea30, 0xF9)
MAC_ADDRESS(0x165b7c, 0x54)
OD_ADDRESS(0x65eff0, 0x45)
std::string type_monster_quest::getRequirementText()
{
    return GetArmyName(m_creatureType, 2);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x16b4cc, 0x60, IMPLICIT_DTOR, type_monster_quest)

VA(0x0056eb30, 0x90)
MAC_ADDRESS(0x165bd0, 0xc8)
OD_ADDRESS(0x65f050, 0x58)
std::string type_monster_quest::getQuestDescription()
{
    return format_string(
        questTexts().m_descriptionFormat.c_str(),
        GetArmyName(m_creatureType, 2));
}

VA(0x0056ebc0, 0x06)
MAC_ADDRESS(0x165c98, 0x8)
int type_monster_quest::questType()
{
    return eQuestDefeatMonster;
}

VA(0x0056ebd0, 0x26)
MAC_ADDRESS(0x165ca0, 0x28)
OD_ADDRESS(0x65f0e0, 0x39)
bool type_monster_quest::isSatisfied(hero* currentHero)
{
    int owner = currentHero->playerOwner;

    if (owner < 0)
        return false;
    return owner == m_defeatedBy;
}

VA(0x0056ec00, 0x9F)
MAC_ADDRESS(0x165cc8, 0x80)
OD_ADDRESS(0x65f130, 0x8b)
void type_monster_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER,
                 m_creatureType, -1, 0, -1, 0, -1, 0);
}

VA(0x0056eca0, 0x9B)
MAC_ADDRESS(0x165d48, 0x80)
OD_ADDRESS(0x65f1e0, 0x89)
void type_monster_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER,
                 m_creatureType, -1, 0, -1, 0, -1, 0);
}

VA(0x0056ed40, 0x45)
MAC_ADDRESS(0x165dc8, 0xb0)
void type_monster_quest::notifyMonsterDefeated(TQuestPosition where,
                                                int player)
{
    if (m_defeatedBy >= 0)
        return;
    if (where != m_position)
        return;
    m_defeatedBy = player;
}

VA(0x0056ed90, 0x51)
MAC_ADDRESS(0x165e78, 0xc0)
OD_ADDRESS(0x65f2f0, 0x63)
void type_monster_quest::load(TAbstractFile* file, int version)
{
    file->read(&m_position, sizeof(m_position));
    m_creatureType = readValue<short>(file);
    m_defeatedBy = readValue<signed char>(file);
    type_quest::load(file, version);
}

// The experience, defeat-hero and monster slots share this reader.
MAC_ADDRESS(0x165f38, 0x68)
void type_monster_quest::loadFromMap(TAbstractFile* file)
{
    m_mapMonster = readLittleEndianValue<unsigned int>(file);
    type_quest::loadFromMap(file);
}

VA(0x0056ee20, 0xFE)
MAC_ADDRESS(0x165fa0, 0xac)
OD_ADDRESS(0x65f3b0, 0x5c)
void type_monster_quest::save(TAbstractFile* file)
{
    file->write(&m_position, sizeof(m_position));
    writeValue<short>(file, m_creatureType);
    writeValue<char>(file, m_defeatedBy);

    type_quest::save(file);
}

// Slot 14 does more than the other default-text initializers because a map
// stores this quest's target as an editor object reference. Retail first
// resolves that reference through game::monsterIdentifiers, rejects the
// all-minus-one point, reads the creature type from the referenced map cell,
// and describes the point by map third (plus an underground suffix). Those
// two strings are the varargs for each of the three localized text columns.
// The packed-point lookup and guarded plural-name lookup are the existing
// game::get_cell and GetArmyName helpers. Every arm of the nine-direction
// if/else ladder is braced; the standalone guards stay unbraced. No
// Dreamcast body exists for this Complete code.
VA(0x0056ef20, 0x57C)
MAC_ADDRESS(0x16604c, 0x490)  // anchor-vtable 0x64183c slot 14 + quest-monster pool
void type_monster_quest::setDefaultText()
{
    m_position = gpGame->getMonsterLocationByIdentifier(m_mapMonster);
    if (m_position.x >= 0) {
        const TSeerHutQuestText& texts = questTexts();
        NewmapCell* cell = gpGame->get_cell(m_position);
        m_creatureType = cell->objectIndex;
        const char* monsterName = GetArmyName(m_creatureType, 2);

        std::string direction;
        if (m_position.x < MAP_WIDTH / 3) {
            if (m_position.y < MAP_HEIGHT / 3) {
                direction = cDirections[7];
            } else if (m_position.y > (2 * MAP_HEIGHT) / 3) {
                direction = cDirections[5];
            } else {
                direction = cDirections[6];
            }
        } else if (m_position.x > (2 * MAP_WIDTH) / 3) {
            if (m_position.y < MAP_HEIGHT / 3) {
                direction = cDirections[1];
            } else if (m_position.y > (2 * MAP_HEIGHT) / 3) {
                direction = cDirections[3];
            } else {
                direction = cDirections[2];
            }
        } else {
            if (m_position.y < MAP_HEIGHT / 3) {
                direction = cDirections[0];
            } else if (m_position.y > (2 * MAP_HEIGHT) / 3) {
                direction = cDirections[4];
            } else {
                direction = cDirections[8];
            }
        }

        if (m_position.z)
            direction += DATA_COMPGEN(0x00683228, questUndergroundSuffix,
                                      " underground");

        if (m_proposalText.length() == 0)
            m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                                         monsterName, direction.c_str());
        if (m_progressText.length() == 0)
            m_progressText = format_string(texts.m_progressFormat.c_str(),
                                         monsterName, direction.c_str());
        if (m_completionText.length() == 0)
            m_completionText = format_string(texts.m_completionFormat.c_str(),
                                           monsterName, direction.c_str());
    }
}

VA_COMPGEN(0x0056e990, 0xA0, IMPLICIT_DTOR, type_experience_quest)
MAC_COMPGEN_ADDRESS(0x16b5ec, 0x60, IMPLICIT_DTOR, type_experience_quest)

// Ahead of the class's deleting destructor and its other members, where
// the /Od SoD 3.1 game has it (0x65f8e0, behind the monster quest's
// setDefaultText): VC6 emits the vtable with this body (createQuest expands
// it; /OPT:REF drops the body), which puts the artifact quest's vtable
// behind the monster quest's in retail's .rdata (0x641878).
MAC_ADDRESS(0x1664dc, 0x5c)
type_artifact_quest::type_artifact_quest(bool seerHut)
    : type_quest(seerHut)
{
}

// The vector-owning artifact leaf has its own wrapper/body pair.
VA_COMPGEN(0x0056f4a0, 0x21, SCALAR_DELETING_DTOR, type_artifact_quest)

VA_COMPGEN(0x0056f4d0, 0xC2, IMPLICIT_DTOR, type_artifact_quest)
MAC_COMPGEN_ADDRESS(0x16b450, 0x7c, IMPLICIT_DTOR, type_artifact_quest)

VA(0x0056f5a0, 0x4C)
MAC_ADDRESS(0x166540, 0x78)
OD_ADDRESS(0x65fa30, 0x75)
int type_artifact_quest::getAIPaymentValue(int player)
{
    int total = 0;

    for (unsigned i = 0; i < m_artifacts.size(); ++i) {
        type_artifact wanted(m_artifacts[i]);

        total += AI_get_value_of_artifact(wanted, player);
    }
    return total;
}

// Behind getAIPaymentValue, as the /Od SoD 3.1 game has it (0x65fad0).
// Both legacy seer-hut readers capture the artifact argument before base/member
// construction. Retail 0x574610 and 0x574a90 keep the append, text-row
// override, disabled-artifact store, and direct SetDefaultText call inside the
// allocation-success arm. These support a shared single-artifact constructor.
// Mac 0x1665b8 takes artifact/textVariant in r4/r5 and supplies literal 1
// to the base constructor; both legacy reader call sites use this overload.
MAC_ADDRESS(0x1665b8, 0xb8)
type_artifact_quest::type_artifact_quest(TArtifact artifact, int textVariant)
    : type_quest(true)
{
    m_artifacts.push_back(artifact);
    m_textVariant = textVariant;
    gpGame->reservedArtifactInfo[artifact] = 1;
    setDefaultText();
}

VA(0x0056f5f0, 0x136)
MAC_ADDRESS(0x166670, 0xb4)
OD_ADDRESS(0x65fba0, 0xe0)
std::string type_artifact_quest::getRequirementText()
{
    std::vector<std::string> requirements;
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        requirements.push_back(akArtifactTraits[m_artifacts[i]].m_name);
    return joinTextList(requirements);
}

VA(0x0056f730, 0xCF)
MAC_ADDRESS(0x166724, 0xc0)
std::string type_artifact_quest::getQuestDescription()
{
    return format_string(questTexts().m_descriptionFormat.c_str(),
                         getRequirementText().c_str());
}

MAC_ADDRESS(0x1667e4, 0x8)
int type_artifact_quest::questType()
{
    return eQuestBringArtifacts;
}

VA(0x0056f800, 0x58)
MAC_ADDRESS(0x1667ec, 0x9c)
OD_ADDRESS(0x65fda0, 0x75)
bool type_artifact_quest::isSatisfied(hero* currentHero)
{
    if (m_artifacts.size() == 0)
        return false;
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        if (!currentHero->HasArtifact(m_artifacts[i]))
            return false;
    return true;
}

VA(0x0056f860, 0x37)
MAC_ADDRESS(0x166888, 0x74)
OD_ADDRESS(0x65fe40, 0x53)
void type_artifact_quest::takePayment(hero* currentHero)
{
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        currentHero->remove_artifact(m_artifacts[i]);
}

// Slot 4 filters the payload to missing artifacts and keeps both the id and
// name vectors alive across the text choice. Mac calls the same
// artifact-picture helper from both branches; it is inlined here, with
// push_back.
// E:\gamedcs\seerhut.cpp
VA(0x0056f8a0, 0x313)
MAC_ADDRESS(0x1668fc, 0x1e8)  // anchor-vtable 0x641878 slot 4 + artifact picture class, retail-only
void type_artifact_quest::doProgressDialog(hero* currentHero)
{
    std::vector<TArtifact> missingArtifacts;
    std::vector<std::string> requirements;
    const char* textPointer;
    unsigned i;
    for (i = 0; i < m_artifacts.size(); ++i) {
        if (!currentHero->HasArtifact(m_artifacts[i])) {
            missingArtifacts.push_back(m_artifacts[i]);
            requirements.push_back(akArtifactTraits[m_artifacts[i]].m_name);
        }
    }

    if (m_progressText.length() == 0) {
        const TSeerHutQuestText& texts = questTexts();
        std::string textFormat = texts.m_progressFormat;
        std::string text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
        textPointer = text.c_str();
        showArtifactRequirementsDialog(textPointer, missingArtifacts);
    } else {
        textPointer = m_progressText.c_str();
        showArtifactRequirementsDialog(textPointer, missingArtifacts);
    }
}

// Slot 5 calls that same helper with the full artifact payload; no
// Dreamcast counterpart exists. The picture kind is assigned inside its
// loop.
// E:\gamedcs\seerhut.cpp
VA(0x0056fbc0, 0xE6)
MAC_ADDRESS(0x166ae4, 0x54)  // anchor-vtable 0x641878 slot 5 + artifact picture class, retail-only
void type_artifact_quest::doProposalDialog()
{
    showArtifactRequirementsDialog(getProposalDialogText().c_str(), m_artifacts);
}

MAC_ADDRESS(0x166b38, 0xa4)
void type_artifact_quest::showArtifactRequirementsDialog(
    const char* text, const std::vector<TArtifact>& artifacts)
{
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    // Both retail loops assign the descriptor kind on each iteration.
    for (unsigned i = 0; i < artifacts.size(); ++i) {
        resource.resource = RES_ARTIFACT;
        resource.qualifier = artifacts[i];
        dialogResources.push_back(resource);
    }
    extended_dialog(text, dialogResources, -1, -1, 0);
}

VA(0x0056fcb0, 0x1EE)
MAC_ADDRESS(0x166bdc, 0xac)
OD_ADDRESS(0x660290, 0x76)
void type_artifact_quest::load(TAbstractFile* file, int version)
{
    TArtifact artifact;
    int count = readValue<unsigned char>(file);
    for (int i = 0; i < count; i++) {
        artifact = TArtifact(readValue<short>(file));
        m_artifacts.push_back(artifact);
    }
    type_quest::load(file, version);
}

VA(0x0056fea0, 0x1FA)
MAC_ADDRESS(0x166c88, 0xc0)
OD_ADDRESS(0x660330, 0x81)
void type_artifact_quest::loadFromMap(TAbstractFile* file)
{
    TArtifact artifact;
    int count = readValue<unsigned char>(file);
    for (int i = 0; i < count; i++) {
        artifact = TArtifact(readValue<short>(file));
        m_artifacts.push_back(artifact);
        gpGame->reservedArtifactInfo[artifact] = 1;
    }
    type_quest::loadFromMap(file);
}

VA(0x005700a0, 0x121)
MAC_ADDRESS(0x166d48, 0xac)
OD_ADDRESS(0x6603e0, 0x7c)
void type_artifact_quest::save(TAbstractFile* file)
{
    writeValue<unsigned char>(file, m_artifacts.size());
    for (unsigned int i = 0; i < m_artifacts.size(); i++)
        writeValue<short>(file, m_artifacts[i]);

    type_quest::save(file);
}

VA(0x005701d0, 0x199)
MAC_ADDRESS(0x166df4, 0x160)
OD_ADDRESS(0x660480, 0x143)
void type_artifact_quest::setDefaultText()
{
    const TSeerHutQuestText& texts = questTexts();
    std::string requirement;
    requirement = getRequirementText();

    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                                     requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                                       requirement.c_str());
}

// The two-vector creature leaf has the second distinct implicit
// wrapper/body pair in the family.
VA_COMPGEN(0x00570370, 0x21, SCALAR_DELETING_DTOR, type_creature_quest)

VA_COMPGEN(0x005703a0, 0xD7, IMPLICIT_DTOR, type_creature_quest)
MAC_COMPGEN_ADDRESS(0x16b3b8, 0x98, IMPLICIT_DTOR, type_creature_quest)

MAC_ADDRESS(0x166f54, 0x84)
type_creature_quest::type_creature_quest(bool seerHut)
    : type_quest(seerHut)
{
}

VA(0x00570480, 0x55)
MAC_ADDRESS(0x166fe0, 0x100)
OD_ADDRESS(0x660790, 0x7b)
int type_creature_quest::getAIPaymentValue(int player)
{
    int total = 0;

    for (unsigned i = 0; i < m_types.size(); ++i)
        total += akCreatureTypeTraits[m_types[i]].AI_value * m_counts[i];
    return total;
}

VA(0x005704e0, 0x1A7)
MAC_ADDRESS(0x1670e0, 0x12c)
OD_ADDRESS(0x660830, 0x140)
std::string type_creature_quest::getRequirementText()
{
    std::string requirement;
    std::vector<std::string> requirements;
    for (unsigned i = 0; i < m_types.size(); ++i) {
        requirement = format_string(
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
            m_counts[i], GetArmyName(m_types[i], m_counts[i]));
        requirements.push_back(requirement);
    }
    return joinTextList(requirements);
}

VA(0x00570690, 0xCF)
MAC_ADDRESS(0x16720c, 0xc0)
std::string type_creature_quest::getQuestDescription()
{
    return format_string(questTexts().m_descriptionFormat.c_str(),
                         getRequirementText().c_str());
}

MAC_ADDRESS(0x1672cc, 0x8)
int type_creature_quest::questType()
{
    return eQuestBringCreatures;
}

VA(0x00570760, 0x60)
MAC_ADDRESS(0x1672d4, 0xa4)
OD_ADDRESS(0x660aa0, 0x87)
bool type_creature_quest::isSatisfied(hero* currentHero)
{
    if (m_types.size() == 0)
        return false;
    for (unsigned i = 0; i < m_types.size(); ++i)
        if (currentHero->heroArmy.get_creature_total(m_types[i]) < m_counts[i])
            return false;
    return true;
}

VA(0x005707c0, 0xB3)
MAC_ADDRESS(0x167378, 0xc0)
OD_ADDRESS(0x660b50, 0x10b)
void type_creature_quest::takePayment(hero* currentHero)
{
    for (unsigned i = 0; i < m_types.size(); ++i) {
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            if (currentHero->heroArmy.armies[slot] != m_types[i])
                continue;
            if (currentHero->heroArmy.numTroops[slot] > m_counts[i]) {
                currentHero->heroArmy.numTroops[slot] -= m_counts[i];
                break;
            }
            m_counts[i] -= currentHero->heroArmy.numTroops[slot];
            currentHero->heroArmy.Dismiss(slot);
        }
    }
}

// Slot 4 lists only stacks for which the visitor's whole army is below the
// quest count. The display keeps the full required count (not the deficit),
// both in the localized text fragment and in the packed creature picture.
VA(0x00570880, 0x2F8)
MAC_ADDRESS(0x167438, 0x28c)
void type_creature_quest::doProgressDialog(hero* currentHero)
{
    std::string text;
    std::vector<std::string> requirements;
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;

    for (unsigned i = 0; i < m_types.size(); ++i) {
        if (currentHero->heroArmy.get_creature_total(m_types[i]) < m_counts[i]) {
            text = format_string(
                DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
                m_counts[i], GetArmyName(m_types[i], m_counts[i]));
            requirements.push_back(text);

            resource.resource = RES_MONSTER;
            resource.qualifier =
                static_cast<unsigned short>(m_types[i])
                | (static_cast<unsigned long>(
                       static_cast<unsigned short>(m_counts[i])) << 16);
            dialogResources.push_back(resource);
        }
    }

    if (m_progressText.length() == 0) {
        const TSeerHutQuestText& texts = questTexts();
        std::string textFormat = texts.m_progressFormat;
        text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
    } else {
        text = m_progressText;
    }
    extended_dialog(text.c_str(), dialogResources, -1, -1, 0);
}

// Slot 5 shows every requested creature stack. With no custom proposal text,
// retail appends the deadline suffix to the proposal template before filling
// in the joined stack list; otherwise it uses the base's dated proposal-text
// getter. Picture qualifiers use the same unsigned 16|16 packing as slot 4.
// The canonical questText proposal lookup; both vectors are destroyed before
// text without an extra scope. This Complete-only interface is inferred
// from retail.
// E:\gamedcs\seerhut.cpp
VA(0x00570b80, 0x2D5)
MAC_ADDRESS(0x1676c4, 0x2b8)  // anchor-vtable 0x6418b4 slot 5 + creature picture class, retail-only
OD_ADDRESS(0x661010, 0x2fc)
void type_creature_quest::doProposalDialog()
{
    std::string text;
    std::vector<std::string> requirements;
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;

    for (unsigned i = 0; i < m_types.size(); ++i) {
        text = format_string(
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
            m_counts[i], GetArmyName(m_types[i], m_counts[i]));
        requirements.push_back(text);

        resource.resource = RES_MONSTER;
        resource.qualifier =
            static_cast<unsigned short>(m_types[i])
            | (static_cast<unsigned long>(
                   static_cast<unsigned short>(m_counts[i])) << 16);
        dialogResources.push_back(resource);
    }

    if (m_proposalText.length() == 0) {
        std::string textFormat = questTexts().m_proposalFormat;
        if (m_limit >= 0)
            textFormat += getTimeLimitText();
        text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
    } else {
        text = getProposalDialogText();
    }
    extended_dialog(text.c_str(), dialogResources, -1, -1, 0);
}

VA(0x00570e60, 0x208)
MAC_ADDRESS(0x16797c, 0x138)
OD_ADDRESS(0x6613d0, 0x8c)
void type_creature_quest::load(TAbstractFile* file, int version)
{
    int i = readValue<unsigned char>(file);
    while (i--) {
        int amount;
        TCreatureType creature
            = TCreatureType(readLittleEndianValue<unsigned short>(file));
        amount = readLittleEndianValue<unsigned int>(file);
        m_counts.push_back(amount);
        m_types.push_back(creature);
    }
    type_quest::load(file, version);
}

VA(0x00571070, 0x20A)
MAC_ADDRESS(0x167ab4, 0x134)
OD_ADDRESS(0x661480, 0x8d)
void type_creature_quest::loadFromMap(TAbstractFile* file)
{
    int i = readValue<unsigned char>(file);
    while (i--) {
        int amount;
        TCreatureType creature
            = TCreatureType(readLittleEndianValue<unsigned short>(file));
        amount = readLittleEndianValue<unsigned short>(file);
        m_counts.push_back(amount);
        m_types.push_back(creature);
    }
    type_quest::loadFromMap(file);
}

// Complete-only: the Dreamcast procedure roster has no creature-quest save
// body. The count goes through the canonical by-value writeValue.
VA(0x00571280, 0x137)
MAC_ADDRESS(0x167be8, 0xe4)
OD_ADDRESS(0x661530, 0x9a)
void type_creature_quest::save(TAbstractFile* file)
{
    writeValue<unsigned char>(file, m_types.size());
    for (unsigned int i = 0; i < m_types.size(); i++) {
        writeValue<unsigned short>(file, m_types[i]);
        writeValue<unsigned int>(file, m_counts[i]);
    }

    type_quest::save(file);
}

VA(0x005713c0, 0x16A)
MAC_ADDRESS(0x167ccc, 0x118)
void type_creature_quest::setDefaultText()
{
    if (m_completionText.length() == 0) {
        std::string requirement = getRequirementText();
        std::string text = questTexts().m_completionFormat;
        m_completionText = format_string(text.c_str(),
                                       requirement.c_str());
    }
}

VA_COMPGEN(0x00571530, 0x21, SCALAR_DELETING_DTOR, type_experience_quest)

MAC_ADDRESS(0x167de4, 0x4c)
type_resource_quest::type_resource_quest(bool seerHut)
    : type_quest(seerHut)
{
    memset(m_resources, 0, sizeof(m_resources));
}

VA(0x00571560, 0x12)
MAC_ADDRESS(0x167e30, 0x2c)
OD_ADDRESS(0x6617d0, 0x28)
int type_resource_quest::getAIPaymentValue(int player)
{
    return AI_resource_cost(player, m_resources);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x16b358, 0x60, IMPLICIT_DTOR, type_resource_quest)

VA(0x00571580, 0x15A)
MAC_ADDRESS(0x167e5c, 0xe0)
std::string type_resource_quest::getRequirementText()
{
    std::vector<std::string> requirements;
    std::string requirement;
    for (int i = 0; i <= GOLD; i++) {
        if (m_resources[i] <= 0)
            continue;
        requirement = format_string(
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
            m_resources[i], gResourceNames[i]);
        requirements.push_back(requirement);
    }
    return joinTextList(requirements);
}

VA(0x005716e0, 0xCF)
MAC_ADDRESS(0x167f3c, 0xc0)
std::string type_resource_quest::getQuestDescription()
{
    return format_string(questTexts().m_descriptionFormat.c_str(),
                         getRequirementText().c_str());
}

MAC_ADDRESS(0x167ffc, 0x8)
int type_resource_quest::questType()
{
    return eQuestBringResources;
}

// Vtable 0x6418f0 slot 2. A hero without an owner cannot pay; otherwise
// every one of the seven treasury balances must cover the quest price.
VA(0x005717b0, 0x4B)
MAC_ADDRESS(0x168004, 0xf0)  // anchor-vtable
bool type_resource_quest::isSatisfied(hero* currentHero)
{
    int owner = currentHero->playerOwner;
    if (owner < 0)
        return false;

    long* playerResources = gpGame->player[owner].resources;
    for (int i = 0; i <= GOLD; i++) {
        if (playerResources[i] < m_resources[i])
            return false;
    }
    return true;
}

VA(0x00571800, 0x3D)
MAC_ADDRESS(0x1680f4, 0x94)  // anchor-vtable
void type_resource_quest::takePayment(hero* currentHero)
{
    int owner = currentHero->playerOwner;
    long* playerResource = gpGame->player[owner].resources;
    for (int i = 0; i <= GOLD; i++)
        playerResource[i] -= m_resources[i];
}

VA(0x00571840, 0x29D)
MAC_ADDRESS(0x168188, 0x234)
void type_resource_quest::doProgressDialog(hero* currentHero)
{
    std::vector<std::string> requirements;
    std::string text;
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    long* playerResources =
        gpGame->player[currentHero->playerOwner].resources;

    for (int i = 0; i <= GOLD; ++i) {
        if (playerResources[i] < m_resources[i]) {
            text = format_string(
                DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
                m_resources[i], gResourceNames[i]);
            requirements.push_back(text);

            resource.resource = i;
            resource.qualifier = m_resources[i];
            dialogResources.push_back(resource);
        }
    }

    if (m_progressText.length() == 0) {
        const TSeerHutQuestText& texts = questTexts();
        std::string textFormat = texts.m_progressFormat;
        text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
    } else {
        text = m_progressText;
    }
    extended_dialog(text.c_str(), dialogResources, -1, -1, 0);
}

VA(0x00571ae0, 0x9A)
MAC_ADDRESS(0x1683bc, 0xb4)  // anchor-vtable
void type_resource_quest::doProposalDialog()
{
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    for (int i = 0; i <= GOLD; ++i) {
        if (m_resources[i] <= 0)
            continue;
        resource.resource = i;
        resource.qualifier = m_resources[i];
        dialogResources.push_back(resource);
    }
    extended_dialog(m_proposalText.c_str(), dialogResources, -1, -1, 0);
}

// These three serializers differ between retails: Windows transfers the
// whole 28-byte resource array, Mac seven byte-swapped 4-byte scalars.
VA(0x00571b80, 0x29)
MAC_ADDRESS(0x168470, 0x80)
OD_ADDRESS(0x661f70, 0x39)
void type_resource_quest::load(TAbstractFile* file, int version)
{
    file->read(m_resources, sizeof(m_resources));
    type_quest::load(file, version);
}

VA(0x00571bb0, 0x25)
MAC_ADDRESS(0x1684f0, 0x78)
OD_ADDRESS(0x661fc0, 0x35)
void type_resource_quest::loadFromMap(TAbstractFile* file)
{
    file->read(m_resources, sizeof(m_resources));
    type_quest::loadFromMap(file);
}

VA(0x00571be0, 0xD7)
MAC_ADDRESS(0x168568, 0x78)
OD_ADDRESS(0x662010, 0x35)
void type_resource_quest::save(TAbstractFile* file)
{
    file->write(m_resources, sizeof(m_resources));

    type_quest::save(file);
}

// The canonical questTexts -> getTextColumn chain.
VA(0x00571cc0, 0x23E)
MAC_ADDRESS(0x1685e0, 0x1e0)
void type_resource_quest::setDefaultText()
{
    std::vector<std::string> requirements;
    std::string requirement;
    int i;
    const TSeerHutQuestText& texts = questTexts();
    for (i = 0; i <= GOLD; i++) {
        if (m_resources[i] <= 0)
            continue;
        requirement = format_string(
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
            m_resources[i], gResourceNames[i]);
        requirements.push_back(requirement);
    }
    requirement = joinTextList(requirements);
    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              requirement.c_str());
}

MAC_ADDRESS(0x1687c0, 0x40)
type_be_hero_quest::type_be_hero_quest(bool seerHut)
    : type_quest(seerHut), m_requiredHero(-1)
{
}

VA(0x00571f00, 0x19)
MAC_ADDRESS(0x168800, 0x18)
OD_ADDRESS(0x6623d0, 0x26)
bool type_be_hero_quest::isSatisfied(hero* currentHero)
{
    return currentHero->id == m_requiredHero;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x16b2f8, 0x60, IMPLICIT_DTOR, type_be_hero_quest)

VA(0x00571f20, 0x99)
MAC_ADDRESS(0x168818, 0x74)
void type_be_hero_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

VA(0x00571fc0, 0x95)
MAC_ADDRESS(0x16888c, 0x74)
void type_be_hero_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

VA(0x00572060, 0xF2)
MAC_ADDRESS(0x168900, 0x54)
OD_ADDRESS(0x662560, 0x49)
std::string type_be_hero_quest::getRequirementText()
{
    return gpGame->GetHero(m_requiredHero)->name;
}

VA(0x00572160, 0x8B)
MAC_ADDRESS(0x168954, 0xc8)
OD_ADDRESS(0x6625c0, 0x5c)
std::string type_be_hero_quest::getQuestDescription()
{
    return format_string(questTexts().m_descriptionFormat.c_str(),
                         gpGame->GetHero(m_requiredHero)->name);
}

VA(0x005721f0, 0x06)
MAC_ADDRESS(0x168a1c, 0x8)
int type_be_hero_quest::questType()
{
    return eQuestBeASpecificHero;
}

VA(0x00572200, 0x30)
MAC_ADDRESS(0x168a24, 0x7c)
OD_ADDRESS(0x662660, 0x3a)
void type_be_hero_quest::load(TAbstractFile* file, int version)
{
    m_requiredHero = readValue<short>(file);
    type_quest::load(file, version);
}

VA(0x00572230, 0x31)
MAC_ADDRESS(0x168aa0, 0x64)
void type_be_hero_quest::loadFromMap(TAbstractFile* file)
{
    m_requiredHero = readValue<unsigned char>(file);
    type_quest::loadFromMap(file);
}

// Mac writes the hero id then calls type_quest::save; the Windows slot folds
// onto the experience writer (both save a short from the derived field at
// +0x40 before the base payload).
MAC_ADDRESS(0x168b04, 0x68)
void type_be_hero_quest::save(TAbstractFile* file)
{
    writeValue<short>(file, m_requiredHero);
    type_quest::save(file);
}

VA(0x00572270, 0x276)
MAC_ADDRESS(0x168b6c, 0x184)
OD_ADDRESS(0x662750, 0x175)
void type_be_hero_quest::setDefaultText()
{
    hero* requiredHero = gpGame->GetHero(m_requiredHero);
    const TSeerHutQuestText& texts = questTexts();
    if (m_proposalText.empty())
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              requiredHero->name);
    if (m_progressText.empty())
        m_progressText = format_string(texts.m_progressFormat.c_str(),
                              requiredHero->name);
    if (m_completionText.empty())
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              requiredHero->name);
}

MAC_ADDRESS(0x168cf0, 0x40)
type_belong_to_player_quest::type_belong_to_player_quest(bool seerHut)
    : type_quest(seerHut), m_requiredOwner(0)
{
}

VA(0x005724f0, 0x1A)
MAC_ADDRESS(0x168d30, 0x1c)
OD_ADDRESS(0x662a00, 0x27)
bool type_belong_to_player_quest::isSatisfied(hero* currentHero)
{
    return currentHero->playerOwner == m_requiredOwner;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x16b298, 0x60, IMPLICIT_DTOR, type_belong_to_player_quest)

VA(0x00572510, 0x99)
MAC_ADDRESS(0x168d4c, 0x74)
void type_belong_to_player_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

VA(0x005725b0, 0x95)
MAC_ADDRESS(0x168dc0, 0x74)
void type_belong_to_player_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

VA(0x00572650, 0x20)
MAC_ADDRESS(0x168e34, 0x24)
OD_ADDRESS(0x662b90, 0x34)
std::string type_belong_to_player_quest::getRequirementText()
{
    return std::string();
}

VA(0x00572670, 0x19D)
MAC_ADDRESS(0x168e58, 0xb4)
OD_ADDRESS(0x662be0, 0xc4)
std::string type_belong_to_player_quest::getQuestDescription()
{
    // Platform difference: Mac lowercases into a stack buffer; Windows keeps
    // a string and calls CRT tolower (setDefaultText likewise).
    std::string requirement = gColors[m_requiredOwner];
    std::transform(requirement.begin(), requirement.end(),
                   requirement.begin(), ::tolower);
    return format_string(questTexts().m_descriptionFormat.c_str(),
                         requirement.c_str());
}

VA(0x00572810, 0x06)
MAC_ADDRESS(0x168f0c, 0x8)
int type_belong_to_player_quest::questType()
{
    return eQuestBelongToASpecificPlayer;
}

VA(0x00572820, 0x35)
MAC_ADDRESS(0x168f14, 0x74)
OD_ADDRESS(0x662d00, 0x3c)
void type_belong_to_player_quest::load(TAbstractFile* file, int version)
{
    m_requiredOwner = readValue<unsigned char>(file);
    type_quest::load(file, version);
}

// The retail slot shares the one-byte reader with type_be_hero_quest; Mac
// emits this body on its own.
MAC_ADDRESS(0x168f88, 0x64)
void type_belong_to_player_quest::loadFromMap(TAbstractFile* file)
{
    m_requiredOwner = readValue<unsigned char>(file);
    type_quest::loadFromMap(file);
}

VA(0x00572860, 0xE0)
MAC_ADDRESS(0x168fec, 0x64)
OD_ADDRESS(0x662da0, 0x34)
void type_belong_to_player_quest::save(TAbstractFile* file)
{
    writeValue<unsigned char>(file, m_requiredOwner);
    type_quest::save(file);
}

// The canonical questTexts -> getTextColumn chain.
VA(0x00572940, 0x204)
MAC_ADDRESS(0x169050, 0x168)
OD_ADDRESS(0x662df0, 0x1ac)
void type_belong_to_player_quest::setDefaultText()
{
    std::string requirement = gColors[m_requiredOwner];
    std::transform(requirement.begin(), requirement.end(),
                   requirement.begin(), ::tolower);
    const TSeerHutQuestText& texts = questTexts();
    if (m_proposalText.empty())
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              requirement.c_str());
    if (m_progressText.empty())
        m_progressText = format_string(texts.m_progressFormat.c_str(),
                              requirement.c_str());
    if (m_completionText.empty())
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              requirement.c_str());
}

VA(0x00572b50, 0xD)
MAC_ADDRESS(0x1691b8, 0x10)
OD_ADDRESS(0x663010, 0x26)
TQuestGuard::TQuestGuard()
{
    m_quest = NULL;
    playerInfo = 0;
}

// Complete-only caller of the hasExpired expiry test and the row selector;
// the predicate is used directly.
VA(0x00572b60, 0x1FE)
MAC_ADDRESS(0x1691c8, 0x250)
void TQuestGuard::doEvent(hero* currentHero, bool humanPlayer,
                          NewmapCell* eventCell, type_point point)
{
    if (!m_quest)
        return;

    if (m_quest->hasExpired()) {
        if (humanPlayer) {
            const TSeerHutTextColumn* column = m_quest->getTextColumn();
            NormalDialog(column->m_emptyText.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (humanPlayer) {
        if (!PlayerHasInfo(currentHero->playerOwner))
            m_quest->doProposalDialog();
        else if (!m_quest->isSatisfied(currentHero))
            m_quest->doProgressDialog(currentHero);
    }

    playerInfo |= 1 << giCurPlayer;
    if (!m_quest->isSatisfied(currentHero))
        return;

    if (humanPlayer) {
        NormalDialog(m_quest->getCompletionText().c_str(),
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT
            && gpWindowManager->dialogReturn != DIALOG_RETURN_CHOICE_1)
            return;
    }

    m_quest->takePayment(currentHero);
    gpAdvManager->EraseAndFizzle(eventCell, point, 1);
    m_quest = NULL;
}

// The quest log's line for this guard, one of the two builders that read
// the quest-log string (TSeerHut::getSeerLogText is the other): the
// quest's own requirement line formatted into it. Nullary where the quick-info and rollover
// pair above take a player, which is what TQuestLogWindow's call site
// pushes.
VA(0x00572d60, 0xE0)
MAC_ADDRESS(0x16943c, 0xc8)
OD_ADDRESS(0x663300, 0x9f)
std::string TQuestGuard::getQuestLogText()
{
    return format_string(
        m_quest->questTexts().m_questLogFormat.c_str(),
        m_quest->getRequirementText().c_str());
}

VA(0x00572e40, 0x1FF)
MAC_ADDRESS(0x169504, 0x110)
std::string TQuestGuard::getQuickInfoText(int player)
{
    std::string text;
    text = gQuickViewText[QUEST_GUARD];

    if (QuestActiveforPlayer(player)) {
        text += DATA_COMPGEN(0x006603b0, questGuardQuickInfoSeparator, "\n\n");
        text += m_quest->getQuestDescription();
    }

    return text;
}

VA(0x00573040, 0x1FF)
MAC_ADDRESS(0x169614, 0x110)
std::string TQuestGuard::getRolloverText(int player)
{
    std::string text;
    text = gQuickViewText[QUEST_GUARD];

    if (QuestActiveforPlayer(player)) {
        text += DATA_COMPGEN(0x00660330, questGuardRolloverSeparator, " ");
        text += m_quest->getQuestDescription();
    }

    return text;
}

VA(0x00573240, 0x23C)
MAC_ADDRESS(0x169724, 0x194)  // hd-crossbuild + nine vtables + four callers
OD_ADDRESS(0x6635f0, 0x2f4)
type_quest* createQuest(int questType, bool seerHut)
{
    switch (questType) {
    case eQuestAchieveExperienceLevel:
        return new type_experience_quest(seerHut);
    case eQuestAchievePrimarySkillLevel:
        return new type_skill_quest(seerHut);
    case eQuestDefeatHero:
        return new type_defeat_hero_quest(seerHut);
    case eQuestDefeatMonster:
        return new type_monster_quest(seerHut);
    case eQuestBringArtifacts:
        return new type_artifact_quest(seerHut);
    case eQuestBringCreatures:
        return new type_creature_quest(seerHut);
    case eQuestBringResources:
        return new type_resource_quest(seerHut);
    case eQuestBeASpecificHero:
        return new type_be_hero_quest(seerHut);
    case eQuestBelongToASpecificPlayer:
        return new type_belong_to_player_quest(seerHut);
    }
    return NULL;
}

// The savegame reader returns nothing: its one caller, loadQuestGuardList
// (0x4fd950), ignores it, as TSeerHut::load's does. Retail reads the quest
// type into the dword at [ebp+8] and the visited byte into [ebp+0xb], both
// in the dead infile argument home; two scoped reader temporaries share that
// home, while a function-scope `visited` local with a returned byte count
// pushes the first read to [ebp-4] (94.14%). EAX still holds the last read's
// count at 0x5734cf only because nothing follows the call.
VA(0x00573480, 0x52)
MAC_ADDRESS(0x1698b8, 0xb4)  // hd-crossbuild
void TQuestGuard::load(TAbstractFile* infile, int saveVersion)
{
    int questType = readValue<unsigned char>(infile);
    m_quest = createQuest(questType, false);
    if (m_quest)
        m_quest->load(infile, saveVersion);
    playerInfo = readValue<unsigned char>(infile);
}

// The guard's h3m reader and its savegame writer, both reached from
// mapcell/NewfullMap. Each is one byte of quest TYPE through the factory
// and then the quest's own slot 12 or slot 13 - which is a second,
// independent witness for slot 13 being the serializer: this body picks
// it out of the vtable at +0x34 right after writing the type byte.
VA(0x005734e0, 0x3B)
MAC_ADDRESS(0x16996c, 0x80)
void TQuestGuard::read(TAbstractFile* infile)
{
    int questType = readValue<unsigned char>(infile);
    m_quest = createQuest(questType, false);
    if (m_quest)
        m_quest->loadFromMap(infile);
}

VA(0x00573520, 0x5E)
MAC_ADDRESS(0x1699ec, 0xd8)
OD_ADDRESS(0x663ab0, 0x6f)
int TQuestGuard::save(TAbstractFile* outfile)
{
    if (!m_quest) {
        writeValue<unsigned char>(outfile, 0);
    } else {
        writeValue<unsigned char>(outfile, m_quest->questType());
        m_quest->save(outfile);
    }

    return writeValue<unsigned char>(outfile, playerInfo);
}

// Dreamcast defines this constructor in seerhut.h (line 108). Complete
// defines it here: Windows links its body at 0x573580 and Mac at 0x169ac4,
// each directly between TQuestGuard::save (0x573520, Mac 0x1699ec..0x169ac4)
// and TSeerHut::getValue (0x5735a0, Mac 0x169b0c). Both retail references
// are calls from mapcell.cpp's readers (0x4fde5d, 0x50315a).
// SoD 3.1 0x663b4f..0x663b78 and Mac 0x169ad8..0x169af4 write the
// reward type and clear both inherited fields again after base construction.
VA(0x00573580, 0x13)
DC_ADDRESS(0x0f4b38, 0x2a)
MAC_ADDRESS(0x169ac4, 0x48)
OD_ADDRESS(0x663b40, 0x46)
DC_LOC(108, 2)  // seerhut.h
TSeerHut::TSeerHut()
{
    m_reward.m_rewardType = 0;
    m_quest = NULL;
    playerInfo = 0;
    NameIndex = 0;
    CompletedByPlayer = 0;
}

VA(0x005735a0, 0xC3)
MAC_ADDRESS(0x169b0c, 0xf0)
int TSeerHut::getValue(hero* currentHero)
{
    int value = m_reward.getValue(currentHero);

    if (!PlayerHasInfo(currentHero->playerOwner))
        return ::max(value, 20);

    if (!m_quest || m_quest->hasExpired())
        return 0;
    if (!m_quest->isSatisfied(currentHero))
        return 0;
    return value - m_quest->getAIPaymentValue(currentHero->playerOwner);
}

// Dreamcast preserves the public member name and `(hero*, bool)` signature.
// Retail's much larger Complete-era body independently proves the split
// quest/reward model: it drives the same quest slots as TQuestGuard::DoEvent,
// prices the reward for the AI, and consumes the quest only after payment and
// reward application. A hut with no quest records the visit and shows one of
// three randomized empty-hut lines to a human player.
//
// The null-quest and expired-deadline branches both record the visit, then
// show DoEmptyDialog to a human; an expired quest must not return before
// that path. The empty arm comes first (DC seerhut.cpp:151-154).
//
// Complete revised the human completion arm: declining returns, while an
// accepted dialog and a sufficiently valuable AI visit converge on the same
// payment/reward tail.
//
// Dreamcast's DoCompletionDialog (seerhut.cpp line 185) used the hut's
// own GetRewardType (line 414). Here the dialog reads the separate
// reward and the AI path joins the payment code after the reply check.
// SoD 0x663c80 calls the reward getters at 0x6646c0 and 0x664810.
// Mac 0x169e00 and 0x169e0c pass hut+5 to both. Neither build has
// a separate completion helper between this event and reward valuation.
// SoD 3.1 (replaced in Complete): /Od 0x663c80 writes the empty-hut dialog
// in place. The matching expansion here uses Dreamcast's DoEmptyDialog.
VA(0x00573670, 0x400)
DC_ADDRESS(0x12d0e4, 0x74)
MAC_ADDRESS(0x169bfc, 0x2d4)  // code plus two retail switch tables in the admitted row
DC_LOC(148, 29)
void TSeerHut::DoSeerEvent(hero* current_hero, bool human_player)
{
    if (!m_quest || m_quest->hasExpired()) {
        playerInfo |= 1 << giCurPlayer;
        if (human_player)
            DoEmptyDialog();
    } else {
        if (human_player) {
            if (!PlayerHasInfo(giCurPlayer))
                m_quest->doProposalDialog();
            else if (!m_quest->isSatisfied(current_hero))
                m_quest->doProgressDialog(current_hero);
        }

        playerInfo |= 1 << giCurPlayer;
        if (m_quest->isSatisfied(current_hero)) {
            if (human_player) {
                NormalDialog(m_quest->getCompletionText().c_str(),
                             NORMAL_DIALOG_YESNO, -1, -1,
                             m_reward.getRewardType(),
                             m_reward.getRewardExtra(current_hero),
                             -1, 0, -1, 0, -1, 0);

                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT
                    && gpWindowManager->dialogReturn
                           != DIALOG_RETURN_CHOICE_1)
                    return;
            } else if (getValue(current_hero) <= 0)
                return;

            m_quest->takePayment(current_hero);
            m_reward.giveReward(current_hero, human_player);
            m_quest = NULL;
            return;
        }
    }
}

// Dreamcast preserves this private helper and places it after DoSeerEvent
// in the TU; Complete replaces its fixed-buffer sprintf with a
// string-returning formatter. Inlined in the caller.
DC_ADDRESS(0x12d158, 0x4e)
DC_LOC(179, 4)
void TSeerHut::DoEmptyDialog()
{
    std::string text;
    int textIndex = rand() % 3;
    text = format_string(
        g_seerHutQuestText[textIndex].m_emptyText.c_str(),
        GetName());
    NormalDialog(text.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                 -1, 0, -1, 0, -1, 0);
}

// Uses the real `AI_get_value_of_artifact(const type_artifact&, long)`.
VA(0x00573a70, 0x210)
MAC_ADDRESS(0x169ed0, 0x268)
int TSeerReward::getValue(const hero* currentHero)
{
    switch (m_rewardType) {
    case eRewardExperience:
        return static_cast<int>(m_value.m_experience
            * currentHero->turnExperienceToRVRatio);

    case eRewardMana:
        return currentHero->get_value_of_knowledge() * m_value.m_mana / 20;

    case eRewardMorale:
        return const_cast<hero*>(currentHero)->MoraleIncreaseValue(
            m_value.m_moraleLuck.m_bonus);

    case eRewardLuck:
        // Retail bug: the luck value is discarded and the arm falls
        // through, so a luck reward is priced as a resource reward.
        const_cast<hero*>(currentHero)->LuckIncreaseValue(
            m_value.m_moraleLuck.m_bonus);

    case eRewardResource:
    {
        double quantity;
        playerData* player = currentHero->get_player();
        quantity = m_value.m_resource.m_quantity;
        return static_cast<int>(
            quantity * player->ai.resource_value[m_value.m_resource.m_resourceType]);
    }

    case eRewardPrimarySkill:
        switch (m_value.m_primarySkill.m_skillType) {
        case ePriSkillAttack:
        case ePriSkillDefense: {
            int experience = currentHero->GetExperienceIncrement();
            return static_cast<int>(m_value.m_primarySkill.m_bonus
                * currentHero->turnExperienceToRVRatio * experience);
        }
        case ePriSkillPower:
            return m_value.m_primarySkill.m_bonus * currentHero->get_value_of_power();
        case ePriSkillKnowledge:
            return m_value.m_primarySkill.m_bonus * currentHero->get_value_of_knowledge();
        default:
            return 0;
        }

    case eRewardSecondarySkill:
        return const_cast<hero*>(currentHero)->getSeerSkillRewardValue(
            m_value.m_secondarySkill.m_skillType, m_value.m_secondarySkill.m_level);

    case eRewardArtifact: {
        if (const_cast<hero*>(currentHero)->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
            return 0;
        return AI_get_value_of_artifact(
            type_artifact(static_cast<TArtifact>(m_value.m_artifact) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */),
            currentHero->playerOwner);
    }

    case eRewardSpell:
        return currentHero->valueOfSpell(SpellID(m_value.m_spell));

    case eRewardCreature:
        return akCreatureTypeTraits[m_value.m_creature.m_creatureType].AI_value
            * m_value.m_creature.m_count;

    default:
        return 0;
    }
}

// DC TSeerHut::GiveReward (seerhut.cpp:266) owns the older equivalent
// switch; Complete moved it to the separate TSeerReward owner (DoSeerEvent
// passes this+5).
VA(0x00573c80, 0x290)
MAC_ADDRESS(0x16a138, 0x290)
void TSeerReward::giveReward(hero* currentHero, bool humanPlayer)
{
    switch (m_rewardType) {
    case eRewardExperience:
        currentHero->GiveExperience(static_cast<int>(
            currentHero->GetExperienceBonusFactor() * m_value.m_experience),
            1, true);
        break;

    case eRewardMana:
    {
        int amount;
        if (currentHero->mana + m_value.m_mana > 999)
            amount = 999 - currentHero->mana;
        // Retail bug: a reward that would take the mana below zero adds the
        // hero's mana instead of subtracting it, doubling it.
        else if (currentHero->mana + m_value.m_mana < 0)
            amount = currentHero->mana;
        else
            amount = m_value.m_mana;
        currentHero->mana += amount;
        break;
    }

    case eRewardMorale:
        currentHero->moraleBonus += m_value.m_moraleLuck.m_bonus;
        break;

    case eRewardLuck:
        currentHero->luckBonus += m_value.m_moraleLuck.m_bonus;
        break;

    case eRewardResource:
        currentHero->GiveResource(m_value.m_resource.m_resourceType,
                                  m_value.m_resource.m_quantity);
        break;

    case eRewardPrimarySkill:
        currentHero->AdjustPrimarySkill(m_value.m_primarySkill.m_skillType,
                                        m_value.m_primarySkill.m_bonus);
        break;

    case eRewardSecondarySkill:
    {
        int skill = m_value.m_secondarySkill.m_skillType;
        int level = m_value.m_secondarySkill.m_level;
        if (currentHero->get_secondary_skill(TSecondarySkill(skill)) == eMasteryNone) {
            if (currentHero->numSSs < kNumSecSkillsPerHero) {
                currentHero->GiveSS(skill, level);
                break;
            }
        }
        if (currentHero->get_secondary_skill(TSecondarySkill(skill)) > 0
            && currentHero->get_secondary_skill(TSecondarySkill(skill)) < level)
            currentHero->GiveSS(skill,
                level - currentHero->get_secondary_skill(TSecondarySkill(skill)));
        break;
    }

    case eRewardArtifact:
        if (currentHero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            // Mac 0x16a2cc initializes both fields to -1, then replaces the ID.
            type_artifact artifact;
            artifact.type = TArtifact(m_value.m_artifact);
            currentHero->GiveArtifact(artifact, 1, true);
            if (!humanPlayer)
                AI_equip_artifacts(currentHero);
        }
        break;

    case eRewardSpell:
        if (currentHero->IsWieldingArtifact(eArtifactSpellbook)
            && akSpellTraits[m_value.m_spell].m_level
                <= currentHero->get_secondary_skill(eSecSkillWisdom) + 2
            && !currentHero->is_in_spellbook(SpellID(m_value.m_spell)))
            currentHero->AddSpell(m_value.m_spell);
        break;

    case eRewardCreature:
        if (!currentHero->heroArmy.Add(m_value.m_creature.m_creatureType,
                                   m_value.m_creature.m_count, -1)) {
            if (humanPlayer) {
                TCreatureType creature;
                creature = TCreatureType(m_value.m_creature.m_creatureType);
                do_monster_join_dialog(currentHero, creature,
                    m_value.m_creature.m_count);
            } else {
                TCreatureType creature;
                creature = TCreatureType(m_value.m_creature.m_creatureType);
                AI_join_decision(currentHero, creature,
                    m_value.m_creature.m_count);
            }
        }
        break;
    }
}

// DC TSeerHut::GetRewardExtra (seerhut.cpp:373) queries the same reward
// domain; the interface moved to TSeerReward.
VA(0x00573f10, 0xBC)
MAC_ADDRESS(0x16a3c8, 0xfc)
int TSeerReward::getRewardExtra(const hero* thisHero)
{
    switch (m_rewardType) {
    case eRewardExperience:
        return static_cast<int>(
            m_value.m_experience * thisHero->GetExperienceBonusFactor());
    case eRewardMana:
        return m_value.m_mana;
    case eRewardMorale:
        return m_value.m_moraleLuck.m_bonus;
    case eRewardLuck:
        return m_value.m_moraleLuck.m_bonus;
    case eRewardResource:
        return m_value.m_resource.m_quantity;
    case eRewardPrimarySkill:
        return m_value.m_primarySkill.m_bonus;
    case eRewardSecondarySkill:
        return m_value.m_secondarySkill.m_skillType * 3
            + m_value.m_secondarySkill.m_level + 2;
    case eRewardArtifact:
        return m_value.m_artifact;
    case eRewardSpell:
        return m_value.m_spell;
    case eRewardCreature:
        return static_cast<unsigned short>(m_value.m_creature.m_creatureType)
            | (static_cast<unsigned short>(m_value.m_creature.m_count) << 16);
    default:
        return -1;
    }
}

// Mac DoSeerEvent passes hut+5, the same reward receiver used by
// GetRewardExtra; its position directly after GetRewardExtra supports an
// ordinary reward-owned source definition.
MAC_ADDRESS(0x16a4c4, 0xc4)
int TSeerReward::getRewardType()
{
    switch (m_rewardType) {
    case eRewardExperience:
        return RES_EXPERIENCE;
    case eRewardMana:
        return RES_MANA;
    case eRewardMorale:
        return RES_GOOD_MORALE;
    case eRewardLuck:
        return RES_GOOD_LUCK;
    case eRewardResource:
        return m_value.m_resource.m_resourceType;
    case eRewardPrimarySkill:
        switch (m_value.m_primarySkill.m_skillType) {
        case ePriSkillAttack:
            return RES_PRIMARY_SKILL_ATTACK;
        case ePriSkillDefense:
            return RES_PRIMARY_SKILL_DEFENSE;
        case ePriSkillPower:
            return RES_PRIMARY_SKILL_POWER;
        case ePriSkillKnowledge:
            return RES_PRIMARY_SKILL_KNOWLEDGE;
        default:
            return -1;
        }
    case eRewardSecondarySkill:
        return RES_SECONDARY_SKILL;
    case eRewardArtifact:
        return RES_ARTIFACT;
    case eRewardSpell:
        return RES_SPELL;
    case eRewardCreature:
        return RES_MONSTER;
    default:
        return -1;
    }
}

VA(0x00573fd0, 0x91)
DC_ADDRESS(0x12d8c0, 0x22)
MAC_ADDRESS(0x16a588, 0x13c)  // MAC_ABSTRACTION_FROM(tokens1:c67872b5021d,99.0506): the braced staging scalars are the canonical inline writeValue (Windows byte-identical); CodeWarrior gives the expanded helper's local a different stack slot.
OD_ADDRESS(0x664940, 0xa9)
DC_LOC(526, 4)
int TSeerHut::save(TAbstractFile* outfile)
{
    if (!m_quest) {
        writeValue<char>(outfile, 0);
    } else {
        writeValue<char>(outfile, m_quest->questType());
        m_quest->save(outfile);
    }

    outfile->write(&m_reward, sizeof(m_reward));

    writeValue<unsigned char>(outfile, CompletedByPlayer);
    writeValue<unsigned char>(outfile, playerInfo);
    return writeValue<unsigned char>(outfile, NameIndex);
}

// getName (DC SeerHut.h:121) stays the canonical boundary in all three text
// callers.
VA(0x00574070, 0x138)
MAC_ADDRESS(0x16a6c4, 0x108)  // UpdateQuestLocator caller; HD twin 0x574440
OD_ADDRESS(0x664a20, 0xc2)
std::string TSeerHut::getSeerLogText()
{
    std::string logFormat =
        m_quest->questTexts().m_questLogFormat;
    return format_string(
        logFormat.c_str(),
        m_quest->getRequirementText().c_str(),
        GetName());
}

// The TQuestGuard pair's TSeerHut twin: this one takes " " and is
// SetRolloverText's; the next takes "\n\n" and is QuickInfo's.
VA(0x005741b0, 0x22C)
MAC_ADDRESS(0x16a7cc, 0x150)
std::string TSeerHut::getRolloverText(int player) const
{
    if (!PlayerHasInfo(static_cast<unsigned char>(player)))
        return gQuickViewText[SEER];

    std::string text;
    text = format_string(
        (*GameText)[GENERAL_TEXT_SEER_HUT_NAME_FORMAT],
        GetName());

    if (m_quest) {
        text += DATA_COMPGEN(0x00660330, seerHutRolloverSeparator, " ");
        text += m_quest->getQuestDescription();
    }

    return text;
}

VA(0x005743e0, 0x22C)
MAC_ADDRESS(0x16a91c, 0x150)
std::string TSeerHut::getQuickInfoText(int player) const
{
    if (!PlayerHasInfo(static_cast<unsigned char>(player)))
        return gQuickViewText[SEER];

    std::string text;
    text = format_string(
        (*GameText)[GENERAL_TEXT_SEER_HUT_NAME_FORMAT],
        GetName());

    if (m_quest) {
        text += DATA_COMPGEN(0x006603b0, seerHutQuickInfoSeparator, "\n\n");
        text += m_quest->getQuestDescription();
    }

    return text;
}

// The SeerHutList twin of TQuestGuard::read, reached from readObject's SEER
// arm on the temporary hut it has just default-constructed. Three parts.
//
// The quest. Restoration of Erathia's map format has no quest record at all:
// the seer hut carries one artifact ordinal, and the reader synthesises the
// quest around it - a type_artifact_quest whose single artifact is that
// ordinal, whose m_textVariant column is picked at random out of three, and
// whose artifact is struck off the map's own pool. Every later format reads
// the quest type byte and hands the record to the factory, exactly as the
// guard's reader does; the only difference from TQuestGuard::read is the
// seerHut argument, which is 1 here and 0 there.
//
// The reward uses typed scalar readers: unsigned bytes for the reward kind
// and positive bonuses, signed bytes for skill/resource selectors, signed
// artifact/creature shorts, and an unsigned creature count. These preserve
// the native conversions without reading partial values into uninitialized
// integers. The two trailing reserved bytes are still consumed.
//
// The name. Every hut takes an unused entry from gpSeerHutNames: a byte per
// name, all set, then cleared for each name the map's existing huts already
// hold, then a random one of what is left. The count subtracted from the
// name total is the hut list's own size, recomputed from a fresh gpGame
// (loaded twice).
//
// Mac keeps this map-quest loader as a separate body before TSeerHut::read;
// Complete inlines its sole call.
MAC_ADDRESS(0x16aa6c, 0x7c)
static type_quest* readQuestFromMap(TAbstractFile* infile,
                                    bool seerHut)
{
    type_quest* quest;
    int questType = readValue<unsigned char>(infile);
    quest = createQuest(questType, seerHut);
    if (quest)
        quest->loadFromMap(infile);
    return quest;
}

VA(0x00574610, 0x480)
MAC_ADDRESS(0x16aae8, 0x534)  // anchor-caller readObject SEER arm; bracket seerhut..singleselectionpopups
void TSeerHut::read(TAbstractFile* infile)
{
    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        int textVariant = rand() % 3;
        // The signed serialized ordinal is promoted before the sentinel guard
        // and kept for the artifact constructor.
        int artifact = readValue<signed char>(infile);
        if (artifact == -1) {
            m_quest = NULL;
        } else {
            m_quest = new type_artifact_quest(
                static_cast<TArtifact>(artifact), textVariant); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        }
    } else {
        m_quest = readQuestFromMap(infile, true);
    }

    CompletedByPlayer = 0;
    m_reward.m_rewardType = readValue<unsigned char>(infile);

    switch (m_reward.m_rewardType) {
    case eRewardExperience: {
        m_reward.m_value.m_experience = readLittleEndianValue<int>(infile);
        break;
    }

    case eRewardMana: {
        m_reward.m_value.m_mana = readLittleEndianValue<int>(infile);
        break;
    }

    case eRewardMorale: {
        m_reward.m_value.m_moraleLuck.m_bonus =
            readValue<unsigned char>(infile);
        break;
    }

    case eRewardLuck: {
        m_reward.m_value.m_moraleLuck.m_bonus =
            readValue<unsigned char>(infile);
        break;
    }

    case eRewardResource: {
        m_reward.m_value.m_resource.m_resourceType =
            readValue<signed char>(infile);
        m_reward.m_value.m_resource.m_quantity =
            readLittleEndianValue<int>(infile);
        break;
    }

    case eRewardPrimarySkill: {
        m_reward.m_value.m_primarySkill.m_skillType =
            readValue<signed char>(infile);
        m_reward.m_value.m_primarySkill.m_bonus =
            readValue<unsigned char>(infile);
        break;
    }

    case eRewardSecondarySkill: {
        m_reward.m_value.m_secondarySkill.m_skillType =
            readValue<signed char>(infile);
        m_reward.m_value.m_secondarySkill.m_level =
            readValue<signed char>(infile);
        break;
    }

    case eRewardArtifact:
        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_reward.m_value.m_artifact = readValue<unsigned char>(infile);
        } else {
            m_reward.m_value.m_artifact = readLittleEndianValue<short>(infile);
        }
        break;

    case eRewardSpell: {
        m_reward.m_value.m_spell = readValue<unsigned char>(infile);
        break;
    }

    case eRewardCreature: {
        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_reward.m_value.m_creature.m_creatureType =
                readValue<unsigned char>(infile);
        } else {
            m_reward.m_value.m_creature.m_creatureType =
                readLittleEndianValue<short>(infile);
        }
        m_reward.m_value.m_creature.m_count =
            readLittleEndianValue<unsigned short>(infile);
        break;
    }
    }

    readValue<short>(infile);  // reserved bytes

    // Original DC TSeerHut::SetRandomName (seerhut.cpp:139, dc 0x12d084) drew
    // from one static TPickANumber(0,47). Complete replaces that body with
    // this dynamic-name-table selection, placed in read itself (neither
    // retail nor Mac retains a call for it).
    std::vector<bool> nameAvailable(g_seerHutNameList.size());
    unsigned int name;
    for (name = 0; name < nameAvailable.size(); ++name)
        nameAvailable[name] = true;

    unsigned int hut;
    for (hut = 0; hut < gpGame->worldMap.SeerHutList.size(); ++hut)
        nameAvailable[gpGame->worldMap.SeerHutList[hut].NameIndex] = false;

    int pick = rand()
        % (nameAvailable.size() - gpGame->worldMap.SeerHutList.size());
    unsigned int chosen;
    for (chosen = 0; chosen < nameAvailable.size(); ++chosen) {
        if (nameAvailable[chosen]) {
            if (--pick < 0)
                break;
        }
    }
    NameIndex = chosen;
}

// Complete reuses one byte scratch for every scalar read, through the
// shared value reader. Dreamcast's older four-line body has one gzread and
// no comparable quest representation.
VA(0x00574A90, 0x24A)
DC_ADDRESS(0x12d8e4, 0x40)
MAC_ADDRESS(0x16b01c, 0x27c)
OD_ADDRESS(0x665470, 0x1d0)
DC_LOC(535, 4)
void TSeerHut::load(TAbstractFile* infile, int saveVersion)
{
    if (saveVersion < 28) {
        int intBuffer;
        infile->read(&intBuffer, sizeof(intBuffer));
        infile->read(&m_reward, sizeof(m_reward));
        bool questCompleted = readValue<unsigned char>(infile) != 0;
        CompletedByPlayer = readValue<unsigned char>(infile);
        playerInfo = readValue<unsigned char>(infile);
        readValue<unsigned char>(infile);  // Dreamcast's playerGivenQuest, dropped
        int textVariant = readValue<unsigned char>(infile);
        NameIndex = readValue<unsigned char>(infile);
        if (questCompleted || intBuffer == -1)
            m_quest = NULL;
        else
            m_quest = new type_artifact_quest(
                static_cast<TArtifact>(intBuffer), textVariant); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
    } else {
        int questType = readValue<unsigned char>(infile);
        m_quest = createQuest(questType, true);
        if (m_quest)
            m_quest->load(infile, saveVersion);
        infile->read(&m_reward, sizeof(m_reward));
        CompletedByPlayer = readValue<unsigned char>(infile);
        playerInfo = readValue<unsigned char>(infile);
        NameIndex = readValue<unsigned char>(infile);
    }
}

// COMDAT pairing: Hstd on the char instantiation.
VA_COMPGEN(0x00574d10, 0x120, BASIC_STRING_CONCAT, char)

// COMDAT pairing: basic_string<char>'s scalar deleting destructor, with
// _Tidy expanded in place ahead of the delete.
VA_COMPGEN(0x004b7080, 0x56, SCALAR_DELETING_DTOR, basic_string)

// COMDAT pairing: vector<basic_string<char>>::_Ufill.
VA_COMPGEN(0x004af840, 0x29, VECTOR_UFILL, string)

// The shared single-string insertion and its retained library helpers;
// CreatureBankEvent and five quest dialogs (artifact/creature/resource
// proposals, creature progress and resource text) call it.
VA_COMPGEN(0x004af350, 0x183, VECTOR_INSERT_SINGLE, string)

VA_COMPGEN(0x004af500, 0x4D, VECTOR_DESTROY, string)

VA_COMPGEN(0x004af800, 0x38, VECTOR_UCOPY, string)

VA_COMPGEN(0x004af870, 0x154, STD_FILL, string)

VA_COMPGEN(0x004af9d0, 0x165, STD_COPY_BACKWARD, string)
