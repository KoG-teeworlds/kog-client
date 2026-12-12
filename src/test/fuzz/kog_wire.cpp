// Fuzz target: the KoG messages a server sends, as the client reads them (hello, login challenge and result, attest
// challenge, notice). The first byte picks the message, the rest is the payload after the message id.
#include <engine/shared/kog_attest.h>
#include <engine/shared/kog_hello.h>
#include <engine/shared/kog_login_wire.h>
#include <engine/shared/kog_notice_wire.h>
#include <engine/shared/packer.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {
constexpr size_t MAX_PACKET = 2048;

void Require(bool Condition)
{
	if(!Condition)
		__builtin_trap();
}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size < 1 || Size > MAX_PACKET)
		return 0;
	// the unpacker cleans strings in place, as it does in a packet buffer: it gets its own copy
	const std::vector<uint8_t> Payload(pData + 1, pData + Size);
	CUnpacker Unpacker;
	Unpacker.Reset(Payload.data(), static_cast<int>(Payload.size()));
	switch(pData[0] % 5)
	{
	case 0:
	{
		KogHello::SServerHello Hello;
		if(KogHello::UnpackServerHello(&Unpacker, &Hello))
			Require(Hello.m_NumUnknown >= 0 && Hello.m_NumUnknown <= KogHello::MAX_LISTED);
		break;
	}
	case 1:
	{
		KogLoginWire::SChallenge Challenge;
		if(KogLoginWire::UnpackChallenge(&Unpacker, &Challenge))
		{
			Require(Challenge.m_TtlMs >= KogLoginWire::MIN_TTL_MS && Challenge.m_TtlMs <= KogLoginWire::MAX_TTL_MS);
			Require(Challenge.m_Chain.size() <= static_cast<size_t>(KogLoginWire::MAX_CHAIN_SIZE));
		}
		break;
	}
	case 2:
	{
		KogLoginWire::SResult Result;
		if(KogLoginWire::UnpackResult(&Unpacker, &Result))
		{
			Require(Result.m_LoggedIn || Result.m_aAccountName[0] == '\0');
			Require(strnlen(Result.m_aAccountName, sizeof(Result.m_aAccountName)) < sizeof(Result.m_aAccountName));
		}
		break;
	}
	case 3:
	{
		KogAttest::SChallenge Challenge;
		if(KogAttest::UnpackChallenge(&Unpacker, &Challenge))
		{
			Require(Challenge.m_TtlMs >= KogAttest::MIN_TTL_MS && Challenge.m_TtlMs <= KogAttest::MAX_TTL_MS);
			Require(Challenge.m_NumRanges >= 0 && Challenge.m_NumRanges <= KogAttest::MAX_RANGES);
		}
		break;
	}
	default:
	{
		KogNoticeWire::SNotice Notice;
		if(KogNoticeWire::Unpack(&Unpacker, &Notice))
		{
			Require(strnlen(Notice.m_aKey, sizeof(Notice.m_aKey)) <= static_cast<size_t>(KogNoticeWire::MAX_KEY));
			Require(strnlen(Notice.m_aText, sizeof(Notice.m_aText)) <= static_cast<size_t>(KogNoticeWire::MAX_TEXT));
			Require(Notice.m_Value >= 0 && Notice.m_Limit >= 0);
		}
		break;
	}
	}
	return 0;
}
