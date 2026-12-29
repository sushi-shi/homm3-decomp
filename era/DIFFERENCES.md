# What a player can notice

Moving a mechanic to the rule interface must not change the game. Where
it did, the difference is listed here with the commit that brought it,
so that it can be judged and, if unwanted, undone.

| Mechanic | Difference | Why | Commit |
| --- | --- | --- | --- |
| Gifts and loans in a town | With both on, the gift list ends with a row "Loans and credit". Before, one list held both. | The two menus now belong to two rules. | ad134938e4 |
| Pass garrisons | The question about the passes is a plain list. "A few passes" is no longer marked at first. | The list dialog has no preselected row. | see `git log -- era/rules/economy` |
| Pass garrisons | The defenders of a pass cast before the effects of the ground in a round, not after them. | Both now run on the round hook, in the order of their priorities. | see `git log -- era/rules/economy` |
| Town investments | A computer town's free income investment may pay from the day it is made. Not measured. | `DayStarted` runs after the day's production. | ad134938e4 |
| Saved games | Games saved by earlier builds of this branch lose the state of moved mechanics. | State moved from the save enum to named fields without a conversion. | every move |
| Arcane Tower | A list with more than eleven trades continues behind "More...". Before, it had "Next page" and "Previous page". | Every list of a rule is the same dialog now. | see `git log -- era/rules/adventure/arcane_tower.luau` |
