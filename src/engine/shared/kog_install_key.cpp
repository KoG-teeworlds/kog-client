#include "kog_install_key.h"

#include "kog_keyfile.h"
#include "kog_login.h"

#include <base/secure.h>
#include <base/str.h>

namespace KogInstallKey {

namespace {

constexpr size_t HEX_SIZE = static_cast<size_t>(SEED_SIZE) * 2;

}

EResult LoadOrCreate(const char *pPath, uint8_t (&aSeed)[SEED_SIZE])
{
	char aBlob[KogKeyFile::MAX_BLOB];
	const KogKeyFile::ELoad Loaded = KogKeyFile::Load(pPath, "", aBlob, sizeof(aBlob));
	if(Loaded == KogKeyFile::ELoad::OK)
	{
		const bool Valid = str_length(aBlob) == static_cast<int>(HEX_SIZE) && str_hex_decode(aSeed, SEED_SIZE, aBlob) == 0;
		KogLogin::Wipe(aBlob, sizeof(aBlob));
		return Valid ? EResult::LOADED : EResult::FAILED;
	}
	if(Loaded != KogKeyFile::ELoad::MISSING)
		return EResult::FAILED;

	secure_random_fill(aSeed, SEED_SIZE);
	static const char s_aDigits[] = "0123456789abcdef";
	char aPlain[HEX_SIZE + 1];
	for(size_t i = 0; i < static_cast<size_t>(SEED_SIZE); i++)
	{
		aPlain[i * 2] = s_aDigits[aSeed[i] >> 4];
		aPlain[i * 2 + 1] = s_aDigits[aSeed[i] & 15];
	}
	aPlain[HEX_SIZE] = '\0';
	const bool Saved = KogKeyFile::Save(pPath, aPlain, "", "") == KogKeyFile::ESave::OK;
	KogLogin::Wipe(aPlain, sizeof(aPlain));
	if(!Saved)
	{
		KogLogin::Wipe(aSeed, SEED_SIZE);
		return EResult::FAILED;
	}
	return EResult::CREATED;
}

bool Exists(const char *pPath)
{
	return KogKeyFile::Load(pPath, "", nullptr, 0) != KogKeyFile::ELoad::MISSING;
}

bool Remove(const char *pPath)
{
	return KogKeyFile::Remove(pPath);
}

}
