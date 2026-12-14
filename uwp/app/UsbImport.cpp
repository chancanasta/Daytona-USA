#include "app/UsbImport.h"

#include "core/RomStore.h"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.h>

#include <filesystem>

using namespace winrt;
using namespace winrt::Windows::Storage;

namespace dusa {

static fire_and_forget runImport(std::shared_ptr<ImportJob> job, std::wstring localDir, std::wstring overrideRoot) {
    ImportResult& result = job->result;
    bool anyDrive = false;
    StorageFile found{nullptr};
    try {
        if (!overrideRoot.empty()) {
            StorageFolder root = co_await StorageFolder::GetFolderFromPathAsync(overrideRoot);
            anyDrive = true;
            found = (co_await root.TryGetItemAsync(L"daytona.zip")).try_as<StorageFile>();
        } else {
            auto drives = co_await KnownFolders::RemovableDevices().GetFoldersAsync();
            for (auto const& drive : drives) {
                anyDrive = true;
                if (auto f = (co_await drive.TryGetItemAsync(L"daytona.zip")).try_as<StorageFile>()) { found = f; break; }
            }
        }
        if (!anyDrive) { result.outcome = ImportOutcome::NoUsb; job->done = true; co_return; }
        if (!found) { result.outcome = ImportOutcome::NotFound; job->done = true; co_return; }

        // copy off the drive first (the drive may be slow or pulled), then check and install our copy
        StorageFolder local = ApplicationData::Current().LocalFolder();
        StorageFolder importDir = co_await local.CreateFolderAsync(L"import", CreationCollisionOption::OpenIfExists);
        StorageFile copy = co_await found.CopyAsync(importDir, L"daytona.zip", NameCollisionOption::ReplaceExisting);

        co_await resume_background(); // the check reads and CRCs the whole file
        const std::string src = winrt::to_string(copy.Path());
        const std::string dest = winrt::to_string(hstring(localDir)) + "roms";
        std::error_code ec;
        std::filesystem::create_directories(dest, ec);
        result.report = installRom(src, dest);
        result.outcome = result.report.status == RomStatus::Ok ? ImportOutcome::Ok : ImportOutcome::Invalid;
        try { co_await copy.DeleteAsync(); } catch (...) {}
    } catch (...) {
        // a drive that vanished mid-copy, or access refused
        result.outcome = anyDrive ? ImportOutcome::Invalid : ImportOutcome::NoUsb;
        result.report.status = RomStatus::CopyFailed;
    }
    if (result.outcome != ImportOutcome::Ok) { // a drive pulled mid-copy leaves a partial file behind: never keep it
        std::error_code ec;
        std::filesystem::remove(std::filesystem::path(localDir) / L"import" / L"daytona.zip", ec);
    }
    job->done = true;
}

std::shared_ptr<ImportJob> importFromUsb(std::wstring localDir, std::wstring overrideRoot) {
    auto job = std::make_shared<ImportJob>();
    runImport(job, std::move(localDir), std::move(overrideRoot));
    return job;
}

} // namespace dusa
