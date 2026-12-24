#include "kog_install_proof.h"

#include <base/hash.h>
#include <base/mem.h>
#include <base/str.h>

#include <engine/external/monocypher/monocypher-ed25519.h>
#include <engine/shared/kog_login.h>
#include <engine/shared/packer.h>

namespace KogInstallProof {

namespace {

void AddBytes(uint8_t *pOut, size_t *pOffset, const void *pData, size_t Size)
{
	mem_copy(pOut + *pOffset, pData, Size);
	*pOffset += Size;
}

}

bool UnpackChallenge(CUnpacker *pUnpacker, SChallenge *pChallenge)
{
	*pChallenge = SChallenge();
	const int Revision = pUnpacker->GetInt();
	const unsigned char *pNonce = pUnpacker->GetRaw(NONCE_SIZE);
	const char *pServerId = pUnpacker->GetString(0);
	const int TtlMs = pUnpacker->GetInt();
	if(pUnpacker->Error() || Revision != REVISION || pNonce == nullptr)
		return false;
	const size_t ServerIdSize = static_cast<size_t>(str_length(pServerId));
	if(ServerIdSize == 0 || ServerIdSize > MAX_SERVER_ID_SIZE)
		return false;
	mem_copy(pChallenge->m_aNonce, pNonce, NONCE_SIZE);
	str_copy(pChallenge->m_aServerId, pServerId);
	pChallenge->m_TtlMs = TtlMs;
	return true;
}

void DeriveId(const uint8_t (&aPublicKey)[KEY_SIZE], uint8_t (&aId)[ID_SIZE])
{
	const size_t DomainSize = static_cast<size_t>(str_length(ID_DOMAIN)) + 1;
	uint8_t aInput[32 + KEY_SIZE];
	size_t Offset = 0;
	AddBytes(aInput, &Offset, ID_DOMAIN, DomainSize); // with the 0 byte
	AddBytes(aInput, &Offset, aPublicKey, KEY_SIZE);
	const SHA256_DIGEST Digest = sha256(aInput, Offset);
	mem_copy(aId, Digest.data, ID_SIZE);
}

size_t BuildSigned(uint8_t *pOut, size_t OutSize, const char *pAddress, const char *pServerId, const uint8_t (&aNonce)[NONCE_SIZE], const uint8_t (&aId)[ID_SIZE])
{
	const size_t AddressSize = static_cast<size_t>(str_length(pAddress));
	const size_t ServerIdSize = static_cast<size_t>(str_length(pServerId));
	const size_t DomainSize = static_cast<size_t>(str_length(SIGN_DOMAIN)) + 1;
	const size_t Total = DomainSize + 1 + AddressSize + 1 + ServerIdSize + NONCE_SIZE + ID_SIZE;
	if(AddressSize == 0 || AddressSize > MAX_ADDRESS_SIZE || ServerIdSize == 0 || ServerIdSize > MAX_SERVER_ID_SIZE || Total > OutSize)
		return 0;
	size_t Offset = 0;
	AddBytes(pOut, &Offset, SIGN_DOMAIN, DomainSize); // with the 0 byte
	pOut[Offset++] = static_cast<uint8_t>(AddressSize);
	AddBytes(pOut, &Offset, pAddress, AddressSize);
	pOut[Offset++] = static_cast<uint8_t>(ServerIdSize);
	AddBytes(pOut, &Offset, pServerId, ServerIdSize);
	AddBytes(pOut, &Offset, aNonce, NONCE_SIZE);
	AddBytes(pOut, &Offset, aId, ID_SIZE);
	return Offset;
}

void PublicKey(const uint8_t (&aSeed)[SEED_SIZE], uint8_t (&aPublicKey)[KEY_SIZE])
{
	uint8_t aSeedCopy[SEED_SIZE];
	uint8_t aSecret[64];
	mem_copy(aSeedCopy, aSeed, sizeof(aSeedCopy));
	crypto_ed25519_key_pair(aSecret, aPublicKey, aSeedCopy);
	KogLogin::Wipe(aSecret, sizeof(aSecret));
	KogLogin::Wipe(aSeedCopy, sizeof(aSeedCopy));
}

bool Sign(const uint8_t (&aSeed)[SEED_SIZE], const char *pAddress, const SChallenge &Challenge, uint8_t (&aPublicKey)[KEY_SIZE], uint8_t (&aSignature)[SIGNATURE_SIZE])
{
	uint8_t aSeedCopy[SEED_SIZE];
	uint8_t aSecret[64];
	mem_copy(aSeedCopy, aSeed, sizeof(aSeedCopy));
	crypto_ed25519_key_pair(aSecret, aPublicKey, aSeedCopy);

	uint8_t aId[ID_SIZE];
	DeriveId(aPublicKey, aId);
	uint8_t aMessage[MAX_SIGNED_SIZE];
	const size_t Length = BuildSigned(aMessage, sizeof(aMessage), pAddress, Challenge.m_aServerId, Challenge.m_aNonce, aId);
	if(Length != 0)
		crypto_ed25519_sign(aSignature, aSecret, aMessage, Length);
	KogLogin::Wipe(aSecret, sizeof(aSecret));
	KogLogin::Wipe(aSeedCopy, sizeof(aSeedCopy));
	return Length != 0;
}

void PackAnswer(CAbstractPacker *pPacker, const uint8_t (&aPublicKey)[KEY_SIZE], const uint8_t (&aSignature)[SIGNATURE_SIZE])
{
	pPacker->AddInt(REVISION);
	pPacker->AddRaw(aPublicKey, KEY_SIZE);
	pPacker->AddRaw(aSignature, SIGNATURE_SIZE);
}

EDecision CJoin::Decide(const SDecision &Decision, const SChallenge &Challenge) const
{
	if(!Decision.m_SwitchOn)
		return EDecision::SWITCH_OFF;
	if(!Decision.m_ServerIsKog)
		return EDecision::NOT_KOG;
	if(Decision.m_Sixup)
		return EDecision::SIXUP;
	if(!Decision.m_CapabilityNegotiated)
		return EDecision::NO_CAPABILITY;
	if(Challenge.m_TtlMs < MIN_TTL_MS || Challenge.m_TtlMs > MAX_TTL_MS)
		return EDecision::BAD_TTL;
	if(m_Answered)
		return EDecision::ALREADY_ANSWERED;
	return EDecision::ANSWER;
}

const char *DecisionLabel(EDecision Decision)
{
	switch(Decision)
	{
	case EDecision::ANSWER: return "answered";
	case EDecision::SWITCH_OFF: return "kog_install_proof is off";
	case EDecision::NOT_KOG: return "not a KoG server";
	case EDecision::SIXUP: return "0.7 connection";
	case EDecision::NO_CAPABILITY: return "install_proof not agreed";
	case EDecision::BAD_TTL: return "unusual time to live";
	case EDecision::ALREADY_ANSWERED: return "already answered on this connection";
	}
	return "";
}

}
