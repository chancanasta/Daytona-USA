// Finds daytona.zip in the top folder of a USB drive and installs it into the app's local folder.
#pragma once

#include "core/RomMessages.h"

#include <winrt/Windows.Foundation.h>

#include <atomic>
#include <memory>
#include <string>

namespace dusa {

// localDir: the app's LocalState folder with a trailing separator. The ROM ends up at localDir\roms\daytona.zip.
// overrideRoot: if not empty, a folder to treat as the USB drive's top folder (the self-test uses this).
// Starts the import in the background; the caller polls job->done and then reads job->result.
struct ImportJob {
    std::atomic<bool> done{false};
    ImportResult result;
};
std::shared_ptr<ImportJob> importFromUsb(std::wstring localDir, std::wstring overrideRoot);

} // namespace dusa
