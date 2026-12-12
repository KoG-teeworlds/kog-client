#ifndef ENGINE_SHARED_SIPHASH_H
#define ENGINE_SHARED_SIPHASH_H

#include <cstddef>
#include <cstdint>

// SipHash-2-4 (Aumasson, Bernstein) with a 128 bit key. The packet filter of the node (xdp/) computes the
// same function; both are tested against the published vectors (docs/XDP-CHALLENGE.md, 2.4).
uint64_t siphash24(const unsigned char (&aKey)[16], const unsigned char *pData, size_t Size);

// Overwrites memory in a way the compiler may not remove. For keys.
void secure_wipe(void *pData, size_t Size);

#endif
