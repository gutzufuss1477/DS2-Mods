#include "../src/entry_status.hpp"

constexpr bool equal(const char* left, const char* right) {
    while (*left && *left == *right) {
        ++left;
        ++right;
    }
    return *left == *right;
}

// Any unconfirmed post-write step requires a restart, including a failed
// protection restore after both the byte check and cache flush succeeded.
static_assert(status_after_write(true,  true,  true)  == EntryStatus::active);
static_assert(status_after_write(true,  true,  false) == EntryStatus::restart_required);
static_assert(status_after_write(true,  false, true)  == EntryStatus::restart_required);
static_assert(status_after_write(true,  false, false) == EntryStatus::restart_required);
static_assert(status_after_write(false, true,  true)  == EntryStatus::restart_required);
static_assert(status_after_write(false, true,  false) == EntryStatus::restart_required);
static_assert(status_after_write(false, false, true)  == EntryStatus::restart_required);
static_assert(status_after_write(false, false, false) == EntryStatus::restart_required);

static_assert(equal(entry_status_message(EntryStatus::active), "status=ACTIVE\r\n"));
static_assert(equal(entry_status_message(EntryStatus::unchanged), "status=ENTRY_PATCH_FAILED\r\n"));
static_assert(equal(entry_status_message(EntryStatus::restart_required),
                    "status=RESTART_REQUIRED\r\n"
                    "Game memory was changed and the final state could not be verified. "
                    "Exit the game before continuing.\r\n"));
static_assert(static_cast<unsigned>(EntryStatus::active) == 0);
static_assert(static_cast<unsigned>(EntryStatus::restart_required) != 0);
static_assert(static_cast<unsigned>(EntryStatus::restart_required) !=
              static_cast<unsigned>(EntryStatus::unchanged));

static_assert(entry_warning(EntryStatus::active) == nullptr);
static_assert(entry_warning(EntryStatus::unchanged) != nullptr);
static_assert(entry_warning(EntryStatus::restart_required) != nullptr);
