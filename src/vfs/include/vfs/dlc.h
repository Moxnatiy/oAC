#pragma once

// DLC keys: SteamInit (acs.exe 0x1401a7950) registers a DLC's key with
// KN5IO::addDLCKey and FolderEncrypter::keys when
// SteamApps()->BIsDlcInstalled(appId) is true. The app id → key table is the
// binary's (docs/functions/acs.md). Without Steamworks, "installed" is read
// from the Steam client's manifest: a `dlcappid` under InstalledDepots.

#include <cstdint>
#include <filesystem>
#include <set>
#include <span>

namespace oac::vfs {

struct DlcKey {
    std::uint32_t appId;
    std::int32_t key;
};

// The eleven pairs in SteamInit, in the order it checks them.
std::span<const DlcKey> dlcTable();

// The keys of the DLCs listed as installed in appmanifest_244210.acf.
// An unreadable manifest gives an empty set.
std::set<std::int32_t> installedDlcKeys(const std::filesystem::path& appManifest);

// Where the manifest sits relative to the game folder
// (steamapps/common/assettocorsa → steamapps/appmanifest_244210.acf).
std::filesystem::path appManifestFor(const std::filesystem::path& gameRoot);

} // namespace oac::vfs
