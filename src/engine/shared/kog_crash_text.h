#ifndef ENGINE_SHARED_KOG_CRASH_TEXT_H
#define ENGINE_SHARED_KOG_CRASH_TEXT_H

#include <cstddef>

// The part of the error dialog that says where to report and what the files in the dumps folder hold
namespace KogCrashText
{
void Report(char *pBuf, size_t Size, bool HasCrashLog);
}

#endif
