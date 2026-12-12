// Fuzz target: the update manifest, the signature files and the version and path rules of the updater, which read
// bytes that come from the update host.
#include <engine/shared/kog_update.h>

#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size < 1 || Size > 256 * 1024)
		return 0;
	const std::string Text(reinterpret_cast<const char *>(pData + 1), Size - 1);
	switch(pData[0] % 6)
	{
	case 0:
	{
		KogUpdate::SManifest Manifest;
		char aError[128];
		if(KogUpdate::ParseManifest(Text.c_str(), Text.size(), "linux-x86_64", &Manifest, aError, sizeof(aError)))
		{
			// a manifest that was accepted names only paths that the updater may write
			for(const KogUpdate::SFile &File : Manifest.m_Files)
			{
				if(!KogUpdate::IsAllowedPath(File.m_Path.c_str()) || File.m_Size < 0)
					__builtin_trap();
			}
			KogUpdate::SDecideInput Input{"stable", "0.1.0"};
			Input.m_Now = 1800000000;
			KogUpdate::Decide(Manifest, Input);
			KogUpdate::UpdateRequired(Manifest, "0.1.0");
		}
		break;
	}
	case 1:
	{
		unsigned char aSignature[64];
		unsigned char aKeyId[4];
		KogUpdate::ParseSignatureFile(Text.c_str(), Text.size(), aSignature, aKeyId);
		break;
	}
	case 2:
	{
		static const KogUpdate::SPublicKey s_CiKey = {{1, 2, 3}};
		static const KogUpdate::SOwnerKey s_OwnerKey = {{4, 5, 6}, "ssh:"};
		static const KogUpdate::SChannelKeys s_Keys = {"stable", &s_CiKey, 1, &s_OwnerKey, 1};
		const size_t Split = Text.size() / 2;
		const std::string Ci = Text.substr(0, Split);
		const std::string Owner = Text.substr(Split);
		KogUpdate::VerifyManifestSignatures("manifest", 8, Ci.c_str(), Ci.size(), Owner.c_str(), Owner.size(), &s_Keys);
		KogUpdate::VerifyOwnerSignature("manifest", 8, Owner.c_str(), Owner.size(), &s_OwnerKey, 1, true);
		break;
	}
	case 3:
	{
		KogUpdate::SVersion Version;
		bool Ok = false;
		KogUpdate::ParseVersion(Text.c_str(), &Version);
		KogUpdate::CompareVersions(Text.c_str(), "0.1.0", &Ok);
		KogUpdate::ChannelOfVersion(Text.c_str());
		break;
	}
	case 4:
		KogUpdate::IsAllowedPath(Text.c_str());
		KogUpdate::IsAllowedUrl(Text.c_str());
		KogUpdate::IsAllowedNotesUrl(Text.c_str());
		break;
	default:
		KogUpdate::IsPlainText(Text.c_str(), Text.size());
		KogUpdate::Bucket(Text.c_str());
		break;
	}
	return 0;
}
