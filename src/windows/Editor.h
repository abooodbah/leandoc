#pragma once

#include <windows.h>

#include <string>

#include "EditorChoice.h"

namespace leandoc::windows_host {

// Looks for Word, LibreOffice, and the default .docx handler. The web editor
// is the one the reader chose in Settings, used only when none is found.
EditorChoice ResolveEditor(settings::WebEditor webEditor = settings::WebEditor::Word);

enum class LaunchResult { Started, OpenedWeb, Failed };

// Starts the chosen editor on `path` with CreateProcessW and a quoted argument
// vector. The web editor opens in the browser through ShellExecuteW.
LaunchResult LaunchEditor(const EditorChoice& choice, const std::wstring& path);

}  // namespace leandoc::windows_host
