#ifndef ENGINE_SHARED_KOG_LIMITS_H
#define ENGINE_SHARED_KOG_LIMITS_H

#include <cstdint>

// Limits on what a server may make the client keep. A server is untrusted: it announces a size and the client holds it to it.
namespace KogLimits {

// The largest map a server may announce (and the client downloads)
constexpr int32_t MAX_MAP_DOWNLOAD_SIZE = 1024 * 1024 * 1024;

// Whether a map the server announced with Announced bytes is acceptable
constexpr bool MapSizeAllowed(int32_t Announced)
{
	return Announced >= 0 && Announced <= MAX_MAP_DOWNLOAD_SIZE;
}

// Whether a chunk of Size bytes still fits after Received bytes of a map announced with Announced bytes. A server that sends
// more than it announced (an endless download) is refused; the sum is made in 64 bit so it cannot wrap.
constexpr bool MapChunkFits(int32_t Received, int32_t Size, int32_t Announced)
{
	return Received >= 0 && Size > 0 && static_cast<int64_t>(Received) + Size <= static_cast<int64_t>(Announced);
}

}

#endif
