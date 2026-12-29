#include "combatwindow.h"

struct AuditCombatLog {
    std::vector<std::string> lines;

    void message(const char* line, bool keep, bool)
    {
        if (keep)
            lines.push_back(line);
    }
};

static void checkStackSpellLog(combatManager& battle, army& target)
{
    // The usual headless GENRLTXT contains only the player name and spell preview.
    std::string rows;
    for (int i = 0; i < GENERAL_TEXT_COMBAT_SPELL_DAMAGE_LOWERED_MANY_FORMAT; ++i)
        rows += "-\r\n";
    rows += "%s lose %d damage\r\n";
    TTextResource text("GENRLTXT.TXT", rows.size(), rows.c_str());
    const TTextResource* saved = GameText;
    GameText = &text;
    AuditCombatLog log;
    replaceMember(&TCombatWindow::combat_message, &AuditCombatLog::message);
    battle.mainWindow = reinterpret_cast<TCombatWindow*>(&log);
    gConfig.QuickCombat = 0;
    const int damage = battle.ModifySpellDamage(70, eSpellIceRay, NULL, NULL, &target, combatManager::ReportDamage);
    check(damage == 27 && log.lines.size() == 1 && log.lines[0] == std::string(target.GetName()) + " lose 43 damage",
          "Protection from Water halves Santa's 55 damage and the log reports the full reduction from 70");
    gConfig.QuickCombat = 1;
    battle.mainWindow = NULL;
    GameText = saved;
}
