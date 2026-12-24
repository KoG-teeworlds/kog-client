#ifndef ENGINE_SHARED_KOG_ATOMIC_WRITE_H
#define ENGINE_SHARED_KOG_ATOMIC_WRITE_H

#include <cstddef>

class IStorage;

// Replaces a file in the save folder in one step: the data goes to a file next to it, is checked and synced, then renamed
// over the target. A crash or a full disk leaves the old file whole, not an empty one (the directory is not synced, so after a power loss the old file may still be the one that is there). This is for the files that hold an
// anti-rollback anchor, where an empty file would take back a sequence number.
[[nodiscard]] bool KogAtomicWrite(IStorage *pStorage, const char *pName, const void *pData, size_t Size);

#endif
