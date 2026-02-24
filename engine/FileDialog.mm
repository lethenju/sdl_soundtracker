/**
 * @file FileDialog.mm
 * @brief macOS implementation of showOpenFileDialog() using NSOpenPanel.
 *
 * This translation unit must be compiled as Objective-C++ (.mm extension).
 * CMake handles this automatically because of the file extension.
 *
 * Thread safety: NSOpenPanel's runModal must be called from the main thread,
 * which is guaranteed because TrackerApp::update() runs on the main thread.
 */

#include "engine/FileDialog.h"

#import <AppKit/AppKit.h>

std::optional<std::filesystem::path> showOpenFileDialog(
    const std::string&             title,
    const std::vector<FileFilter>& filters)
{
    NSOpenPanel* panel           = [NSOpenPanel openPanel];
    panel.title                  = [NSString stringWithUTF8String:title.c_str()];
    panel.canChooseFiles          = YES;
    panel.canChooseDirectories    = NO;
    panel.allowsMultipleSelection = NO;
    panel.canCreateDirectories    = NO;

    // Build the list of allowed file extensions from all supplied filters.
    // On macOS < 12 we use the (deprecated) allowedFileTypes property;
    // the compiler warning is suppressed because it is the only API that
    // works uniformly across the target OS range.
    if (!filters.empty()) {
        NSMutableArray<NSString*>* types = [NSMutableArray array];
        for (const auto& f : filters) {
            for (const auto& ext : f.extensions) {
                [types addObject:[NSString stringWithUTF8String:ext.c_str()]];
            }
        }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        panel.allowedFileTypes = types;
#pragma clang diagnostic pop
    }

    if ([panel runModal] == NSModalResponseOK) {
        NSURL* url = panel.URL;
        if (url != nil && url.fileURL) {
            return std::filesystem::path(url.path.UTF8String);
        }
    }

    return std::nullopt;
}
