// What the dialogs, the text import and the validation do with texts.
#ifndef HOMM3_EDITOR_STRINGUTIL_H
#define HOMM3_EDITOR_STRINGUTIL_H

#include <string>

// True when text is empty or holds only white space.
bool _isspace(const std::string& text);

// Replaces every from in text by to, from the left to the right. An edit of
// several lines ends them with "\r\n", a map with "\n".
void replaceAll(std::string& text, const std::string& from, const std::string& to);

#endif
