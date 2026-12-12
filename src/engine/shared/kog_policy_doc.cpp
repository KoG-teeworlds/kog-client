#include "kog_policy_doc.h"

#include <base/hash.h>
#include <base/mem.h>
#include <base/str.h>

#include <engine/external/monocypher/monocypher-ed25519.h>
#include <engine/shared/json.h>
#include <engine/shared/kog_trust.h>
#include <engine/shared/kog_update.h>

#include <cstring>
#include <set>
#include <vector>

namespace KogPolicyDoc {

namespace {

constexpr const char RECORD_DOMAIN[] = "kog-client-policy-v1";
constexpr const char CERT_DOMAIN[] = "kog-policy-cert-v1";
constexpr int SIGNATURE_SIZE = 64;
constexpr unsigned MAX_ENTRIES = 8; // certificates and signatures that are read; more are not looked at
constexpr size_t MAX_STRING = 64; // build strings, ids and references
constexpr int64_t INT_LIMIT = int64_t(1) << 53; // the unix times and seqs of the protocol fit a double and a 64 bit integer alike

struct SJson
{
	json_value *m_pValue = nullptr;
	SJson() = default;
	explicit SJson(json_value *pValue) :
		m_pValue(pValue) {}
	SJson(const SJson &) = delete;
	SJson &operator=(const SJson &) = delete;
	~SJson()
	{
		if(m_pValue != nullptr)
			json_value_free(m_pValue);
	}
};

bool IsObject(const json_value *pValue) { return pValue != nullptr && pValue->type == json_object; }
bool IsArray(const json_value *pValue) { return pValue != nullptr && pValue->type == json_array; }
bool IsString(const json_value *pValue) { return pValue != nullptr && pValue->type == json_string; }
bool IsInt(const json_value *pValue) { return pValue != nullptr && pValue->type == json_integer && pValue->u.integer >= -INT_LIMIT && pValue->u.integer <= INT_LIMIT; }
bool IsPresent(const json_value *pValue) { return pValue != nullptr && pValue->type != json_none && pValue->type != json_null; }

std::string Str(const json_value *pValue) { return std::string(pValue->u.string.ptr, pValue->u.string.length); }

bool SameChannelBuild(const std::string &Text, const std::string &Channel)
{
	const char *pChannel = nullptr;
	return Text.size() <= MAX_STRING && KogPolicy::ParseBuild(Text.c_str(), &pChannel) && pChannel != nullptr && Channel == pChannel;
}

// the build is above the other, by version and prerelease number, both of one channel
bool Above(const std::string &A, const std::string &B)
{
	bool Ok = false;
	const int Order = KogUpdate::CompareVersions(A.c_str(), B.c_str(), &Ok);
	return Ok && Order > 0;
}

int HexValue(char c)
{
	if(c >= '0' && c <= '9')
		return c - '0';
	if(c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	return -1;
}

// The id of a key is the first 16 bytes of SHA-256 of it, as 32 lower case hex characters
bool IdMatches(const std::string &Id, const uint8_t (&aKey)[KEY_SIZE])
{
	if(Id.size() != 32)
		return false;
	const SHA256_DIGEST Digest = sha256(aKey, sizeof(aKey));
	for(size_t i = 0; i < 16; i++)
	{
		const int High = HexValue(Id[2 * i]), Low = HexValue(Id[2 * i + 1]);
		if(High < 0 || Low < 0 || Digest.data[i] != High * 16 + Low)
			return false;
	}
	return true;
}

std::vector<uint8_t> Signed(const char *pDomain, size_t DomainLength, const std::vector<uint8_t> &Payload)
{
	std::vector<uint8_t> Out(pDomain, pDomain + DomainLength + 1); // the domain and its 0 byte
	Out.insert(Out.end(), Payload.begin(), Payload.end());
	return Out;
}

bool DecodeBase64(const json_value *pValue, std::vector<uint8_t> *pOut)
{
	if(!IsString(pValue) || pValue->u.string.length == 0 || pValue->u.string.length > MAX_DOCUMENT)
		return false;
	pOut->assign(pValue->u.string.length, 0);
	const int Size = KogTrust::Base64Decode(pOut->data(), pOut->size(), pValue->u.string.ptr, pValue->u.string.length);
	if(Size <= 0)
		return false;
	pOut->resize(static_cast<size_t>(Size));
	return true;
}

bool DecodeFixed(const json_value *pValue, uint8_t *pOut, size_t Size)
{
	if(!IsString(pValue))
		return false;
	uint8_t aBuf[96];
	if(pValue->u.string.length > sizeof(aBuf) * 2)
		return false;
	const int Got = KogTrust::Base64Decode(aBuf, sizeof(aBuf), pValue->u.string.ptr, pValue->u.string.length);
	if(Got < 0 || static_cast<size_t>(Got) != Size)
		return false;
	mem_copy(pOut, aBuf, Size);
	return true;
}

struct SKey
{
	std::string m_Id;
	uint8_t m_aKey[KEY_SIZE];
};

KogNetwork::EPauseLevel LevelOf(const std::string &Name)
{
	if(Name == "l1_pause_writes")
		return KogNetwork::EPauseLevel::L1_PAUSE_WRITES;
	if(Name == "l2_personal_data")
		return KogNetwork::EPauseLevel::L2_PERSONAL_DATA;
	if(Name == "l3_full")
		return KogNetwork::EPauseLevel::L3_FULL;
	return KogNetwork::EPauseLevel::NONE;
}

bool TextOf(const std::string &Id, KogNetwork::EPauseText *pText)
{
	if(Id == "unknown_yet")
		*pText = KogNetwork::EPauseText::UNKNOWN_YET;
	else if(Id == "precaution")
		*pText = KogNetwork::EPauseText::PRECAUTION;
	else if(Id == "no_evidence_of_access")
		*pText = KogNetwork::EPauseText::NO_EVIDENCE_OF_ACCESS;
	else if(Id == "data_may_be_affected")
		*pText = KogNetwork::EPauseText::DATA_MAY_BE_AFFECTED;
	else
		return false;
	return true;
}

// The keys that a document names, as far as the root signed them: a certificate that the root did not sign, that is outside its dates, whose
// id does not fit its key or that is not for a policy key is not a key. A bad certificate is skipped, never an error.
std::vector<SKey> ReadKeys(const json_value *pCerts, const uint8_t (&aRootKey)[KEY_SIZE], int64_t Now)
{
	std::vector<SKey> vKeys;
	if(!IsArray(pCerts))
		return vKeys;
	for(unsigned i = 0; i < pCerts->u.array.length && i < MAX_ENTRIES; i++)
	{
		const json_value *pCert = pCerts->u.array.values[i];
		if(!IsObject(pCert))
			continue;
		std::vector<uint8_t> Payload;
		uint8_t aSig[SIGNATURE_SIZE];
		if(!DecodeBase64(json_object_get(pCert, "payload"), &Payload) || !DecodeFixed(json_object_get(pCert, "sig"), aSig, sizeof(aSig)))
			continue;
		const std::vector<uint8_t> Message = Signed(CERT_DOMAIN, sizeof(CERT_DOMAIN) - 1, Payload);
		if(crypto_ed25519_check(aSig, aRootKey, Message.data(), Message.size()) != 0)
			continue;
		SJson Parsed(JsonParse(reinterpret_cast<const char *>(Payload.data()), Payload.size()));
		const json_value *pBody = Parsed.m_pValue;
		if(!IsObject(pBody))
			continue;
		const json_value *pRole = json_object_get(pBody, "role");
		const json_value *pId = json_object_get(pBody, "id");
		const json_value *pNotBefore = json_object_get(pBody, "not_before");
		const json_value *pNotAfter = json_object_get(pBody, "not_after");
		SKey Key;
		if(!IsString(pRole) || Str(pRole) != "policy" || !IsString(pId) || !IsInt(pNotBefore) || !IsInt(pNotAfter) || !DecodeFixed(json_object_get(pBody, "pub"), Key.m_aKey, KEY_SIZE))
			continue;
		Key.m_Id = Str(pId);
		if(!IdMatches(Key.m_Id, Key.m_aKey) || Now < pNotBefore->u.integer || Now > pNotAfter->u.integer)
			continue;
		vKeys.push_back(Key);
	}
	return vKeys;
}

} // namespace

const char *VerdictName(EVerdict Verdict)
{
	switch(Verdict)
	{
	case EVerdict::OK:
		return nullptr;
	case EVerdict::TOO_BIG:
		return "too_big";
	case EVerdict::BAD_JSON:
		return "bad_json";
	case EVerdict::BAD_VERSION:
		return "bad_version";
	case EVerdict::BAD_RECORD:
		return "bad_record";
	case EVerdict::BAD_SIGNATURE:
		return "bad_signature";
	case EVerdict::NOT_ENOUGH_SIGNATURES:
		return "not_enough_signatures";
	case EVerdict::STALE_SEQ:
		return "stale_seq";
	case EVerdict::FROM_THE_FUTURE:
		return "from_the_future";
	case EVerdict::CAP_TOO_MANY_REVOKED:
		return "cap_too_many_revoked";
	case EVerdict::CAP_REVOKE_NEWEST:
		return "cap_revoke_newest";
	case EVerdict::CAP_MIN_ABOVE_NEWEST:
		return "cap_min_above_newest";
	case EVerdict::CAP_LOCKDOWN_ABOVE_NEWEST:
		return "cap_lockdown_above_newest";
	case EVerdict::CAP_LIFT_TOO_FAR:
		return "cap_lift_too_far";
	}
	return nullptr;
}

EVerdict Verify(const char *pText, size_t Length, const uint8_t (&aRootKey)[KEY_SIZE], int64_t Now, int64_t LastSeq, const char *pNewestBuild, SRecord *pOut)
{
	if(pText == nullptr || Length > MAX_DOCUMENT)
		return EVerdict::TOO_BIG;
	SJson Document(JsonParse(pText, Length));
	if(!IsObject(Document.m_pValue))
		return EVerdict::BAD_JSON;
	std::vector<uint8_t> Payload;
	if(!DecodeBase64(json_object_get(Document.m_pValue, "payload"), &Payload))
		return EVerdict::BAD_JSON;
	SJson Parsed(JsonParse(reinterpret_cast<const char *>(Payload.data()), Payload.size()));
	const json_value *pRec = Parsed.m_pValue;
	if(!IsObject(pRec))
		return EVerdict::BAD_JSON;
	const json_value *pDocVersion = json_object_get(Document.m_pValue, "v");
	const json_value *pRecVersion = json_object_get(pRec, "v");
	if(!IsInt(pDocVersion) || pDocVersion->u.integer != 1 || !IsInt(pRecVersion) || pRecVersion->u.integer != 1)
		return EVerdict::BAD_VERSION;

	const std::vector<SKey> vKeys = ReadKeys(json_object_get(Document.m_pValue, "certs"), aRootKey, Now);

	const json_value *pChannel = json_object_get(pRec, "channel");
	const json_value *pSeq = json_object_get(pRec, "seq");
	const json_value *pIssued = json_object_get(pRec, "issued");
	const json_value *pExpires = json_object_get(pRec, "expires");
	if(!IsString(pChannel) || !IsInt(pSeq) || !IsInt(pIssued) || !IsInt(pExpires) || pExpires->u.integer <= pIssued->u.integer)
		return EVerdict::BAD_RECORD;
	SRecord Record;
	KogPolicy::SPolicy &Policy = Record.m_Policy;
	Policy.m_Channel = Str(pChannel);
	if(Policy.m_Channel != "stable" && Policy.m_Channel != "canary" && Policy.m_Channel != "dev")
		return EVerdict::BAD_RECORD;
	Policy.m_Seq = pSeq->u.integer;
	Policy.m_Issued = pIssued->u.integer;
	Policy.m_Expires = pExpires->u.integer;

	// the signatures: each key counts once
	const json_value *pSigs = json_object_get(Document.m_pValue, "sigs");
	std::set<std::string> Good;
	if(IsArray(pSigs))
	{
		std::vector<uint8_t> Message = Signed(RECORD_DOMAIN, sizeof(RECORD_DOMAIN) - 1, Payload);
		for(unsigned i = 0; i < pSigs->u.array.length && i < MAX_ENTRIES; i++)
		{
			const json_value *pSig = pSigs->u.array.values[i];
			if(!IsObject(pSig) || !IsString(json_object_get(pSig, "id")))
				continue;
			const std::string Id = Str(json_object_get(pSig, "id"));
			uint8_t aSig[SIGNATURE_SIZE];
			if(!DecodeFixed(json_object_get(pSig, "sig"), aSig, sizeof(aSig)))
				continue;
			for(const SKey &Key : vKeys)
			{
				if(Key.m_Id == Id && crypto_ed25519_check(aSig, Key.m_aKey, Message.data(), Message.size()) == 0)
					Good.insert(Id);
			}
		}
	}

	const json_value *pLockdown = json_object_get(pRec, "lockdown");
	const json_value *pUpdaterDisabled = json_object_get(pRec, "updater_disabled");
	const bool Strong = IsPresent(pLockdown) || (IsPresent(pUpdaterDisabled) && !(pUpdaterDisabled->type == json_boolean && !pUpdaterDisabled->u.boolean));
	if(Good.empty())
		return EVerdict::BAD_SIGNATURE;
	if(Good.size() < (Strong ? 2u : 1u))
		return EVerdict::NOT_ENOUGH_SIGNATURES;
	if(LastSeq >= 0 && Policy.m_Seq <= LastSeq)
		return EVerdict::STALE_SEQ;
	if(Policy.m_Issued > Now + SKEW_SECONDS)
		return EVerdict::FROM_THE_FUTURE;

	// the caps
	const char *pNewest = pNewestBuild != nullptr ? pNewestBuild : "";
	bool NewestKnown = KogPolicy::ParseBuild(pNewest);
	const json_value *pRevoked = json_object_get(pRec, "revoked_builds");
	if(IsPresent(pRevoked))
	{
		if(!IsArray(pRevoked) || pRevoked->u.array.length > (unsigned)KogPolicy::MAX_REVOKED)
			return EVerdict::CAP_TOO_MANY_REVOKED;
		for(unsigned i = 0; i < pRevoked->u.array.length; i++)
		{
			const json_value *pBuild = pRevoked->u.array.values[i];
			if(!IsString(pBuild) || !SameChannelBuild(Str(pBuild), Policy.m_Channel))
				return EVerdict::BAD_RECORD;
			if(Str(pBuild) == pNewest)
				return EVerdict::CAP_REVOKE_NEWEST;
			Policy.m_RevokedBuilds.push_back(Str(pBuild));
		}
	}
	const json_value *pMin = json_object_get(pRec, "min_build");
	if(IsPresent(pMin) && !(IsString(pMin) && pMin->u.string.length == 0))
	{
		if(!IsString(pMin) || !SameChannelBuild(Str(pMin), Policy.m_Channel))
			return EVerdict::BAD_RECORD;
		if(NewestKnown && Above(Str(pMin), pNewest))
			return EVerdict::CAP_MIN_ABOVE_NEWEST;
		Policy.m_MinBuild = Str(pMin);
	}
	const json_value *pGrace = json_object_get(pRec, "grace_until");
	if(IsPresent(pGrace))
	{
		if(!IsInt(pGrace))
			return EVerdict::BAD_RECORD;
		Policy.m_GraceUntil = pGrace->u.integer;
	}
	const json_value *pReason = json_object_get(pRec, "reason");
	if(IsPresent(pReason))
	{
		if(!IsString(pReason) || pReason->u.string.length > MAX_STRING)
			return EVerdict::BAD_RECORD;
		Policy.m_Reason = Str(pReason);
	}
	const json_value *pAdvisory = json_object_get(pRec, "advisory");
	if(IsPresent(pAdvisory))
	{
		if(!IsString(pAdvisory) || pAdvisory->u.string.length > MAX_STRING)
			return EVerdict::BAD_RECORD;
		Policy.m_Advisory = Str(pAdvisory);
	}
	if(IsPresent(pLockdown))
	{
		const json_value *pSecure = json_object_get(pLockdown, "min_secure_build");
		const json_value *pLift = json_object_get(pLockdown, "lift_at");
		if(!IsObject(pLockdown) || !IsString(pSecure) || !SameChannelBuild(Str(pSecure), Policy.m_Channel) || !IsInt(pLift))
			return EVerdict::BAD_RECORD;
		if(NewestKnown && Above(Str(pSecure), pNewest))
			return EVerdict::CAP_LOCKDOWN_ABOVE_NEWEST;
		if(pLift->u.integer > Policy.m_Issued + MAX_LIFT_SECONDS)
			return EVerdict::CAP_LIFT_TOO_FAR;
		Policy.m_LockdownMinSecure = Str(pSecure);
		Policy.m_LockdownLiftAt = pLift->u.integer;
	}
	if(IsPresent(pUpdaterDisabled))
	{
		if(pUpdaterDisabled->type != json_boolean)
			return EVerdict::BAD_RECORD;
		Policy.m_UpdaterDisabled = pUpdaterDisabled->u.boolean != 0;
		// it ends with the lockdown, at its lift time, so it cannot stand alone
		if(Policy.m_UpdaterDisabled && Policy.m_LockdownMinSecure.empty())
			return EVerdict::BAD_RECORD;
	}
	const json_value *pStatus = json_object_get(pRec, "service_status");
	if(IsPresent(pStatus))
	{
		// exactly these six keys: there is no place for free text
		static const char *const s_apKeys[] = {"level", "ref", "since", "next_update_by", "text_id", "lift_at"};
		if(!IsObject(pStatus) || pStatus->u.object.length != std::size(s_apKeys))
			return EVerdict::BAD_RECORD;
		for(const char *pKey : s_apKeys)
		{
			if(!IsPresent(json_object_get(pStatus, pKey)))
				return EVerdict::BAD_RECORD;
		}
		const json_value *pLevel = json_object_get(pStatus, "level");
		const json_value *pRef = json_object_get(pStatus, "ref");
		const json_value *pTextId = json_object_get(pStatus, "text_id");
		if(!IsString(pLevel) || LevelOf(Str(pLevel)) == KogNetwork::EPauseLevel::NONE || !IsString(pRef) || pRef->u.string.length < 1 || pRef->u.string.length > 40 ||
			!IsString(pTextId) || pTextId->u.string.length > MAX_STRING || !IsInt(json_object_get(pStatus, "since")) || !IsInt(json_object_get(pStatus, "next_update_by")) || !IsInt(json_object_get(pStatus, "lift_at")))
			return EVerdict::BAD_RECORD;
		SServiceStatus &Status = Record.m_Status;
		Status.m_Level = LevelOf(Str(pLevel));
		Status.m_Ref = Str(pRef);
		Status.m_Since = json_object_get(pStatus, "since")->u.integer;
		Status.m_NextUpdateBy = json_object_get(pStatus, "next_update_by")->u.integer;
		Status.m_LiftAt = json_object_get(pStatus, "lift_at")->u.integer;
		Status.m_TextId = Str(pTextId);
		Status.m_KnownText = TextOf(Status.m_TextId, &Status.m_Text);
		if(Status.m_LiftAt > Policy.m_Issued + MAX_LIFT_SECONDS)
			return EVerdict::CAP_LIFT_TOO_FAR;
		Record.m_HasServiceStatus = true;
	}
	*pOut = Record;
	return EVerdict::OK;
}

SNotice NoticeOf(const SRecord &Record, int64_t Now)
{
	SNotice Notice;
	if(!Record.m_HasServiceStatus || !Record.m_Status.m_KnownText || Now >= Record.m_Status.m_LiftAt)
		return Notice;
	Notice.m_Level = Record.m_Status.m_Level;
	Notice.m_Text = Record.m_Status.m_Text;
	Notice.m_Ref = Record.m_Status.m_Ref;
	Notice.m_Since = Record.m_Status.m_Since;
	Notice.m_NextUpdateBy = Record.m_Status.m_NextUpdateBy;
	return Notice;
}

}
