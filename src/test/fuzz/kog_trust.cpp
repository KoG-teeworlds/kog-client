// Fuzz target: what a server's login challenge and the trust list file can make the certificate code read. The anchors
// are fixed throwaway keys, so a signature never verifies: this finds crashes and bad reads in the parsers, not
// acceptance logic (the unit tests have the signed vectors).
#include <engine/shared/kog_trust.h>

#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size < 1 || Size > 2 * KogTrust::MAX_BUNDLE_SIZE)
		return 0;
	static const char *const ANCHORS[] = {"0101010101010101010101010101010101010101010101010101010101010101", "", "zz"};
	static const KogTrust::SAnchors s_Anchors = KogTrust::AnchorsFromHex(ANCHORS, 3);
	const uint8_t *pBody = pData + 1;
	const size_t BodySize = Size - 1;
	const uint64_t Now = 1800000000;

	switch(pData[0] % 4)
	{
	case 0:
	{
		KogTrust::SCert Cert;
		size_t Used = 0;
		if(KogTrust::ParseCert(pBody, BodySize, &Cert, &Used) && Used > BodySize)
			__builtin_trap();
		break;
	}
	case 1:
	{
		KogTrust::SCert Server;
		KogTrust::VerifyChain(s_Anchors, pBody, BodySize, Now, &Server);
		const uint8_t *pLeaf = nullptr;
		size_t LeafSize = 0;
		if(KogTrust::LeafCert(pBody, BodySize, &pLeaf, &LeafSize) && (pLeaf < pBody || pLeaf + LeafSize > pBody + BodySize))
			__builtin_trap();
		break;
	}
	case 2:
	{
		const std::string File(reinterpret_cast<const char *>(pBody), BodySize);
		KogTrust::SBundle Bundle;
		KogTrust::ParseBundle(s_Anchors, "production", File.c_str(), File.size(), Now, 0, &Bundle);
		break;
	}
	default:
	{
		uint8_t aOut[KogTrust::MAX_BUNDLE_SIZE];
		const int Length = KogTrust::Base64Decode(aOut, sizeof(aOut), reinterpret_cast<const char *>(pBody), BodySize);
		if(Length > static_cast<int>(sizeof(aOut)))
			__builtin_trap();
		break;
	}
	}
	return 0;
}
