// Fuzz target: what the login code reads from outside: the request to the local callback port (any web page can send
// one), the answers of the account server, the key blob from the keystore and the endpoints of the discovery document.
#include <engine/shared/kog_login.h>

#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size < 1 || Size > 64 * 1024)
		return 0;
	const std::string Text(reinterpret_cast<const char *>(pData + 1), Size - 1);
	switch(pData[0] % 6)
	{
	case 0:
	{
		char aCode[256];
		char aError[128];
		KogLogin::ParseCallback(Text.data(), Text.size(), "expected-state", aCode, sizeof(aCode), aError, sizeof(aError));
		break;
	}
	case 1:
	{
		char aOut[256];
		KogLogin::UrlDecode(aOut, sizeof(aOut), Text.data(), Text.size());
		KogLogin::UrlEncode(aOut, sizeof(aOut), Text.c_str());
		break;
	}
	case 2:
	{
		uint8_t aOut[128];
		KogLogin::Base64UrlDecode(aOut, sizeof(aOut), Text.c_str());
		uint8_t aUuid[KogLogin::UUID_SIZE];
		KogLogin::ParseUuid(Text.c_str(), aUuid);
		break;
	}
	case 3:
	{
		KogLogin::SDeviceKey Key;
		KogLogin::DecodeKey(Text.c_str(), &Key);
		break;
	}
	case 4:
	{
		const size_t Split = Text.size() / 2;
		const std::string Base = Text.substr(0, Split);
		const std::string Endpoint = Text.substr(Split);
		KogLogin::EndpointAllowed(Base.c_str(), Endpoint.c_str(), "https://extra.example:8443");
		char aUrl[512];
		KogLogin::BuildAuthorizeUrl(aUrl, sizeof(aUrl), Endpoint.c_str(), Base.c_str(), Text.c_str(), Text.c_str(), Text.c_str());
		break;
	}
	default:
	{
		char aName[KogLogin::MAX_DEVICE_NAME + 1];
		KogLogin::CutDeviceName(aName, sizeof(aName), Text.c_str());
		KogLogin::ClassifyRegisterAnswer(static_cast<int>(pData[0]) * 3, Text.c_str());
		break;
	}
	}
	return 0;
}
