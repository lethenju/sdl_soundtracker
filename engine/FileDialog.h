/**
 * @file FileDialog.h
 * @brief Platform-native "Open File" dialog.
 *
 * Provides a thin, platform-agnostic interface over the OS file picker:
 *  - macOS: NSOpenPanel (native Finder dialog, implemented in FileDialog.mm)
 *
 * The function blocks until the user confirms or cancels. Call it from the
 * main thread only (required by AppKit / Win32 UI APIs).
 *
 * Usage:
 *   auto path = showOpenFileDialog("Open MOD", {{"MOD files", {"mod"}}});
 *   if (path) loadMod(*path);
 */

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// @brief Describes one filter category shown in the file dialog.
struct FileFilter {
    std::string              description; ///< Human-readable label, e.g. "MOD files"
    std::vector<std::string> extensions;  ///< Without dots, e.g. {"mod", "s3m"}
};

/**
 * @brief Show the native OS "Open File" dialog and return the chosen path.
 *
 * @param title   Dialog window title.
 * @param filters File-type filters to present to the user. Empty = all files.
 * @return The selected file path, or std::nullopt if the user cancelled.
 */
[[nodiscard]] std::optional<std::filesystem::path> showOpenFileDialog(
    const std::string&             title   = "Open File",
    const std::vector<FileFilter>& filters = {});
