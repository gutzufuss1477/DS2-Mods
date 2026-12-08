#pragma once

enum class EntryStatus : unsigned {
    active = 0,
    unchanged = 4,
    restart_required = 5
};

constexpr EntryStatus status_after_write(bool bytes_verified, bool cache_flushed,
                                         bool protection_restored) {
    return bytes_verified && cache_flushed && protection_restored
        ? EntryStatus::active
        : EntryStatus::restart_required;
}

constexpr const char* entry_status_message(EntryStatus status) {
    switch (status) {
    case EntryStatus::unchanged:
        return "status=ENTRY_PATCH_FAILED\r\n";
    case EntryStatus::active:
        return "status=ACTIVE\r\n";
    case EntryStatus::restart_required:
        return "status=RESTART_REQUIRED\r\n"
               "Game memory was changed and the final state could not be verified. "
               "Exit the game before continuing.\r\n";
    }
    return "status=UNKNOWN\r\n";
}

// Shown directly by the initialization worker even if file diagnostics are off.
constexpr const wchar_t* entry_warning(EntryStatus status) {
    switch (status) {
    case EntryStatus::restart_required:
        return L"Beach Jump could not verify its changes. Exit the game and restart before continuing.";
    case EntryStatus::unchanged:
        return L"Beach Jump activation failed. Restart before using Beach Jump.";
    default:
        return nullptr;
    }
}
