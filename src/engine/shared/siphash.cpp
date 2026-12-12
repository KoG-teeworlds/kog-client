#include "siphash.h"

static inline uint64_t Rotl(uint64_t X, int B)
{
	return (X << B) | (X >> (64 - B));
}

static inline uint64_t ReadLe64(const unsigned char *p)
{
	uint64_t V = 0;
	for(int i = 7; i >= 0; i--)
		V = (V << 8) | p[i];
	return V;
}

#define SIP_ROUND \
	do \
	{ \
		v0 += v1; \
		v1 = Rotl(v1, 13); \
		v1 ^= v0; \
		v0 = Rotl(v0, 32); \
		v2 += v3; \
		v3 = Rotl(v3, 16); \
		v3 ^= v2; \
		v0 += v3; \
		v3 = Rotl(v3, 21); \
		v3 ^= v0; \
		v2 += v1; \
		v1 = Rotl(v1, 17); \
		v1 ^= v2; \
		v2 = Rotl(v2, 32); \
	} while(0)

uint64_t siphash24(const unsigned char (&aKey)[16], const unsigned char *pData, size_t Size)
{
	const uint64_t k0 = ReadLe64(aKey);
	const uint64_t k1 = ReadLe64(aKey + 8);
	uint64_t v0 = 0x736f6d6570736575ULL ^ k0;
	uint64_t v1 = 0x646f72616e646f6dULL ^ k1;
	uint64_t v2 = 0x6c7967656e657261ULL ^ k0;
	uint64_t v3 = 0x7465646279746573ULL ^ k1;

	const unsigned char *pEnd = pData + (Size - Size % 8);
	for(; pData != pEnd; pData += 8)
	{
		const uint64_t M = ReadLe64(pData);
		v3 ^= M;
		SIP_ROUND;
		SIP_ROUND;
		v0 ^= M;
	}

	uint64_t B = (uint64_t)Size << 56;
	for(size_t i = 0; i < Size % 8; i++)
		B |= (uint64_t)pData[i] << (8 * i);
	v3 ^= B;
	SIP_ROUND;
	SIP_ROUND;
	v0 ^= B;

	v2 ^= 0xff;
	SIP_ROUND;
	SIP_ROUND;
	SIP_ROUND;
	SIP_ROUND;
	return v0 ^ v1 ^ v2 ^ v3;
}

void secure_wipe(void *pData, size_t Size)
{
	volatile unsigned char *p = static_cast<volatile unsigned char *>(pData);
	while(Size--)
		*p++ = 0;
}
