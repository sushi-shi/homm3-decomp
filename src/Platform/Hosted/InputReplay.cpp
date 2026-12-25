#include "InputReplay.h"

#include "Window.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace platform {
namespace {

// Splits a line into words; a double-quoted word may hold spaces.
bool words(const std::string& line, std::vector<std::string>& out)
{
    std::string::size_type at = 0;
    while (at < line.size()) {
        if (line[at] == ' ' || line[at] == '\t' || line[at] == '\r') {
            ++at;
            continue;
        }
        if (line[at] == '"') {
            std::string::size_type end = line.find('"', at + 1);
            if (end == std::string::npos)
                return false;
            out.push_back(line.substr(at + 1, end - at - 1));
            at = end + 1;
            continue;
        }
        std::string::size_type end = line.find_first_of(" \t\r", at);
        if (end == std::string::npos)
            end = line.size();
        out.push_back(line.substr(at, end - at));
        at = end;
    }
    return true;
}

bool number(const std::string& word, i32& value)
{
    if (word.empty())
        return false;
    char* end = nullptr;
    value = std::strtol(word.c_str(), &end, 10);
    return *end == '\0';
}

// An x of the 800x600 screen; with an r after it, one that moves with the
// screen's right edge.
bool column(std::string word, i32& value, bool& right)
{
    right = !word.empty() && word.back() == 'r';
    if (right)
        word.pop_back();
    return number(word, value);
}

}

bool parseReplay(const std::string& text, std::vector<ReplayAction>& actions,
                 std::string& error)
{
    std::istringstream input(text);
    std::string line;
    i32 lineNumber = 0;
    std::uint32_t previous = 0;
    actions.clear();
    while (std::getline(input, line)) {
        ++lineNumber;
        std::vector<std::string> parts;
        auto fail = [&](const char* why) {
            error = "line " + std::to_string(lineNumber) + ": " + why;
            return false;
        };
        if (!words(line, parts))
            return fail("unterminated quote");
        if (parts.empty() || parts[0][0] == '#')
            continue;
        if (parts.size() < 2)
            return fail("a time and an action are needed");

        i32 time;
        bool relative = parts[0][0] == '+';
        if (!number(relative ? parts[0].substr(1) : parts[0], time) || time < 0)
            return fail("the time is not a number of milliseconds");
        std::uint32_t at = relative ? previous + static_cast<std::uint32_t>(time)
                                    : static_cast<std::uint32_t>(time);
        if (at < previous)
            return fail("the time goes backwards");
        previous = at;

        const std::string& verb = parts[1];
        ReplayAction action;
        action.time = at;
        action.line = lineNumber;
        auto point = [&](ReplayAction::Kind kind) {
            i32 x;
            i32 y;
            if (parts.size() != 4 || !column(parts[2], x, action.fromRight) || !number(parts[3], y))
                return fail("expected x and y");
            action.kind = kind;
            action.x = static_cast<i32>(x);
            action.y = static_cast<i32>(y);
            actions.push_back(action);
            return true;
        };
        auto named = [&](ReplayAction::Kind kind) {
            if (parts.size() != 3)
                return fail("expected one name");
            action.kind = kind;
            action.name = parts[2];
            actions.push_back(action);
            return true;
        };
        bool ok;
        if (verb == "move")
            ok = point(ReplayAction::Kind::Move);
        else if (verb == "left-down")
            ok = point(ReplayAction::Kind::LeftDown);
        else if (verb == "left-up")
            ok = point(ReplayAction::Kind::LeftUp);
        else if (verb == "right-down")
            ok = point(ReplayAction::Kind::RightDown);
        else if (verb == "right-up")
            ok = point(ReplayAction::Kind::RightUp);
        else if (verb == "click")
            ok = point(ReplayAction::Kind::LeftDown) && point(ReplayAction::Kind::LeftUp);
        else if (verb == "key-down") {
            if (parts.size() == 4) {
                char* end = nullptr;
                const std::string& typed = parts[3];
                if (typed.compare(0, 2, "U+") != 0 || typed.size() < 3)
                    return fail("a typed character is U+ and its number in hexadecimal");
                action.typed = static_cast<std::uint32_t>(std::strtoul(typed.c_str() + 2, &end, 16));
                if (*end != '\0' || action.typed > 0x10ffff)
                    return fail("a typed character is U+ and its number in hexadecimal");
                parts.pop_back();
            }
            ok = named(ReplayAction::Kind::KeyDown);
        }
        else if (verb == "key-up")
            ok = named(ReplayAction::Kind::KeyUp);
        else if (verb == "key")
            ok = named(ReplayAction::Kind::KeyDown) && named(ReplayAction::Kind::KeyUp);
        else if (verb == "scroll-start")
            ok = point(ReplayAction::Kind::ScrollStart);
        else if (verb == "scroll")
            ok = point(ReplayAction::Kind::Scroll);
        else if (verb == "scroll-end") {
            if (parts.size() != 2)
                return fail("scroll-end takes nothing");
            action.kind = ReplayAction::Kind::ScrollEnd;
            actions.push_back(action);
            ok = true;
        }
        else if (verb == "zoom" || verb == "scale") {
            i32 steps = 0;
            if (parts.size() != 5 || !number(parts[4], steps))
                return fail("zoom and scale take x, y and steps");
            action.steps = static_cast<i32>(steps);
            parts.pop_back();
            ok = point(verb == "zoom" ? ReplayAction::Kind::Zoom : ReplayAction::Kind::Scale);
        }
        else if (verb == "gamepad") {
            if (parts.size() != 3 || (parts[2] != "none" && parts[2] != "rests" && parts[2] != "leads"))
                return fail("gamepad takes none, rests or leads");
            ok = named(ReplayAction::Kind::Gamepad);
        }
        else if (verb == "screen") {
            i32 width = 0;
            if (parts.size() != 3 || !number(parts[2], width) || width < window::kGameWidth
                || width > window::kGameWidth + 2 * window::kMostMargin)
                return fail("screen takes a width from 800 to 1400");
            action.kind = ReplayAction::Kind::Screen;
            action.steps = width;
            actions.push_back(action);
            ok = true;
        }
        else if (verb == "lead") {
            if (parts.size() != 3 || (parts[2] != "focus" && parts[2] != "pointer"))
                return fail("lead takes focus or pointer");
            ok = named(ReplayAction::Kind::Lead);
        }
        else if (verb == "shot")
            ok = named(ReplayAction::Kind::Shot);
        else if (verb == "close") {
            if (parts.size() != 2)
                return fail("close takes nothing");
            action.kind = ReplayAction::Kind::Close;
            actions.push_back(action);
            ok = true;
        } else if (verb == "exit") {
            i32 status = 0;
            if (parts.size() > 3 || (parts.size() == 3 && !number(parts[2], status)))
                return fail("exit takes an optional status");
            action.kind = ReplayAction::Kind::Exit;
            action.status = static_cast<i32>(status);
            actions.push_back(action);
            ok = true;
        } else if (verb == "focus-lost" || verb == "focus-gained" || verb == "minimize"
                   || verb == "restore") {
            if (parts.size() != 2)
                return fail("this action takes nothing");
            action.kind = verb == "focus-lost" ? ReplayAction::Kind::FocusLost
                : verb == "focus-gained"       ? ReplayAction::Kind::FocusGained
                : verb == "minimize"           ? ReplayAction::Kind::Minimize
                                               : ReplayAction::Kind::Restore;
            actions.push_back(action);
            ok = true;
        } else if (verb == "advance") {
            i32 amount = 0;
            if (parts.size() != 3 || !number(parts[2], amount) || amount < 0)
                return fail("advance takes milliseconds");
            action.kind = ReplayAction::Kind::Advance;
            action.seconds = amount;
            actions.push_back(action);
            ok = true;
        } else if (verb == "date") {
            char* end = nullptr;
            if (parts.size() != 3 || parts[2].empty())
                return fail("date takes seconds since 1970");
            action.seconds = std::strtoll(parts[2].c_str(), &end, 10);
            if (*end != '\0' || action.seconds < 0)
                return fail("date takes seconds since 1970");
            if (at != 0)
                return fail("the date belongs at time 0");
            action.kind = ReplayAction::Kind::Date;
            actions.push_back(action);
            ok = true;
        } else
            return fail("unknown action");
        if (!ok)
            return false;
    }
    return true;
}

std::string formatAction(const ReplayAction& action)
{
    std::string line = std::to_string(action.time) + ' ';
    auto point = [&](const char* verb) {
        return line + verb + ' ' + std::to_string(action.x) + (action.fromRight ? "r " : " ") + std::to_string(action.y);
    };
    auto named = [&](const char* verb) {
        bool quote = action.name.find_first_of(" \t") != std::string::npos;
        return line + verb + ' ' + (quote ? '"' + action.name + '"' : action.name);
    };
    switch (action.kind) {
    case ReplayAction::Kind::Move:
        return point("move");
    case ReplayAction::Kind::LeftDown:
        return point("left-down");
    case ReplayAction::Kind::LeftUp:
        return point("left-up");
    case ReplayAction::Kind::RightDown:
        return point("right-down");
    case ReplayAction::Kind::RightUp:
        return point("right-up");
    case ReplayAction::Kind::KeyDown:
    {
        char typed[16] = "";
        if (action.typed)
            std::snprintf(typed, sizeof(typed), " U+%04X", static_cast<u32>(action.typed));
        return named("key-down") + typed;
    }
    case ReplayAction::Kind::KeyUp:
        return named("key-up");
    case ReplayAction::Kind::ScrollStart:
        return point("scroll-start");
    case ReplayAction::Kind::Scroll:
        return point("scroll");
    case ReplayAction::Kind::ScrollEnd:
        return line + "scroll-end";
    case ReplayAction::Kind::Zoom:
        return point("zoom") + ' ' + std::to_string(action.steps);
    case ReplayAction::Kind::Scale:
        return point("scale") + ' ' + std::to_string(action.steps);
    case ReplayAction::Kind::Gamepad:
        return named("gamepad");
    case ReplayAction::Kind::Screen:
        return line + "screen " + std::to_string(action.steps);
    case ReplayAction::Kind::Lead:
        return named("lead");
    case ReplayAction::Kind::Shot:
        return named("shot");
    case ReplayAction::Kind::Close:
        return line + "close";
    case ReplayAction::Kind::Exit:
        return line + "exit " + std::to_string(action.status);
    case ReplayAction::Kind::FocusLost:
        return line + "focus-lost";
    case ReplayAction::Kind::FocusGained:
        return line + "focus-gained";
    case ReplayAction::Kind::Minimize:
        return line + "minimize";
    case ReplayAction::Kind::Restore:
        return line + "restore";
    case ReplayAction::Kind::Advance:
        return line + "advance " + std::to_string(action.seconds);
    case ReplayAction::Kind::Date:
        return line + "date " + std::to_string(action.seconds);
    }
    return line;
}

}
