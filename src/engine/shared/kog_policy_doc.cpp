#include "kog_policy_doc.h"

#include <base/hash.h>
#include <base/mem.h>
#include <base/str.h>

#include <engine/external/monocypher/monocypher-ed25519.h>
#include <engine/shared/kog_policy_json.h>
#include <engine/shared/kog_trust.h>
#include <engine/shared/kog_update.h>

#include <cstring>
#include <set>
#include <vector>

namespace KogPolicyDoc {

namespace {

using KogPolicyJson::CTree;
using KogPolicyJson::EType;
using KogPolicyJson::SValue;

constexpr const char RECORD_DOMAIN[] = "kog-client-policy-v1";
constexpr const char CERT_DOMAIN[] = "kog-policy-cert-v1";
constexpr int SIGNATURE_SIZE = 64;
constexpr size_t MAX_ENTRIES = 8; // certificates and signatures: more are refused
constexpr size_t MAX_STRING = 64; // build strings, ids and references

bool IsType(const SValue *pValue, EType Type)
{
	return pValue != nullptr && pValue->m_Type == Type;
}
bool IsPresent(const SValue *pValue)
{
	return pValue != nullptr && pValue->m_Type != EType::NUL;
}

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

bool DecodeBase64(const SValue *pValue, std::vector<uint8_t> *pOut)
{
	if(!IsType(pValue, EType::STRING) || pValue->m_String.empty() || pValue->m_String.size() > MAX_DOCUMENT)
		return false;
	pOut->assign(pValue->m_String.size(), 0);
	const int Size = KogTrust::Base64Decode(pOut->data(), pOut->size(), pValue->m_String.data(), pValue->m_String.size());
	if(Size <= 0)
		return false;
	pOut->resize(static_cast<size_t>(Size));
	return true;
}

bool DecodeFixed(const SValue *pValue, uint8_t *pOut, size_t Size)
{
	if(!IsType(pValue, EType::STRING) || pValue->m_String.size() > 192)
		return false;
	uint8_t aBuf[96];
	const int Got = KogTrust::Base64Decode(aBuf, sizeof(aBuf), pValue->m_String.data(), pValue->m_String.size());
	if(Got < 0 || static_cast<size_t>(Got) != Size)
		return false;
	mem_copy(pOut, aBuf, Size);
	return true;
}

struct SKey
{
	std::string m_Id;
	uint8_t m_aKey[KEY_SIZE] = {};
};

ELevel LevelOf(const std::string &Name)
{
	if(Name == "l1_pause_writes")
		return ELevel::L1_PAUSE_WRITES;
	if(Name == "l2_personal_data")
		return ELevel::L2_PERSONAL_DATA;
	if(Name == "l3_full")
		return ELevel::L3_FULL;
	return ELevel::NONE;
}

bool TextOf(const std::string &Id, EState *pText)
{
	if(Id == "unknown_yet")
		*pText = EState::UNKNOWN_YET;
	else if(Id == "precaution")
		*pText = EState::PRECAUTION;
	else if(Id == "no_evidence_of_access")
		*pText = EState::NO_EVIDENCE_OF_ACCESS;
	else if(Id == "data_may_be_affected")
		*pText = EState::DATA_MAY_BE_AFFECTED;
	else
		return false;
	return true;
}

// The keys that a document names, as far as the root signed them: a certificate that the root did not sign, that is outside its dates, whose
// id does not fit its key, that is not for a policy key or that is not exactly the strict JSON is not a key. A bad certificate is skipped, never an error.
std::vector<SKey> ReadKeys(const CTree &Doc, const SValue *pCerts, const uint8_t (&aRootKey)[KEY_SIZE], int64_t Now)
{
	std::vector<SKey> vKeys;
	if(!IsType(pCerts, EType::ARRAY))
		return vKeys;
	for(size_t i = 0; i < pCerts->m_vItems.size(); i++)
	{
		const SValue *pCert = Doc.Item(*pCerts, i);
		std::vector<uint8_t> Payload;
		uint8_t aSig[SIGNATURE_SIZE];
		if(!IsType(pCert, EType::OBJECT) || !DecodeBase64(Doc.Member(*pCert, "payload"), &Payload) || !DecodeFixed(Doc.Member(*pCert, "sig"), aSig, sizeof(aSig)))
			continue;
		const std::vector<uint8_t> Message = Signed(CERT_DOMAIN, sizeof(CERT_DOMAIN) - 1, Payload);
		if(crypto_ed25519_check(aSig, aRootKey, Message.data(), Message.size()) != 0)
			continue;
		CTree Body;
		if(!Body.Parse(reinterpret_cast<const char *>(Payload.data()), Payload.size()) || Body.Root().m_Type != EType::OBJECT ||
			!CTree::OnlyKeys(Body.Root(), {"v", "id", "pub", "role", "not_before", "not_after"}))
			continue;
		const SValue *pRole = Body.Member(Body.Root(), "role");
		const SValue *pId = Body.Member(Body.Root(), "id");
		const SValue *pNotBefore = Body.Member(Body.Root(), "not_before");
		const SValue *pNotAfter = Body.Member(Body.Root(), "not_after");
		SKey Key;
		if(!IsType(pRole, EType::STRING) || pRole->m_String != "policy" || !IsType(pId, EType::STRING) || !IsType(pNotBefore, EType::INT) || !IsType(pNotAfter, EType::INT) || !DecodeFixed(Body.Member(Body.Root(), "pub"), Key.m_aKey, KEY_SIZE))
			continue;
		Key.m_Id = pId->m_String;
		if(!IdMatches(Key.m_Id, Key.m_aKey) || Now < pNotBefore->m_Int || Now > pNotAfter->m_Int)
			continue;
		vKeys.push_back(Key);
	}
	return vKeys;
}

}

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

	// the syntax and the keys come first, before any signature is looked at
	CTree Doc;
	if(!Doc.Parse(pText, Length) || Doc.Root().m_Type != EType::OBJECT || !CTree::OnlyKeys(Doc.Root(), {"v", "payload", "sigs", "certs"}))
		return EVerdict::BAD_JSON;
	const SValue *pSigs = Doc.Member(Doc.Root(), "sigs");
	const SValue *pCerts = Doc.Member(Doc.Root(), "certs");
	for(const SValue *pList : {pSigs, pCerts})
	{
		if(pList == nullptr)
			continue;
		if(pList->m_Type != EType::ARRAY || pList->m_vItems.size() > MAX_ENTRIES)
			return EVerdict::BAD_JSON;
		for(size_t i = 0; i < pList->m_vItems.size(); i++)
		{
			const SValue *pItem = Doc.Item(*pList, i);
			const bool Sig = pList == pSigs;
			if(!IsType(pItem, EType::OBJECT) || !CTree::OnlyKeys(*pItem, Sig ? std::initializer_list<const char *>{"id", "sig"} : std::initializer_list<const char *>{"payload", "sig"}))
				return EVerdict::BAD_JSON;
		}
	}
	std::vector<uint8_t> Payload;
	if(!DecodeBase64(Doc.Member(Doc.Root(), "payload"), &Payload))
		return EVerdict::BAD_JSON;
	CTree Rec;
	if(!Rec.Parse(reinterpret_cast<const char *>(Payload.data()), Payload.size()))
		return EVerdict::BAD_JSON;
	const SValue &RecordRoot = Rec.Root();
	const SValue *pDocVersion = Doc.Member(Doc.Root(), "v");
	const SValue *pRecVersion = Rec.Member(RecordRoot, "v");
	if(!IsType(pDocVersion, EType::INT) || pDocVersion->m_Int != 1 || RecordRoot.m_Type != EType::OBJECT || !IsType(pRecVersion, EType::INT) || pRecVersion->m_Int != 1)
		return EVerdict::BAD_VERSION;
	const SValue *pLockdown = Rec.Member(RecordRoot, "lockdown");
	if(!CTree::OnlyKeys(RecordRoot, {"v", "channel", "seq", "issued", "expires", "min_build", "revoked_builds", "grace_until", "reason", "advisory", "lockdown", "updater_disabled", "service_status"}) ||
		(IsType(pLockdown, EType::OBJECT) && !CTree::OnlyKeys(*pLockdown, {"min_secure_build", "lift_at"})))
		return EVerdict::BAD_RECORD;

	const std::vector<SKey> vKeys = ReadKeys(Doc, pCerts, aRootKey, Now);

	const SValue *pChannel = Rec.Member(RecordRoot, "channel");
	const SValue *pSeq = Rec.Member(RecordRoot, "seq");
	const SValue *pIssued = Rec.Member(RecordRoot, "issued");
	const SValue *pExpires = Rec.Member(RecordRoot, "expires");
	if(!IsType(pChannel, EType::STRING) || !IsType(pSeq, EType::INT) || !IsType(pIssued, EType::INT) || !IsType(pExpires, EType::INT) || pExpires->m_Int <= pIssued->m_Int)
		return EVerdict::BAD_RECORD;
	SRecord Record;
	KogPolicy::SPolicy &Policy = Record.m_Policy;
	Policy.m_Channel = pChannel->m_String;
	if(Policy.m_Channel != "stable" && Policy.m_Channel != "canary" && Policy.m_Channel != "dev")
		return EVerdict::BAD_RECORD;
	Policy.m_Seq = pSeq->m_Int;
	Policy.m_Issued = pIssued->m_Int;
	Policy.m_Expires = pExpires->m_Int;

	// the signatures: each key counts once
	std::set<std::string> Good;
	if(pSigs != nullptr)
	{
		const std::vector<uint8_t> Message = Signed(RECORD_DOMAIN, sizeof(RECORD_DOMAIN) - 1, Payload);
		for(size_t i = 0; i < pSigs->m_vItems.size(); i++)
		{
			const SValue *pSig = Doc.Item(*pSigs, i);
			const SValue *pId = Doc.Member(*pSig, "id");
			uint8_t aSig[SIGNATURE_SIZE];
			if(!IsType(pId, EType::STRING) || !DecodeFixed(Doc.Member(*pSig, "sig"), aSig, sizeof(aSig)))
				continue;
			for(const SKey &Key : vKeys)
			{
				if(Key.m_Id == pId->m_String && crypto_ed25519_check(aSig, Key.m_aKey, Message.data(), Message.size()) == 0)
					Good.insert(Key.m_Id);
			}
		}
	}

	const SValue *pUpdaterDisabled = Rec.Member(RecordRoot, "updater_disabled");
	const bool Strong = IsPresent(pLockdown) || (IsPresent(pUpdaterDisabled) && !(pUpdaterDisabled->m_Type == EType::BOOL && !pUpdaterDisabled->m_Bool));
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
	const bool NewestKnown = KogPolicy::ParseBuild(pNewest);
	const SValue *pRevoked = Rec.Member(RecordRoot, "revoked_builds");
	if(IsPresent(pRevoked))
	{
		if(!IsType(pRevoked, EType::ARRAY) || pRevoked->m_vItems.size() > static_cast<size_t>(KogPolicy::MAX_REVOKED))
			return EVerdict::CAP_TOO_MANY_REVOKED;
		for(size_t i = 0; i < pRevoked->m_vItems.size(); i++)
		{
			const SValue *pBuild = Rec.Item(*pRevoked, i);
			if(!IsType(pBuild, EType::STRING) || !SameChannelBuild(pBuild->m_String, Policy.m_Channel))
				return EVerdict::BAD_RECORD;
			if(pBuild->m_String == pNewest)
				return EVerdict::CAP_REVOKE_NEWEST;
			Policy.m_RevokedBuilds.push_back(pBuild->m_String);
		}
	}
	const SValue *pMin = Rec.Member(RecordRoot, "min_build");
	if(IsPresent(pMin) && !(IsType(pMin, EType::STRING) && pMin->m_String.empty()))
	{
		if(!IsType(pMin, EType::STRING) || !SameChannelBuild(pMin->m_String, Policy.m_Channel))
			return EVerdict::BAD_RECORD;
		if(NewestKnown && Above(pMin->m_String, pNewest))
			return EVerdict::CAP_MIN_ABOVE_NEWEST;
		Policy.m_MinBuild = pMin->m_String;
	}
	const SValue *pGrace = Rec.Member(RecordRoot, "grace_until");
	if(IsPresent(pGrace))
	{
		if(!IsType(pGrace, EType::INT))
			return EVerdict::BAD_RECORD;
		Policy.m_GraceUntil = pGrace->m_Int;
	}
	const SValue *pReason = Rec.Member(RecordRoot, "reason");
	if(IsPresent(pReason))
	{
		if(!IsType(pReason, EType::STRING) || pReason->m_String.size() > MAX_STRING)
			return EVerdict::BAD_RECORD;
		Policy.m_Reason = pReason->m_String;
	}
	const SValue *pAdvisory = Rec.Member(RecordRoot, "advisory");
	if(IsPresent(pAdvisory))
	{
		if(!IsType(pAdvisory, EType::STRING) || pAdvisory->m_String.size() > MAX_STRING)
			return EVerdict::BAD_RECORD;
		Policy.m_Advisory = pAdvisory->m_String;
	}
	if(IsPresent(pLockdown))
	{
		const SValue *pSecure = Rec.Member(*pLockdown, "min_secure_build");
		const SValue *pLift = Rec.Member(*pLockdown, "lift_at");
		if(!IsType(pLockdown, EType::OBJECT) || !IsType(pSecure, EType::STRING) || !SameChannelBuild(pSecure->m_String, Policy.m_Channel) || !IsType(pLift, EType::INT))
			return EVerdict::BAD_RECORD;
		if(NewestKnown && Above(pSecure->m_String, pNewest))
			return EVerdict::CAP_LOCKDOWN_ABOVE_NEWEST;
		if(pLift->m_Int > Policy.m_Issued + MAX_LIFT_SECONDS)
			return EVerdict::CAP_LIFT_TOO_FAR;
		Policy.m_LockdownMinSecure = pSecure->m_String;
		Policy.m_LockdownLiftAt = pLift->m_Int;
	}
	if(IsPresent(pUpdaterDisabled))
	{
		if(!IsType(pUpdaterDisabled, EType::BOOL))
			return EVerdict::BAD_RECORD;
		Policy.m_UpdaterDisabled = pUpdaterDisabled->m_Bool;
		// it ends with the lockdown, at its lift time, so it cannot stand alone
		if(Policy.m_UpdaterDisabled && Policy.m_LockdownMinSecure.empty())
			return EVerdict::BAD_RECORD;
	}
	const SValue *pStatus = Rec.Member(RecordRoot, "service_status");
	if(IsPresent(pStatus))
	{
		// exactly these six keys: there is no place for free text
		const SValue *pLevel = Rec.Member(*pStatus, "level");
		const SValue *pRef = Rec.Member(*pStatus, "ref");
		const SValue *pSince = Rec.Member(*pStatus, "since");
		const SValue *pNext = Rec.Member(*pStatus, "next_update_by");
		const SValue *pTextId = Rec.Member(*pStatus, "text_id");
		const SValue *pLiftAt = Rec.Member(*pStatus, "lift_at");
		if(!IsType(pStatus, EType::OBJECT) || pStatus->m_vMembers.size() != 6 || !CTree::OnlyKeys(*pStatus, {"level", "ref", "since", "next_update_by", "text_id", "lift_at"}))
			return EVerdict::BAD_RECORD;
		if(!IsType(pLevel, EType::STRING) || LevelOf(pLevel->m_String) == ELevel::NONE || !IsType(pRef, EType::STRING) || pRef->m_String.empty() || pRef->m_String.size() > 40 ||
			!IsType(pTextId, EType::STRING) || pTextId->m_String.size() > MAX_STRING || !IsType(pSince, EType::INT) || !IsType(pNext, EType::INT) || !IsType(pLiftAt, EType::INT))
			return EVerdict::BAD_RECORD;
		SServiceStatus &Status = Record.m_Status;
		Status.m_Level = LevelOf(pLevel->m_String);
		Status.m_Ref = pRef->m_String;
		Status.m_Since = pSince->m_Int;
		Status.m_NextUpdateBy = pNext->m_Int;
		Status.m_LiftAt = pLiftAt->m_Int;
		Status.m_TextId = pTextId->m_String;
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
