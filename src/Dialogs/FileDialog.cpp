#include "Dialogs/FileDialog.h"
#include "Platform/Utf8.h"

#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

namespace dialogs {
namespace {

namespace fs = std::filesystem;

utf8::Text filenameOf(const fs::path& path)
{
    return utf8::Text::fromBytes(path.filename().u8string());
}

enum { kFolderId = 0x3030, kListId, kNameId, kFilterId, kComputerId };

const ControlTemplate kControls[] = {
    { Kind::Text, kFolderId, { 7, 7, 236, 8 }, 0, "" },
    { Kind::List, kListId, { 7, 18, 236, 118 }, 0, "" },
    { Kind::Edit, kNameId, { 7, 141, 236, 14 }, 0, "" },
    { Kind::Combo, kFilterId, { 7, 159, 236, 60 }, 0, "" },
    { Kind::PushButton, kComputerId, { 7, 178, 95, 14 }, 0, "" },
    { Kind::PushButton, IDOK, { 125, 178, 57, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 186, 178, 57, 14 }, 0, "" },
};
const DialogTemplate kShape = { 0, "FileDialog", 250, 199, 0, "", kControls };

bool isFolder(const fs::path& path)
{
    std::error_code error;
    return fs::is_directory(path, error);
}

// "/home/gem/" as "/home/gem", whose parent is another folder.
fs::path withoutEnd(const fs::path& folder)
{
    return folder.has_filename() || !folder.has_relative_path() ? folder : folder.parent_path();
}

bool isThere(const fs::path& path)
{
    std::error_code error;
    return fs::exists(path, error);
}

bool hasExtension(const utf8::Text& name, const utf8::Text& extension)
{
    if (extension.empty())
        return true;
    const auto dot = name.rfind('.');
    return dot != utf8::Text::npos && utf8::Text::lowerAscii(utf8::View(name).suffix(dot + 1))
        == utf8::Text::lowerAscii(extension);
}

// The name with the first filter's extension if it ends in another or in none:
// "Part 1. Dawn" has a dot, too.
fs::path completed(fs::path path, const FileQuestion& question)
{
    if (question.purpose == FileQuestion::Purpose::Save && !question.filters.empty()
        && !hasExtension(filenameOf(path), question.filters.front().extension))
        path += fs::u8path(("." + question.filters.front().extension).bytes());
    return path;
}

utf8::Text filledIn(const utf8::Text& sentence, const fs::path& path)
{
    const size_t place = sentence.find("%s");
    if (place == utf8::Text::npos)
        return sentence;
    return sentence.substr(0, place) + shownPath(utf8::Text::fromBytes(path.u8string())) + sentence.substr(place + 2);
}

// Nothing that the player sees. While it runs, the system's dialog has the
// program to itself.
class Waiting : public Dialog {
public:
    explicit Waiting(const FileQuestion& question) : Dialog(kEmptyPanel), m_question(question) {}

    FileAnswer ask()
    {
        const bool shown = Desktop::current().painter().showFileDialog(m_question, [this](const FileAnswer& answer) {
            m_answer = answer;
            close(IDOK);
        });
        if (shown)
            run();
        return m_answer;
    }

    void onCancel() override {}

private:
    const FileQuestion& m_question;
    FileAnswer m_answer;
};

bool mayReplace(const fs::path& path, const utf8::Text& title)
{
    return messageBox(filledIn(Desktop::current().words().replace, path), title, Buttons::YesNo, Sign::Warning) == IDYES;
}

class FileDialog : public Dialog {
public:
    explicit FileDialog(const FileQuestion& question)
        : Dialog(kShape), m_question(question), m_folder(withoutEnd(fs::u8path(question.folder.bytes())))
    {
        onSelect(kListId, &FileDialog::onItem);
        onDoubleClick(kListId, &FileDialog::onOK);
        onChange(kNameId, &FileDialog::onName);
        onSelect(kFilterId, &FileDialog::fill);
        onClick(kComputerId, &FileDialog::onComputer);
        for (const FileQuestion::Place& place : question.places)
            m_places.push_back(withoutEnd(fs::u8path(place.folder.bytes())));
    }

    const fs::path& path() const { return m_path; }

    void onInit() override
    {
        setText(m_question.title);
        control(IDOK).setText(Desktop::current().words().ok);
        control(IDCANCEL).setText(Desktop::current().words().cancel);
        control(kComputerId).setText(isToOpen() ? Desktop::current().words().fromComputer : Desktop::current().words().toComputer);
        control(kComputerId).show(isInPage());
        for (const FileFilter& filter : m_question.filters)
            m_filter.add(filter.text);
        m_filter.select(0);
        m_filter.show(!m_question.filters.empty());
        m_name.setText(m_question.name);
        fill();
        m_name.focus();
    }

    void onOK() override
    {
        const fs::path typed = fs::u8path(m_name.text().bytes());
        const fs::path path = !m_item.empty() ? m_item : typed.empty() ? fs::path() : m_folder / typed;
        if (path.empty())
            return;
        if (isFolder(path)) {
            if (m_item.empty())
                m_name.setText("");
            enter(path);
            return;
        }
        const fs::path chosen = completed(path.lexically_normal(), m_question);
        if (isToOpen() && !isThere(chosen)) {
            messageBox(filledIn(Desktop::current().words().notThere, chosen), m_question.title, Buttons::OK, Sign::Warning);
            return;
        }
        if (!isToOpen() && isThere(chosen) && !mayReplace(chosen, m_question.title))
            return;
        m_path = chosen;
        close(IDOK);
    }

    void onFileDropped(const utf8::Text& path) override
    {
        if (!isToOpen())
            return;
        if (const std::optional<utf8::Text> own = ownFile(path, m_question.ownFolder())) {
            m_path = fs::u8path(own->bytes());
            close(IDOK);
        }
    }

private:
    bool isToOpen() const { return m_question.purpose == FileQuestion::Purpose::Open; }
    static bool isInPage() { return Desktop::current().painter().isInPage(); }

    void onComputer()
    {
        if (isToOpen()) {
            Desktop::current().painter().askComputer(m_question.filters.front().extension);
            return;
        }
        onOK();
        Desktop::current().setFileToSend(utf8::Text::fromBytes(m_path.u8string()));
    }

    // The place that the folder is, or nullptr.
    const FileQuestion::Place* place(const fs::path& folder) const
    {
        const auto found = std::find(m_places.begin(), m_places.end(), folder);
        return found == m_places.end() ? nullptr : &m_question.places[static_cast<size_t>(found - m_places.begin())];
    }

    void enter(const fs::path& folder)
    {
        m_folder = withoutEnd(folder.lexically_normal());
        fill();
    }

    // The folder above, the other places, the folders, and then the files. In a
    // page nothing of the player's is above a place.
    void fill()
    {
        const bool isTop = isInPage() && place(m_folder);
        control(kFolderId).setText(isTop ? place(m_folder)->name : utf8::Text::fromBytes(m_folder.u8string()));
        m_items.clear();
        m_item.clear();
        std::vector<fs::path> folders;
        std::vector<fs::path> files;
        const utf8::Text extension =
            m_question.filters.empty() ? "" : m_question.filters[static_cast<size_t>(m_filter.selected())].extension;
        std::error_code error;
        for (fs::directory_iterator at(m_folder, error), end; !error && at != end; at.increment(error)) {
            const auto bytes = at->path().filename().u8string();
            const auto name = utf8::View::parse(bytes.c_str());
            if (!name || name.startsWith("."))
                continue;
            if (isFolder(at->path()))
                folders.push_back(at->path());
            else if (hasExtension(name, extension))
                files.push_back(at->path());
        }
        for (std::vector<fs::path>* paths : { &folders, &files })
            std::sort(paths->begin(), paths->end(), [](const fs::path& left, const fs::path& right) {
                return comesBefore(filenameOf(left), filenameOf(right));
            });
        m_list.clear();
        if (m_folder.has_relative_path() && !isTop) {
            m_list.add("[..]");
            m_items.push_back(m_folder.parent_path());
        }
        for (const fs::path& other : m_places) {
            if (other == m_folder)
                continue;
            m_list.add("[" + place(other)->name + "]");
            m_items.push_back(other);
        }
        for (const fs::path& folder : folders) {
            m_list.add("[" + filenameOf(folder) + "]");
            m_items.push_back(folder);
        }
        for (const fs::path& file : files) {
            m_list.add(filenameOf(file));
            m_items.push_back(file);
        }
    }

    void onItem()
    {
        const fs::path& item = m_items[static_cast<size_t>(m_list.selected())];
        if (!isFolder(item))
            m_name.setText(m_list.itemText(m_list.selected()));
        m_item = item;
    }

    void onName() { m_item.clear(); }

    const FileQuestion& m_question;
    // The folders of the question's places.
    std::vector<fs::path> m_places;
    fs::path m_folder;
    fs::path m_path;
    std::vector<fs::path> m_items;
    // Use the selection until the player types a name.
    fs::path m_item;
    List& m_list = get<List>(kListId);
    Edit& m_name = get<Edit>(kNameId);
    Combo& m_filter = get<Combo>(kFilterId);
};

}

FileFilter filterOf(const utf8::Text& text)
{
    const size_t end = text.rfind('\n');
    return { text.substr(0, end), text.substr(end + 2) };
}

utf8::Text shownPath(const utf8::Text& path)
{
    const bool isInPage = Desktop::current().painter().isInPage();
    return isInPage ? filenameOf(fs::u8path(path.bytes())) : path;
}

std::optional<utf8::Text> askForFile(const FileQuestion& question)
{
    Desktop::current().setFileToSend("");
    for (;;) {
        const FileAnswer answer = Waiting(question).ask();
        if (answer.result == FileAnswer::Result::Cancelled)
            return std::nullopt;
        if (answer.result == FileAnswer::Result::NoDialog)
            break;
        // The system's dialog asked about the name as it was typed.
        const fs::path typed = fs::u8path(answer.path.bytes());
        const fs::path path = completed(typed, question);
        if (path == typed || !isThere(path) || mayReplace(path, question.title))
            return utf8::Text::fromBytes(path.u8string());
    }
    FileDialog dialog(question);
    if (dialog.run() != IDOK)
        return std::nullopt;
    return utf8::Text::fromBytes(dialog.path().u8string());
}

void fileWritten(const utf8::Text& path)
{
    Desktop& desktop = Desktop::current();
    if (desktop.fileToSend() != path)
        return;
    desktop.setFileToSend("");
    desktop.painter().sendToComputer(path);
}

std::optional<utf8::Text> ownFile(const utf8::Text& path, const utf8::Text& folder)
{
    if (!Desktop::current().painter().isInPage())
        return path;
    const fs::path file = fs::u8path(path.bytes());
    const fs::path own = fs::u8path(folder.bytes()) / file.filename();
    if (isThere(own)) {
        if (!mayReplace(own, filenameOf(file)))
            return std::nullopt;
        Desktop::current().setReplacedFile(utf8::Text::fromBytes(own.u8string()));
    }
    fs::create_directories(own.parent_path());
    fs::copy_file(file, own, fs::copy_options::overwrite_existing);
    return utf8::Text::fromBytes(own.u8string());
}

bool wasReplaced(const utf8::Text& path)
{
    Desktop& desktop = Desktop::current();
    if (desktop.replacedFile() != path)
        return false;
    desktop.setReplacedFile("");
    return true;
}

}
