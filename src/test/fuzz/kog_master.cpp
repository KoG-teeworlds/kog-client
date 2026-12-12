// Fuzz target: the signed master list as served by a host, and the URL and address rules that apply to what it names.
// The root key is a throwaway, so the signatures never verify: this covers the parsing and the size limits.
#include <engine/shared/kog_master.h>

#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size < 1 || Size > 512 * 1024)
		return 0;
	const std::string Text(reinterpret_cast<const char *>(pData + 1), Size - 1);
	switch(pData[0] % 3)
	{
	case 0:
	{
		static const KogUpdate::SPublicKey s_Root = {{9, 8, 7}};
		KogMaster::SVerifyInput Input;
		Input.m_pChannel = "stable";
		Input.m_pRoots = &s_Root;
		Input.m_NumRoots = 1;
		Input.m_Now = 1800000000;
		Input.m_AllowStale = (pData[0] & 0x80) != 0;
		KogMaster::SList List;
		KogMaster::Verify(Text.data(), Text.size(), Input, &List);
		break;
	}
	case 1:
		KogMaster::UrlAllowed(Text.c_str(), "");
		KogMaster::UrlAllowed(Text.c_str(), "http://127.0.0.1:8080");
		KogMaster::AddressAllowed(Text.c_str());
		KogMaster::DdnetFallbackAllowed(Text.c_str());
		break;
	default:
	{
		const KogMaster::SState State = KogMaster::ParseState(Text.c_str(), "stable");
		KogMaster::ParseState(KogMaster::SerializeState("stable", State).c_str(), "stable");
		break;
	}
	}
	return 0;
}
