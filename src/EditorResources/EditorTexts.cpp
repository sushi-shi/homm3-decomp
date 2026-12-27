#include "EditorResources/EditorTexts.h"

#include "TextBlocks.h"
#include "resourceptr.h"
#include "textresource.h"

#include <stdexcept>

namespace editorresources {
namespace {

std::string lineOf(const char* file, i32 line)
{
    const TResourcePtr<TTextResource> text(ResourceManager::GetText(file));
    if (!text.get())
        throw std::runtime_error(std::string(file) + " is not in the game's archives");
    if (line < 0 || line >= text->GetNumberOfStrings())
        throw std::out_of_range(std::string(file) + " has no line " + std::to_string(line));
    return text->GetText(line);
}

}

std::vector<TextBlock> placed(const std::vector<Heading>& headings)
{
    std::vector<TextBlock> blocks;
    i32 heading = 1;
    for (const Heading& each : headings) {
        blocks.push_back({ each.text, heading + 1, each.lines });
        heading += 1 + each.lines;
    }
    return blocks;
}

std::string mapEditorText(i32 line)
{
    return lineOf("editor.txt", line);
}

std::string campaignEditorText(i32 line)
{
    return lineOf("CmpEditr.txt", line);
}

}
