#include "kog_client_pass.h"

#include <base/hash.h>
#include <base/mem.h>
#include <base/str.h>

#include <engine/external/monocypher/monocypher-ed25519.h>
#include <engine/shared/json.h>
#include <engine/shared/kog_login.h>

namespace KogClientPass {

static_assert(static_cast<int>(SEED_SIZE) == static_cast<int>(KogLogin::SEED_SIZE) && static_cast<int>(PUBLIC_KEY_SIZE) == static_cast<int>(KogLogin::PUBLIC_KEY_SIZE) && static_cast<int>(SIGNATURE_SIZE) == static_cast<int>(KogLogin::SIGNATURE_SIZE) && static_cast<int>(DEVICE_ID_SIZE) == static_cast<int>(KogLogin::UUID_SIZE) && static_cast<int>(SIGNATURE_LENGTH) == static_cast<int>(KogLogin::PROOF_LENGTH));

enum
{
	MAX_MESSAGE = 512,
	MAX_HOST = 255,
};

size_t BuildFeaturesMessage(uint8_t *pOut, size_t OutSize, const char *pHost, int64_t Time, const uint8_t (&aNonce)[NONCE_SIZE], const uint8_t (&aDeviceId)[KogLogin::UUID_SIZE])
{
	const size_t PrefixLength = static_cast<size_t>(str_length(FEATURES_PREFIX)) + 1; // includes the 0 byte
	const size_t HostLength = static_cast<size_t>(str_length(pHost));
	const size_t PathLength = static_cast<size_t>(str_length(FEATURES_PATH));
	const size_t Total = PrefixLength + 1 + HostLength + 1 + PathLength + 8 + NONCE_SIZE + KogLogin::UUID_SIZE + 1 + 32;
	if(HostLength == 0 || HostLength > MAX_HOST || Time < 0 || Total > OutSize)
		return 0;
	size_t Pos = 0;
	const auto Add = [&](const void *pData, size_t Size) {
		mem_copy(pOut + Pos, pData, Size);
		Pos += Size;
	};
	Add(FEATURES_PREFIX, PrefixLength);
	const uint8_t HostSize = static_cast<uint8_t>(HostLength);
	Add(&HostSize, 1);
	Add(pHost, HostLength);
	const uint8_t PathSize = static_cast<uint8_t>(PathLength);
	Add(&PathSize, 1);
	Add(FEATURES_PATH, PathLength);
	uint8_t aTime[8];
	const uint64_t Stamp = static_cast<uint64_t>(Time);
	for(unsigned i = 0; i < 8; i++)
		aTime[i] = static_cast<uint8_t>((Stamp >> (8U * i)) & 0xFFU);
	Add(aTime, sizeof(aTime));
	Add(aNonce, NONCE_SIZE);
	Add(aDeviceId, KogLogin::UUID_SIZE);
	const uint8_t NameSize = 0;
	Add(&NameSize, 1);
	const SHA256_DIGEST Empty = sha256("", 0);
	Add(Empty.data, sizeof(Empty.data));
	return Pos;
}

bool SignFeatures(const uint8_t (&aSeed)[KogLogin::SEED_SIZE], const char *pHost, int64_t Time, const uint8_t (&aNonce)[NONCE_SIZE], const char *pDeviceId, SProof *pProof)
{
	uint8_t aDevice[KogLogin::UUID_SIZE];
	if(!KogLogin::ParseUuid(pDeviceId, aDevice))
		return false;
	uint8_t aMessage[MAX_MESSAGE];
	const size_t Length = BuildFeaturesMessage(aMessage, sizeof(aMessage), pHost, Time, aNonce, aDevice);
	if(Length == 0)
		return false;
	uint8_t aSeedCopy[KogLogin::SEED_SIZE];
	uint8_t aSecret[64];
	uint8_t aPublic[KogLogin::PUBLIC_KEY_SIZE];
	uint8_t aSignature[KogLogin::SIGNATURE_SIZE];
	mem_copy(aSeedCopy, aSeed, sizeof(aSeedCopy));
	crypto_ed25519_key_pair(aSecret, aPublic, aSeedCopy);
	crypto_ed25519_sign(aSignature, aSecret, aMessage, Length);
	KogLogin::Wipe(aSecret, sizeof(aSecret));
	KogLogin::Wipe(aSeedCopy, sizeof(aSeedCopy));
	KogLogin::Base64UrlEncode(pProof->m_aSignature, sizeof(pProof->m_aSignature), aSignature, sizeof(aSignature));
	KogLogin::Base64UrlEncode(pProof->m_aNonce, sizeof(pProof->m_aNonce), aNonce, NONCE_SIZE);
	return true;
}

bool VerifyFeatures(const uint8_t (&aPublicKey)[KogLogin::PUBLIC_KEY_SIZE], const char *pHost, int64_t Time, const uint8_t (&aNonce)[NONCE_SIZE], const char *pDeviceId, const uint8_t (&aSignature)[KogLogin::SIGNATURE_SIZE])
{
	uint8_t aDevice[KogLogin::UUID_SIZE];
	if(!KogLogin::ParseUuid(pDeviceId, aDevice))
		return false;
	uint8_t aMessage[MAX_MESSAGE];
	const size_t Length = BuildFeaturesMessage(aMessage, sizeof(aMessage), pHost, Time, aNonce, aDevice);
	return Length != 0 && crypto_ed25519_check(aSignature, aPublicKey, aMessage, Length) == 0;
}

static bool Digits(const char *pText, int Count, int *pValue)
{
	int Value = 0;
	for(int i = 0; i < Count; i++)
	{
		if(pText[i] < '0' || pText[i] > '9')
			return false;
		Value = Value * 10 + (pText[i] - '0');
	}
	*pValue = Value;
	return true;
}

bool ParseExpiry(const char *pText, int64_t *pSeconds)
{
	if(pText == nullptr || str_length(pText) != 20 || pText[4] != '-' || pText[7] != '-' || pText[10] != 'T' || pText[13] != ':' || pText[16] != ':' || pText[19] != 'Z')
		return false;
	int Year = 0;
	int Month = 0;
	int Day = 0;
	int Hour = 0;
	int Minute = 0;
	int Second = 0;
	if(!Digits(pText, 4, &Year) || !Digits(pText + 5, 2, &Month) || !Digits(pText + 8, 2, &Day) || !Digits(pText + 11, 2, &Hour) || !Digits(pText + 14, 2, &Minute) || !Digits(pText + 17, 2, &Second))
		return false;
	if(Year < 1970 || Month < 1 || Month > 12 || Day < 1 || Day > 31 || Hour > 23 || Minute > 59 || Second > 59)
		return false;
	// days from the civil date (proleptic Gregorian), so no time zone and no locale is involved
	static const int s_aDaysBefore[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
	const bool Leap = (Year % 4 == 0 && Year % 100 != 0) || Year % 400 == 0;
	const int DaysInMonth = Month == 2 ? (Leap ? 29 : 28) : (Month == 4 || Month == 6 || Month == 9 || Month == 11 ? 30 : 31);
	if(Day > DaysInMonth)
		return false;
	const int64_t Y = Year - 1;
	int64_t Days = static_cast<int64_t>(Year - 1970) * 365 + (Y / 4 - 1969 / 4) - (Y / 100 - 1969 / 100) + (Y / 400 - 1969 / 400);
	Days += s_aDaysBefore[Month - 1] + (Leap && Month > 2 ? 1 : 0) + (Day - 1);
	*pSeconds = Days * 86400 + static_cast<int64_t>(Hour) * 3600 + static_cast<int64_t>(Minute) * 60 + Second;
	return true;
}

EOutcome ReadFeatures(int Status, const char *pBody, size_t Length, int64_t Now, int64_t *pExpiresAt)
{
	*pExpiresAt = 0;
	if(Status != 200 || pBody == nullptr)
		return EOutcome::OTHER;
	json_value *pJson = JsonParse(pBody, Length);
	if(pJson == nullptr)
		return EOutcome::OTHER;
	EOutcome Outcome = EOutcome::OTHER;
	const json_value *pFeatures = pJson->type == json_object ? json_object_get(pJson, "features") : nullptr;
	if(pFeatures != nullptr && pFeatures->type == json_array)
	{
		bool Listed = false;
		for(unsigned i = 0; i < pFeatures->u.array.length; i++)
		{
			const json_value *pItem = pFeatures->u.array.values[i];
			Listed = Listed || (pItem->type == json_string && str_comp(pItem->u.string.ptr, FEATURE_NAME) == 0);
		}
		if(!Listed)
			Outcome = EOutcome::NONE;
		else
		{
			const json_value *pPass = json_object_get(pJson, FEATURE_NAME);
			const json_value *pEnds = pPass != nullptr && pPass->type == json_object ? json_object_get(pPass, "expires_at") : nullptr;
			int64_t Seconds = 0;
			if(pEnds != nullptr && pEnds->type == json_string && ParseExpiry(pEnds->u.string.ptr, &Seconds))
			{
				Outcome = Seconds > Now ? EOutcome::HOLDS : EOutcome::NONE;
				if(Outcome == EOutcome::HOLDS)
					*pExpiresAt = Seconds;
			}
		}
	}
	json_value_free(pJson);
	return Outcome;
}

}
