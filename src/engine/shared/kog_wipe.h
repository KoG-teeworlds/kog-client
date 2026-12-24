#ifndef ENGINE_SHARED_KOG_WIPE_H
#define ENGINE_SHARED_KOG_WIPE_H

#include <cstddef>

namespace KogLogin {

// Overwrite secret bytes with zeros in a way that the optimizer keeps
void Wipe(void *pData, size_t Size);

} // namespace KogLogin

#endif
