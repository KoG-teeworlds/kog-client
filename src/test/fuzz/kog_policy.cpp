// Fuzz target: what a signed client policy document can make the client read. Three views of the same input (docs/FUZZING.md):
// the strict reader alone, a whole document against the root of the protocol vector (so a mutated copy of a vector document
// mostly stops at the signature), and the bytes as the payload of a document that is signed here with throwaway keys, which is
// the only way to get past the signature and reach the checks of the record fields and the caps.
#include <base/hash.h>

#include <engine/external/monocypher/monocypher-ed25519.h>
#include <engine/shared/kog_policy_doc.h>
#include <engine/shared/kog_policy_json.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {

std::string Base64(const uint8_t *pData, size_t Size)
{
	static const char s_aAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string Out;
	for(size_t i = 0; i < Size; i += 3)
	{
		const uint32_t A = pData[i], B = i + 1 < Size ? pData[i + 1] : 0, C = i + 2 < Size ? pData[i + 2] : 0;
		const uint32_t Triple = (A << 16) | (B << 8) | C;
		Out.push_back(s_aAlphabet[(Triple >> 18) & 63]);
		Out.push_back(s_aAlphabet[(Triple >> 12) & 63]);
		Out.push_back(i + 1 < Size ? s_aAlphabet[(Triple >> 6) & 63] : '=');
		Out.push_back(i + 2 < Size ? s_aAlphabet[Triple & 63] : '=');
	}
	return Out;
}

std::string Hex(const uint8_t *pData, size_t Size)
{
	static const char s_aDigits[] = "0123456789abcdef";
	std::string Out;
	for(size_t i = 0; i < Size; i++)
	{
		Out.push_back(s_aDigits[pData[i] >> 4]);
		Out.push_back(s_aDigits[pData[i] & 15]);
	}
	return Out;
}

struct SKeys
{
	uint8_t m_aRootSecret[64];
	uint8_t m_aRootPublic[32];
	uint8_t m_aSecret[2][64];
	uint8_t m_aPublic[2][32];
};

const SKeys &Keys()
{
	static const SKeys s_Keys = [] {
		SKeys Keys;
		uint8_t aSeed[32];
		for(int Which = 0; Which < 3; Which++)
		{
			for(int i = 0; i < 32; i++)
				aSeed[i] = static_cast<uint8_t>(Which * 32 + i);
			if(Which == 0)
				crypto_ed25519_key_pair(Keys.m_aRootSecret, Keys.m_aRootPublic, aSeed);
			else
				crypto_ed25519_key_pair(Keys.m_aSecret[Which - 1], Keys.m_aPublic[Which - 1], aSeed);
		}
		return Keys;
	}();
	return s_Keys;
}

std::string Sign(const uint8_t (&aSecret)[64], const char *pDomain, size_t DomainSize, const uint8_t *pPayload, size_t Size)
{
	std::vector<uint8_t> Message(pDomain, pDomain + DomainSize + 1);
	Message.insert(Message.end(), pPayload, pPayload + Size);
	uint8_t aSignature[64];
	crypto_ed25519_sign(aSignature, aSecret, Message.data(), Message.size());
	return Base64(aSignature, sizeof(aSignature));
}

// A document of the format with this payload, signed by both policy keys, whose certificates the root signed
std::string Wrap(const uint8_t *pPayload, size_t Size)
{
	const SKeys &K = Keys();
	std::string Certs, Sigs;
	for(int i = 0; i < 2; i++)
	{
		// the id of a key is the first 16 bytes of SHA-256 of it
		const SHA256_DIGEST Digest = sha256(K.m_aPublic[i], 32);
		const std::string Id = Hex(Digest.data, 16);
		const std::string Pub = Base64(K.m_aPublic[i], 32);
		const std::string Cert = "{\"v\":1,\"id\":\"" + Id + "\",\"pub\":\"" + Pub + "\",\"role\":\"policy\",\"not_before\":1,\"not_after\":9000000000}";
		const std::string CertB64 = Base64(reinterpret_cast<const uint8_t *>(Cert.data()), Cert.size());
		Certs += (i ? "," : "") + std::string("{\"payload\":\"") + CertB64 + "\",\"sig\":\"" + Sign(K.m_aRootSecret, "kog-policy-cert-v1", 18, reinterpret_cast<const uint8_t *>(Cert.data()), Cert.size()) + "\"}";
		Sigs += (i ? "," : "") + std::string("{\"id\":\"") + Id + "\",\"sig\":\"" + Sign(K.m_aSecret[i], "kog-client-policy-v1", 20, pPayload, Size) + "\"}";
	}
	return "{\"v\":1,\"payload\":\"" + Base64(pPayload, Size) + "\",\"sigs\":[" + Sigs + "],\"certs\":[" + Certs + "]}";
}

}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size < 1 || Size > 2 * KogPolicyDoc::MAX_DOCUMENT)
		return 0;
	const uint8_t *pBody = pData + 1;
	const size_t BodySize = Size - 1;
	const char *pText = reinterpret_cast<const char *>(pBody);
	switch(pData[0] % 3)
	{
	case 0:
	{
		KogPolicyJson::CTree Tree;
		if(Tree.Parse(pText, BodySize) && Tree.Root().m_vMembers.size() > static_cast<size_t>(KogPolicyJson::MAX_MEMBERS))
			__builtin_trap();
		break;
	}
	case 1:
	{
		// the root of the throwaway keys: a signature of a corpus document never verifies, the parsers and the key checks still run
		KogPolicyDoc::SRecord Record;
		KogPolicyDoc::Verify(pText, BodySize, Keys().m_aRootPublic, 1800000000, -1, "0.1.0-canary.68", &Record);
		break;
	}
	default:
	{
		// the bytes as the payload of a document that is signed here
		if(BodySize > KogPolicyDoc::MAX_DOCUMENT / 2)
			return 0;
		const std::string Document = Wrap(pBody, BodySize);
		KogPolicyDoc::SRecord Record;
		const KogPolicyDoc::EVerdict Verdict = KogPolicyDoc::Verify(Document.data(), Document.size(), Keys().m_aRootPublic, 1800000000, -1, "0.1.0-canary.68", &Record);
		if(Verdict == KogPolicyDoc::EVerdict::OK && (Record.m_Policy.m_RevokedBuilds.size() > static_cast<size_t>(KogPolicy::MAX_REVOKED) || Record.m_Policy.m_Channel.empty()))
			__builtin_trap();
		break;
	}
	}
	return 0;
}
