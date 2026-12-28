#pragma once
#include <windows.h>

namespace roads {
enum class Setting { invalid, disabled, enabled };
enum class Status { unsupported, conflict, failed, critical, active };

Setting setting(const wchar_t* ini);
bool matchesBuild(const wchar_t* path);
Status apply(BYTE* image, decltype(&FlushInstructionCache) flushCache = FlushInstructionCache);
} // namespace roads
