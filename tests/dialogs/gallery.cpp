// Shows the editors' dialogs as their tables have them, with made-up items
// in the lists. The captions come from the installed game that HOMM3_DATA
// names; without one the controls show their ids.
//
//     dialog_gallery map|campaign [IDD_NAME | number | all | main]
//     dialog_gallery map|campaign ... --save FOLDER
//     dialog_gallery map|campaign ... --misfits
//
// A dialog closes with its buttons or Escape, and the next one opens. --save
// writes a PNG picture of each into the folder instead, which needs no
// display (SDL_VIDEODRIVER=dummy). --misfits lists the captions of the game
// that do not fit their controls, and fails if there are any. "main" is the
// main window with the menus and toolbars.
#include "CampaignEditor/Resources.h"
#include "Dialogs/Layout.h"
#include "Dialogs/MainWindow.h"
#include "Dialogs/WindowPainter.h"
#include "Editor/Resources.h"
#include "Platform/File.h"
#include "captions.h"
#include "messages.h"
#include "resourcemanager.h"
#include "textresource.h"

#include <cstdio>
#include <cstdlib>
#include <optional>

using namespace dialogs;

namespace {

struct Program {
    const Resources& resources;
    utf8::View textFile;
    const std::vector<CaptionRow>& captions;
    const std::vector<std::vector<i32>>& menus;
};

const Program kPrograms[] = {
    { kMapEditorResources, "editor.txt", kMapCaptions, kMapMenus },
    { kCampaignEditorResources, "CmpEditr.txt", kCampaignCaptions, kCampaignMenus },
};

// The editors' texts, or none.
class Texts {
public:
    Texts(const Program& program, const char* game)
    {
        if (!game || !*game)
            return;
        auto folder = utf8::Text::fromBytes(game);
        char found[4096];
        if (platform::resolvePath((folder + "/Data").c_str(), found, sizeof(found)))
            folder = utf8::Text::fromBytes(found);
        ResourceManager::SetPath(folder + "/");
        ResourceManager::SetPixelFormat(0xf800, 0x07e0, 0x001f);
        ResourceManager::t_open_errors error = ResourceManager::openErrorGeneric;
        if (!ResourceManager::Open(false, true, &error))
            throw std::runtime_error("no installed game in " + folder.bytes());
        m_text = ResourceManager::GetText(program.textFile);
    }

    bool isThere() const { return m_text != nullptr; }

    utf8::Text row(i32 index, i32 number = 1) const
    {
        utf8::Text text = m_text->GetText(index);
        for (const char* mark : { "%d", "%s" }) {
            const size_t place = text.find(utf8::View::parse(mark));
            if (place != utf8::Text::npos)
                text.replace(place, 2, mark[1] == 'd' ? utf8::Text::number(number) : "Red");
        }
        return text;
    }

private:
    const TTextResource* m_text = nullptr;
};

// From dark to light and from blue to red.
Image colorful(i32 width, i32 height)
{
    std::vector<u16> pixels;
    for (i32 y = 0; y < height; ++y)
        for (i32 x = 0; x < width; ++x)
            pixels.push_back(static_cast<u16>((x * 31 / width) << 10 | (y * 31 / height) << 5 | (31 - x * 31 / width)));
    return imageFrom15Bit(pixels.data(), width, height, width);
}

utf8::Text captionFor(const Program& program, const Texts& texts, i32 dialog, const Control* control)
{
    const i32 id = control ? control->id() : 0;
    for (const CaptionRow& row : program.captions)
        if (texts.isThere() && row.dialog == dialog && row.control == id)
            return texts.row(row.row, row.number);
    if (!control)
        return program.resources.dialog(dialog).name;
    if (!control->text().empty())
        return control->text();
    // The radio buttons of the teams stand under their numbers.
    if (texts.isThere()) {
        if (control->kind() == Kind::Text && !control->has(kFrame))
            return "(text)";
        if (control->kind() == Kind::PushButton)
            return "(button)";
        return "";
    }
    return id == IDC_STATIC || control->has(kFrame) ? "" : utf8::Text::number(id);
}

void fillItems(ItemControl& items, i32 count)
{
    static const utf8::View kNames[] = { "Archer", "Marksman", "Griffin", "Royal Griffin", "Swordsman", "Crusader",
                                          "Monk", "Zealot", "Cavalier", "Champion", "Angel", "Archangel" };
    for (i32 index = 0; index < count; ++index)
        items.add(kNames[index % 12]);
}

class GalleryDialog : public Dialog {
public:
    GalleryDialog(const Program& program, const Texts& texts, i32 id) : Dialog(program.resources.dialog(id))
    {
        setText(captionFor(program, texts, id, nullptr));
        // A panel, too, is a window of its own here.
        show();
        for (Control* control : children()) {
            control->show();
            fill(*control);
            const bool captioned = control->kind() == Kind::Text || control->kind() == Kind::Group
                                   || control->kind() == Kind::PushButton || control->kind() == Kind::CheckBox
                                   || control->kind() == Kind::RadioButton;
            if (captioned)
                control->setText(captionFor(program, texts, id, control));
        }
    }

private:
    static void fill(Control& control)
    {
        switch (control.kind()) {
        case Kind::CheckBox:
            static_cast<Button&>(control).setCheck(control.has(kThreeStates) ? 2 : control.id() % 2);
            break;
        case Kind::RadioButton:
            static_cast<Button&>(control).setCheck(control.has(kGroupStart));
            break;
        case Kind::Edit:
            control.setText(control.has(kDigits)  ? utf8::View("25")
                            : control.has(kLines) ? utf8::View("The guards of this place let nobody pass who does not carry the red key.\r\n\r\n"
                                                    "They will tell where it was seen last, for a price.")
                                                  : utf8::View("A name"));
            break;
        case Kind::Combo:
            fillItems(static_cast<Combo&>(control), 12);
            static_cast<Combo&>(control).select(3);
            break;
        case Kind::List:
        case Kind::CheckList: {
            auto& list = static_cast<List&>(control);
            fillItems(list, 24);
            list.setColumnWidth((list.rect().width - 2) / 2);
            list.select(2);
            if (control.kind() == Kind::CheckList)
                for (i32 index = 0; index < 24; index += 3)
                    static_cast<CheckList&>(control).setCheck(index, 1);
            break;
        }
        case Kind::Tree: {
            auto& tree = static_cast<Tree&>(control);
            Tree::Item* hall = tree.add(nullptr, "Village Hall");
            Tree::Item* town = tree.add(hall, "Town Hall");
            tree.add(town, "City Hall")->bold = true;
            tree.add(nullptr, "Fort")->bold = true;
            tree.add(tree.add(nullptr, "Mage Guild Level 1"), "Mage Guild Level 2");
            tree.scrollTo(tree.firstChild(town));
            tree.select(town);
            break;
        }
        case Kind::TabStrip:
            for (const char* text : { "Proposal", "Progress", "Completion" })
                static_cast<TabStrip&>(control).add(utf8::View::parse(text));
            break;
        case Kind::Table: {
            auto& table = static_cast<Table&>(control);
            table.addColumn("Name", table.innerWidth() * 2 / 3);
            table.addColumn("Location", table.innerWidth() / 3);
            for (const char* text : { "Centaur Axe", "Shield of the Dwarven Lords", "Helm of the Alabaster Unicorn" })
                table.setCell(table.insert(table.count(), utf8::View::parse(text)), 1, "Backpack");
            table.select(1);
            break;
        }
        case Kind::Slider:
        case Kind::Progress:
            static_cast<Gauge&>(control).setRange(0, 20);
            static_cast<Gauge&>(control).setPosition(8);
            break;
        case Kind::Picture:
            static_cast<Picture&>(control).setImage(colorful(58, 64));
            break;
        default:
            break;
        }
    }
};

class GalleryWindow : public MainWindow {
public:
    GalleryWindow(const Program& program, const Texts& texts) : MainWindow(program.resources.string(IDS), 128, 128)
    {
        setTitle(program.textFile);
        if (texts.isThere()) {
            size_t next = 0;
            setTexts(program, texts, menu(), next);
        }
        for (const ToolbarTemplate& shape : program.resources.toolbars) {
            Toolbar& toolbar = addToolbar(shape.id);
            i32 pictures = 0;
            for (i32 command : shape.commands) {
                pictures += command != 0;
                if (command)
                    onCommand(command, &GalleryWindow::nothing);
            }
            toolbar.setPictures(colorful(pictures * shape.pictureWidth, shape.pictureHeight));
        }
        statusBar().setText(0, "Ready");
        statusBar().addPane(120);
        statusBar().setText(statusBar().addPane(90), "72x72x2");
    }

private:
    enum { IDS = 128 };

    static void setTexts(const Program& program, const Texts& texts, Menu& menu, size_t& next)
    {
        std::vector<utf8::Text> rows;
        for (i32 row : program.menus.at(next++))
            rows.push_back(texts.row(row));
        menu.setTexts(rows);
        for (MenuItem& item : menu.items())
            if (item.submenu)
                setTexts(program, texts, *item.submenu, next);
    }

    utf8::Text prompt(i32 command) const override { return "Command " + utf8::Text::number(command); }
    utf8::Text tip(i32 command) const override { return utf8::Text::number(command); }
    void nothing() {}
};

struct Options {
    utf8::Text save;
    bool misfits = false;
};

bool save(WindowPainter& painter, Desktop& desktop, const utf8::Text& path, const Dialog* dialog)
{
    // Dear ImGui is done with a new window after a few pictures.
    for (i32 picture = 0; picture < 4; ++picture)
        desktop.refresh();
    if (painter.savePicture(path, dialog))
        return true;
    fprintf(stderr, "cannot write %s\n", path.c_str());
    return false;
}

// How many captions of the game do not fit.
i32 listMisfits(const Program& program, const Dialog& dialog, const char* name)
{
    i32 count = 0;
    for (const Misfit& misfit : misfits(dialog)) {
        const i32 id = misfit.control == &dialog ? 0 : misfit.control->id();
        for (const CaptionRow& row : program.captions)
            if (row.dialog == dialog.id() && row.control == id) {
                printf("%s %d: \"%s\" needs %d and has %d\n", name, id, misfit.text.c_str(), misfit.needed, misfit.room);
                ++count;
                break;
            }
    }
    return count;
}

i32 show(const Program& program, const Options& options, const utf8::Text& wanted)
{
    const Texts texts(program, getenv("HOMM3_DATA"));
    if (options.misfits && !texts.isThere()) {
        printf("skipped: name an installed game (HOMM3_DATA) for its captions\n");
        return 77;
    }
    const std::unique_ptr<WindowPainter> painter = openWindow("Dialogs", { 1100, 820 });
    Desktop desktop(*painter, program.resources);
    if (wanted == "main") {
        GalleryWindow window(program, texts);
        if (options.save.empty())
            window.run();
        else if (!save(*painter, desktop, options.save + "/main.png", nullptr))
            return 1;
        return 0;
    }
    i32 shown = 0;
    i32 wrong = 0;
    for (const DialogTemplate& shape : program.resources.dialogs) {
        if (wanted != "all" && wanted != shape.name && wanted != utf8::Text::number(shape.id))
            continue;
        ++shown;
        GalleryDialog dialog(program, texts, shape.id);
        if (options.misfits)
            wrong += listMisfits(program, dialog, shape.name.c_str());
        if (!options.save.empty()) {
            dialog.open();
            const auto name = language::FormatText("/%03d_", shape.id);
            const bool saved = save(*painter, desktop, options.save + name + shape.name + ".png", &dialog);
            dialog.close(IDCANCEL);
            if (!saved)
                return 1;
        } else if (!options.misfits) {
            dialog.run();
        }
    }
    if (shown == 0)
        fprintf(stderr, "there is no dialog %s\n", wanted.c_str());
    else if (!options.save.empty())
        printf("%d pictures\n", shown);
    else if (options.misfits && wrong == 0)
        printf("the captions of %d dialogs fit\n", shown);
    return shown == 0 || wrong > 0;
}

}

int main(int argc, char** argv)
{
    std::vector<utf8::Text> arguments;
    for (i32 i = 1; i < argc; ++i)
        arguments.push_back(utf8::Text::fromBytes(argv[i]));
    const Program* program = nullptr;
    utf8::Text wanted = "all";
    Options options;
    for (size_t index = 0; index < arguments.size(); ++index) {
        const utf8::Text& argument = arguments[index];
        if (index == 0)
            program = argument == "map" ? &kPrograms[0] : argument == "campaign" ? &kPrograms[1] : nullptr;
        else if (argument == "--save" && index + 1 < arguments.size())
            options.save = arguments[++index];
        else if (argument == "--misfits")
            options.misfits = true;
        else
            wanted = argument;
    }
    if (!program) {
        fprintf(stderr, "dialog_gallery map|campaign [IDD_NAME | number | all | main] [--save FOLDER] [--misfits]\n");
        return 2;
    }
    try {
        return show(*program, options, wanted);
    } catch (const std::exception& error) {
        fprintf(stderr, "dialog_gallery: %s\n", error.what());
        return 1;
    }
}
