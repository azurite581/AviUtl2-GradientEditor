#pragma once

#include <filesystem>
#include <string>
#include <variant>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace platform {

enum class FileDialogResult {
    Okay,
    Cancel,
    Error
};

struct OpenFileDialogResult {
    FileDialogResult result;
    std::variant<std::vector<std::filesystem::path>, std::monostate, std::wstring> value;
};

struct SaveFileDialogResult {
    FileDialogResult result;
    std::variant<std::filesystem::path, std::monostate, std::wstring> value;
};

OpenFileDialogResult openGrdFiles(HWND owner = nullptr);
SaveFileDialogResult saveGrdFile(HWND owner = nullptr);

}  // namespace platform
