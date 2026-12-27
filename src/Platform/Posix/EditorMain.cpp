// An editor's entry: the folders of the installed game and of the player are
// found, then the editor's own EditorMain runs.
#include "Platform/Program.h"

#include "../Host.h"

i32 main(i32 argc, char** argv)
{
    if (!platform::host::startupEditor())
        return 1;
    return EditorMain({ argv + 1, argv + argc });
}
