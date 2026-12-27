#include "Dialogs/FileDialog.h"

#include "Dialogs/Desktop.h"

#include <filesystem>

namespace dialogs {
namespace {

namespace fs = std::filesystem;

enum { kPathEdit = 1000 };

//     +-----------------------------------------+
//     | File                                    |
//     | [/home/player/maps/new.h3m            ] |
//     |                          [ OK ][Cancel] |
//     +-----------------------------------------+
const ControlTemplate kPathControls[] = {
    { Kind::Edit, kPathEdit, { 7, 7, 286, 12 }, 0, "" },
    { Kind::PushButton, IDOK, { 189, 27, 50, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 243, 27, 50, 14 }, 0, "" },
};
const DialogTemplate kPathDialog = { 0, "kPathDialog", 300, 48, 0, "", kPathControls };

class PathDialog : public Dialog {
public:
    explicit PathDialog(const FileQuestion& question) : Dialog(kPathDialog), m_path(question.start)
    {
        setText(question.title);
        bindText(kPathEdit, m_path);
        control(IDOK).setText(Desktop::current().words().ok);
        control(IDCANCEL).setText(Desktop::current().words().cancel);
    }

    const std::string& path() const { return m_path; }

private:
    std::string m_path;
};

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
    FileAnswer m_answer{ FileAnswer::Result::NoDialog, {} };
};

FileAnswer askForPath(const FileQuestion& question)
{
    PathDialog dialog(question);
    if (dialog.run() != IDOK || dialog.path().empty())
        return { FileAnswer::Result::Cancelled, {} };
    return { FileAnswer::Result::Chosen, dialog.path() };
}

}

std::optional<std::string> askForFile(const FileQuestion& question)
{
    FileAnswer answer = Waiting(question).ask();
    const bool typed = answer.result == FileAnswer::Result::NoDialog;
    if (typed)
        answer = askForPath(question);
    if (answer.result != FileAnswer::Result::Chosen)
        return std::nullopt;
    fs::path path(answer.path);
    if (question.purpose == FileQuestion::Purpose::Open)
        return path.string();
    // The system's dialog has asked about the name that the player gave it.
    const bool asked = !typed && path.has_extension();
    if (!path.has_extension())
        path += "." + question.kind.extension;
    std::error_code error;
    if (!asked && fs::exists(path, error)
        && messageBox(path.filename().string() + " already exists.\nDo you want to replace it?", question.title,
                      Buttons::YesNo, Sign::Warning)
               != IDYES)
        return std::nullopt;
    return path.string();
}

}
