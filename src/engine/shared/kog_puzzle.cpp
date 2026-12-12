#include "kog_puzzle.h"

#include "siphash.h"

#include <base/hash_ctxt.h>
#include <base/mem.h>

#include <algorithm>
#include <cstring>
#include <iterator>

namespace KogPuzzle {

static const unsigned char gs_aDomain[13] = {'k', 'o', 'g', '-', 'p', 'u', 'z', 'z', 'l', 'e', '-', 'v', '1'};

const char *ResultName(EResult Result)
{
	static const char *const s_apNames[] = {"ok", "malformed", "expired", "bad_mac", "too_hard", "replay", "bad_work"};
	static_assert(std::size(s_apNames) == (size_t)EResult::COUNT);
	return s_apNames[(int)Result];
}

static void WriteBe32(unsigned char *pOut, uint32_t Value)
{
	pOut[0] = Value >> 24;
	pOut[1] = Value >> 16;
	pOut[2] = Value >> 8;
	pOut[3] = Value;
}

static uint32_t ReadBe32(const unsigned char *pData)
{
	return ((uint32_t)pData[0] << 24) | ((uint32_t)pData[1] << 16) | ((uint32_t)pData[2] << 8) | pData[3];
}

// domain, nonce, key id, address, port, expiry, difficulty
static size_t Input(unsigned char (&aOut)[MAX_INPUT_SIZE], SSender Sender, const SChallenge &Challenge)
{
	unsigned char *p = aOut;
	mem_copy(p, gs_aDomain, sizeof(gs_aDomain));
	p += sizeof(gs_aDomain);
	mem_copy(p, Challenge.m_aNonce, NONCE_SIZE);
	p += NONCE_SIZE;
	WriteBe32(p, Challenge.m_KeyId);
	p += 4;
	mem_copy(p, Sender.m_pAddress, Sender.m_AddressSize);
	p += Sender.m_AddressSize;
	*p++ = Sender.m_Port >> 8;
	*p++ = Sender.m_Port & 0xff;
	WriteBe32(p, Challenge.m_Expiry);
	p += 4;
	*p++ = Challenge.m_Difficulty;
	return p - aOut;
}

static bool ValidSender(SSender Sender)
{
	return Sender.m_pAddress != nullptr && (Sender.m_AddressSize == 4 || Sender.m_AddressSize == 16);
}

int LeadingZeroBits(const unsigned char (&aDigest)[32])
{
	int Bits = 0;
	for(unsigned char Byte : aDigest)
	{
		if(Byte == 0)
		{
			Bits += 8;
			continue;
		}
		while((Byte & 0x80) == 0)
		{
			Bits++;
			Byte <<= 1;
		}
		break;
	}
	return Bits;
}

int DifficultyForStage(int Stage)
{
	if(Stage < 2)
		return 0;
	return Stage == 2 ? 18 : MAX_DIFFICULTY_SERVER;
}

static void Mac(const TKey &Key, SSender Sender, const SChallenge &Challenge, unsigned char (&aMac)[MAC_SIZE])
{
	unsigned char aInput[MAX_INPUT_SIZE];
	const size_t Size = Input(aInput, Sender, Challenge);
	const uint64_t Tag = siphash24(Key, aInput, Size);
	for(int i = 0; i < MAC_SIZE; i++)
		aMac[i] = Tag >> (8 * i);
}

void Seal(const TKey &Key, SSender Sender, SChallenge *pChallenge)
{
	Mac(Key, Sender, *pChallenge, pChallenge->m_aMac);
}

EResult CheckChallenge(const TKey &Key, SSender Sender, const SChallenge &Challenge, int64_t Now)
{
	if(!ValidSender(Sender))
		return EResult::MALFORMED;
	unsigned char aMac[MAC_SIZE];
	Mac(Key, Sender, Challenge, aMac);
	// no early exit on the first byte that differs
	unsigned char Diff = 0;
	for(int i = 0; i < MAC_SIZE; i++)
		Diff |= aMac[i] ^ Challenge.m_aMac[i];
	if(Diff != 0 || Challenge.m_KeyId != KEY_ID)
		return EResult::BAD_MAC;
	if(Challenge.m_Difficulty == 0 || Challenge.m_Difficulty > MAX_DIFFICULTY_SERVER)
		return EResult::TOO_HARD;
	if(Now > (int64_t)Challenge.m_Expiry || Now + EXPIRY_SECONDS < (int64_t)Challenge.m_Expiry)
		return EResult::EXPIRED;
	return EResult::OK;
}

bool Work(SSender Sender, const SChallenge &Challenge, uint64_t Counter, unsigned char (*pDigest)[32])
{
	if(!ValidSender(Sender))
		return false;
	unsigned char aInput[MAX_INPUT_SIZE + 8];
	size_t Size;
	{
		unsigned char aHead[MAX_INPUT_SIZE];
		Size = Input(aHead, Sender, Challenge);
		mem_copy(aInput, aHead, Size);
	}
	for(int i = 0; i < 8; i++)
		aInput[Size + i] = Counter >> (56 - 8 * i);
	const SHA256_DIGEST Digest = sha256(aInput, Size + 8);
	unsigned char aDigest[32];
	mem_copy(aDigest, Digest.data, sizeof(aDigest));
	if(pDigest != nullptr)
		mem_copy(*pDigest, aDigest, sizeof(aDigest));
	return LeadingZeroBits(aDigest) >= Challenge.m_Difficulty;
}

SChallenge MakeChallenge(const TKey &Key, uint64_t *pNonceCounter, SSender Sender, int64_t Now, int Difficulty)
{
	SChallenge Challenge;
	for(int i = 0; i < NONCE_SIZE; i += 8)
	{
		unsigned char aCounter[9];
		const uint64_t Counter = ++*pNonceCounter;
		for(int b = 0; b < 8; b++)
			aCounter[b] = Counter >> (8 * b);
		aCounter[8] = i;
		const uint64_t Part = siphash24(Key, aCounter, sizeof(aCounter));
		for(int b = 0; b < 8; b++)
			Challenge.m_aNonce[i + b] = Part >> (8 * b);
	}
	Challenge.m_Expiry = Now + EXPIRY_SECONDS;
	Challenge.m_Difficulty = Difficulty;
	Seal(Key, Sender, &Challenge);
	return Challenge;
}

EResult Verify(const TKey &Key, SSender Sender, const SChallenge &Challenge, uint64_t Counter, int64_t Now, CReplayTable *pReplay)
{
	const EResult Checked = CheckChallenge(Key, Sender, Challenge, Now);
	if(Checked != EResult::OK)
		return Checked;
	unsigned char aDigest[32];
	if(!Work(Sender, Challenge, Counter, &aDigest))
		return EResult::BAD_WORK;
	if(pReplay->Seen(aDigest))
		return EResult::REPLAY;
	pReplay->Add(aDigest, Now);
	return EResult::OK;
}

bool Solve(SSender Sender, const SChallenge &Challenge, uint64_t MaxTries, uint64_t *pCounter)
{
	for(uint64_t Counter = 0; Counter < MaxTries; Counter++)
	{
		if(Work(Sender, Challenge, Counter))
		{
			*pCounter = Counter;
			return true;
		}
	}
	return false;
}

void PackChallenge(const SChallenge &Challenge, SSender Sender, unsigned char *pOut)
{
	*pOut++ = REVISION;
	*pOut++ = Challenge.m_Difficulty;
	WriteBe32(pOut, Challenge.m_Expiry);
	pOut += 4;
	mem_copy(pOut, Challenge.m_aNonce, NONCE_SIZE);
	pOut += NONCE_SIZE;
	WriteBe32(pOut, Challenge.m_KeyId);
	pOut += 4;
	mem_copy(pOut, Challenge.m_aMac, MAC_SIZE);
	pOut += MAC_SIZE;
	*pOut++ = Sender.m_AddressSize;
	mem_zero(pOut, 16);
	mem_copy(pOut, Sender.m_pAddress, Sender.m_AddressSize);
	pOut += 16;
	*pOut++ = Sender.m_Port >> 8;
	*pOut = Sender.m_Port & 0xff;
}

bool UnpackChallenge(const unsigned char *pData, int Size, SChallenge *pChallenge, SSenderBytes *pSender)
{
	if(Size < CHALLENGE_WIRE_SIZE || pData[0] != REVISION)
		return false;
	pChallenge->m_Difficulty = pData[1];
	pChallenge->m_Expiry = ReadBe32(pData + 2);
	mem_copy(pChallenge->m_aNonce, pData + 6, NONCE_SIZE);
	pChallenge->m_KeyId = ReadBe32(pData + 6 + NONCE_SIZE);
	mem_copy(pChallenge->m_aMac, pData + 10 + NONCE_SIZE, MAC_SIZE);
	const unsigned char *pSenderData = pData + 10 + NONCE_SIZE + MAC_SIZE;
	if(pSenderData[0] != 4 && pSenderData[0] != 16)
		return false;
	pSender->m_AddressSize = pSenderData[0];
	mem_copy(pSender->m_aAddress, pSenderData + 1, 16);
	pSender->m_Port = ((uint16_t)pSenderData[17] << 8) | pSenderData[18];
	return true;
}

void PackSolution(const SChallenge &Challenge, SSender Sender, uint64_t Counter, unsigned char *pOut)
{
	PackChallenge(Challenge, Sender, pOut);
	for(int i = 0; i < 8; i++)
		pOut[CHALLENGE_WIRE_SIZE + i] = Counter >> (56 - 8 * i);
}

bool UnpackSolution(const unsigned char *pData, int Size, SChallenge *pChallenge, SSenderBytes *pSender, uint64_t *pCounter)
{
	if(Size < SOLUTION_WIRE_SIZE || !UnpackChallenge(pData, Size, pChallenge, pSender))
		return false;
	uint64_t Counter = 0;
	for(int i = 0; i < 8; i++)
		Counter = (Counter << 8) | pData[CHALLENGE_WIRE_SIZE + i];
	*pCounter = Counter;
	return true;
}

size_t CReplayTable::Index(const unsigned char (&aDigest)[32])
{
	// the end of the digest: a solution starts with zeros
	return (((size_t)aDigest[29] << 12) | ((size_t)aDigest[30] << 4) | (aDigest[31] >> 4)) & (BITS - 1);
}

void CReplayTable::Roll(int64_t Now)
{
	if(m_apTable[0] == nullptr)
	{
		for(auto &pTable : m_apTable)
			pTable = std::make_unique<uint64_t[]>(BITS / 64);
		m_WindowStart = Now;
		return;
	}
	if(Now >= m_WindowStart + WINDOW_SECONDS)
	{
		// the table before the last one is not needed any more: nothing in it can still be valid
		m_Current ^= 1;
		std::fill_n(m_apTable[m_Current].get(), BITS / 64, 0);
		m_WindowStart = Now;
	}
}

bool CReplayTable::Seen(const unsigned char (&aDigest)[32]) const
{
	if(m_apTable[0] == nullptr)
		return false;
	const size_t Bit = Index(aDigest);
	for(const auto &pTable : m_apTable)
	{
		if((pTable[Bit / 64] >> (Bit % 64)) & 1)
			return true;
	}
	return false;
}

void CReplayTable::Add(const unsigned char (&aDigest)[32], int64_t Now)
{
	Roll(Now);
	const size_t Bit = Index(aDigest);
	m_apTable[m_Current][Bit / 64] |= (uint64_t)1 << (Bit % 64);
}

void CPressure::OnConnect(int64_t Now)
{
	if(Now != m_SecondStart)
	{
		m_SecondStart = Now;
		m_InSecond = 0;
	}
	m_InSecond++;
	const int Stage = m_InSecond >= STAGE3_PER_SECOND ? 3 : (m_InSecond >= STAGE2_PER_SECOND ? 2 : 0);
	if(Stage >= m_Held || Now >= m_HeldUntil)
	{
		if(Stage > 0)
		{
			m_Held = Stage;
			m_HeldUntil = Now + HOLD_SECONDS;
		}
	}
}

int CPressure::Stage(int64_t Now) const
{
	return Now < m_HeldUntil ? m_Held : 0;
}

}
