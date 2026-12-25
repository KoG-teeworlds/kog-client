#include "kog_policy_keeper.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

void CKogPolicyKeeper::LoadSeq(const char *pText)
{
	long long Seq = -1;
	if(pText != nullptr && sscanf(pText, "%lld", &Seq) == 1 && Seq >= 0 && Seq <= MAX_SEQ)
		m_HighestSeq = std::max<int64_t>(m_HighestSeq, Seq);
}

void CKogPolicyKeeper::LoadCache(const char *pText, size_t Length)
{
	const char *pNewline = pText != nullptr ? static_cast<const char *>(memchr(pText, '\n', Length)) : nullptr;
	long long TakenAt = 0;
	if(pNewline == nullptr || sscanf(pText, "%lld", &TakenAt) != 1 || TakenAt <= 0)
		return;
	// the certificates are checked at the time that the record was taken in, so a revoked build stays revoked after they have run out
	Accept(pNewline + 1, Length - static_cast<size_t>(pNewline + 1 - pText), TakenAt, true);
}

bool CKogPolicyKeeper::TakeFirstFetchDue(int64_t Now)
{
	if(m_FirstFetchAt == 0 || Now < m_FirstFetchAt)
		return false;
	m_FirstFetchAt = 0;
	return true;
}

bool CKogPolicyKeeper::WantsFetchFor(int64_t Seq) const
{
	return Seq > m_HighestSeq && Seq <= MAX_SEQ;
}

bool CKogPolicyKeeper::Begin(int64_t Now)
{
	if(m_LastStart != 0 && Now - m_LastStart < m_Config.m_MinSecondsBetweenFetches)
		return false;
	m_LastStart = Now;
	m_Attempt = 0;
	return true;
}

CKogPolicyKeeper::EOutcome CKogPolicyKeeper::OnResponse(int Status, const char *pBody, size_t Length, int64_t Now)
{
	if(Status == 304)
		return EOutcome::KEEP;
	if(Status == 200 && pBody != nullptr)
	{
		const ETaken Taken = Accept(pBody, Length, Now, false);
		if(Taken == ETaken::YES)
		{
			m_TakenAt = Now;
			m_CacheText = std::to_string(static_cast<long long>(Now)) + "\n" + std::string(pBody, Length);
			return EOutcome::TAKEN;
		}
		if(Taken == ETaken::STALE)
			return EOutcome::KEEP; // the same record again, or an older one: what is held stays
	}
	// a failure, a status that is not an answer, or a document that does not verify: the next address, only now
	m_Attempt++;
	return m_Attempt < m_Config.m_NumUrls ? EOutcome::TRY_NEXT : EOutcome::GIVE_UP;
}

CKogPolicyKeeper::ETaken CKogPolicyKeeper::Accept(const char *pBody, size_t Length, int64_t Now, bool FromCache)
{
	if(Length > KogPolicyDoc::MAX_DOCUMENT)
		return ETaken::NO;
	bool Stale = false;
	for(const SRoot &Root : m_Config.m_vRoots)
	{
		KogPolicyDoc::SRecord Record;
		// a cached record may be the one held (same seq), never an older one
		const int64_t LastSeq = FromCache ? std::max<int64_t>(m_HighestSeq - 1, -1) : m_HighestSeq;
		// The newest published build is the version of the signed update manifest, which the client does not read here: the caps that need it
		// are checked by the servers. An empty string means unknown.
		const KogPolicyDoc::EVerdict Verdict = KogPolicyDoc::Verify(pBody, Length, Root.m_aKey, Now, LastSeq, "", &Record);
		if(Verdict == KogPolicyDoc::EVerdict::STALE_SEQ)
		{
			Stale = true;
			continue;
		}
		if(Verdict != KogPolicyDoc::EVerdict::OK || Record.m_Policy.m_Channel != m_Config.m_Channel)
			continue;
		if(Record.m_Policy.m_Seq > MAX_SEQ)
			return ETaken::NO;
		if(!FromCache && m_Config.m_MaxSeqJump > 0 && Record.m_Policy.m_Seq - std::max<int64_t>(m_HighestSeq, 0) > m_Config.m_MaxSeqJump)
			return ETaken::NO;
		m_Record = Record;
		m_HaveRecord = true;
		m_HighestSeq = std::max(m_HighestSeq, Record.m_Policy.m_Seq);
		m_Changed = true;
		if(FromCache)
		{
			m_TakenAt = Now;
			m_CacheText = std::to_string(static_cast<long long>(Now)) + "\n" + std::string(pBody, Length);
		}
		return ETaken::YES;
	}
	return Stale ? ETaken::STALE : ETaken::NO;
}

std::string CKogPolicyKeeper::SeqText() const
{
	return std::to_string(static_cast<long long>(m_HighestSeq)) + "\n";
}

bool CKogPolicyKeeper::TakeChanged()
{
	const bool Changed = m_Changed;
	m_Changed = false;
	return Changed;
}
