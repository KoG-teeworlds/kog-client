#include "kog_policy_fetch.h"

#include "kog_trust_pins.h"

#include <base/io.h>
#include <base/log.h>
#include <base/secure.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/http.h>
#include <engine/shared/config.h>
#include <engine/shared/kog_trust.h>
#include <engine/storage.h>

#include <game/kog_version.h>

#include <algorithm>
#include <cstdio>
#include <ctime>

namespace {

constexpr const char *CACHE_FILE = "kog_policy.json";
constexpr const char *SEQ_FILE = "kog_policy_seq.txt";
constexpr int64_t MIN_SECONDS_BETWEEN_FETCHES = 60;
constexpr int MAX_START_DELAY_SECONDS = 20;

struct SPinned
{
	const char *const *m_ppKeys;
	size_t m_Num;
};

SPinned PinnedRoots()
{
	if(str_comp(KOG_CLIENT_CHANNEL, "canary") == 0)
		return {KOG_TRUST_ANCHORS_CANARY, std::size(KOG_TRUST_ANCHORS_CANARY)};
	if(str_comp(KOG_CLIENT_CHANNEL, "dev") == 0)
		return {KOG_TRUST_ANCHORS_DEV, std::size(KOG_TRUST_ANCHORS_DEV)};
	return {KOG_TRUST_ANCHORS_STABLE, std::size(KOG_TRUST_ANCHORS_STABLE)};
}

// The date of a request header, "Sun, 06 Nov 1994 08:49:37 GMT", with the names written here and not those of the locale
void HttpDate(int64_t Time, char *pBuf, size_t Size)
{
	static const char *const s_apDays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
	static const char *const s_apMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	const time_t Seconds = static_cast<time_t>(Time);
	tm Parts;
#if defined(CONF_FAMILY_WINDOWS)
	gmtime_s(&Parts, &Seconds);
#else
	gmtime_r(&Seconds, &Parts);
#endif
	str_format(pBuf, static_cast<int>(Size), "%s, %02d %s %04d %02d:%02d:%02d GMT", s_apDays[Parts.tm_wday % 7], Parts.tm_mday, s_apMonths[Parts.tm_mon % 12], Parts.tm_year + 1900, Parts.tm_hour, Parts.tm_min, Parts.tm_sec);
}

}

std::vector<std::vector<uint8_t>> CKogPolicyFetch::RootKeys() const
{
	const SPinned Pinned = PinnedRoots();
	return KogTrust::AnchorsFromHex(Pinned.m_ppKeys, Pinned.m_Num).m_Keys;
}

bool CKogPolicyFetch::Enabled() const
{
	return g_Config.m_ClKogPolicy != 0 && !RootKeys().empty();
}

void CKogPolicyFetch::Init(IStorage *pStorage, IHttp *pHttp)
{
	m_pStorage = pStorage;
	m_pHttp = pHttp;
	m_aUrls[0] = std::string(KOG_UPDATE_BASE_URL) + "/" + KOG_CLIENT_CHANNEL + "/policy.json";
	m_aUrls[1] = std::string(KOG_UPDATE_FALLBACK_URL) + "/" + KOG_CLIENT_CHANNEL + "/policy.json";
	if(!Enabled())
		return;
	char *pSeq = m_pStorage->ReadFileStr(SEQ_FILE, IStorage::TYPE_SAVE);
	if(pSeq != nullptr)
	{
		long long Seq = -1;
		if(sscanf(pSeq, "%lld", &Seq) == 1 && Seq >= 0)
			m_HighestSeq = Seq;
		free(pSeq);
	}
	LoadCache();
	m_FirstFetchAt = time_timestamp() + secure_rand_below(MAX_START_DELAY_SECONDS + 1);
}

void CKogPolicyFetch::Shutdown()
{
	if(m_pRequest)
	{
		m_pRequest->Abort();
		m_pRequest = nullptr;
	}
}

void CKogPolicyFetch::NoteSeq(int64_t Seq)
{
	if(m_pHttp == nullptr || !Enabled() || m_pRequest || Seq <= m_HighestSeq || Seq > (int64_t(1) << 53))
		return;
	StartFetch();
}

void CKogPolicyFetch::StartFetch()
{
	const int64_t Now = time_timestamp();
	if(m_LastStart != 0 && Now - m_LastStart < MIN_SECONDS_BETWEEN_FETCHES)
		return;
	m_LastStart = Now;
	m_Attempt = 0;
	StartAttempt();
}

void CKogPolicyFetch::StartAttempt()
{
	if(m_Attempt >= MAX_URLS)
	{
		m_pRequest = nullptr;
		return;
	}
	m_pRequest = HttpGet(m_aUrls[m_Attempt].c_str());
	m_pRequest->KogUserAgent();
	m_pRequest->WriteToMemory();
	m_pRequest->FollowRedirects(false);
	m_pRequest->FailOnErrorStatus(false);
	m_pRequest->LogProgress(HTTPLOG::NONE);
	m_pRequest->MaxResponseSize(static_cast<int64_t>(KogPolicyDoc::MAX_DOCUMENT));
	m_pRequest->Timeout(CTimeout{10000, 0, 500, 10});
	if(m_HaveRecord && m_LastModified > 0)
	{
		char aDate[64];
		HttpDate(m_LastModified, aDate, sizeof(aDate));
		m_pRequest->HeaderString("If-Modified-Since", aDate);
	}
	m_pHttp->Run(m_pRequest);
}

void CKogPolicyFetch::Update()
{
	const int64_t Now = time_timestamp();
	if(m_FirstFetchAt != 0 && Now >= m_FirstFetchAt && !m_pRequest)
	{
		m_FirstFetchAt = 0;
		StartFetch();
	}
	if(!m_pRequest || !m_pRequest->Done())
		return;
	std::shared_ptr<IHttpRequest> pRequest = std::move(m_pRequest);
	m_pRequest = nullptr;
	if(pRequest->State() == EHttpState::DONE && pRequest->StatusCode() == 304)
		return; // the held document is still the newest one
	if(pRequest->State() == EHttpState::DONE && pRequest->StatusCode() == 200)
	{
		unsigned char *pResult;
		size_t Length;
		pRequest->Result(&pResult, &Length);
		const int Taken = Accept(reinterpret_cast<const char *>(pResult), Length, Now, false);
		if(Taken > 0)
		{
			if(const std::optional<int64_t> Modified = pRequest->ResultLastModified())
				m_LastModified = *Modified;
			SaveCache(reinterpret_cast<const char *>(pResult), Length, Now);
			return;
		}
		if(Taken == 0)
			return;
	}
	else
		log_debug("kogpolicy", "Could not fetch %s", m_aUrls[m_Attempt].c_str());
	// the next address, only after a failure
	m_Attempt++;
	StartAttempt();
}

int CKogPolicyFetch::Accept(const char *pBody, size_t Length, int64_t Now, bool FromCache)
{
	// The newest published build is the version of the signed update manifest, which this component does not read: the caps that need
	// it are checked by the servers. An empty string means unknown.
	for(const std::vector<uint8_t> &Root : RootKeys())
	{
		uint8_t aRoot[KogPolicyDoc::KEY_SIZE];
		if(Root.size() != sizeof(aRoot))
			continue;
		std::copy(Root.begin(), Root.end(), aRoot);
		KogPolicyDoc::SRecord Record;
		const int64_t LastSeq = FromCache ? -1 : m_HighestSeq;
		const KogPolicyDoc::EVerdict Verdict = KogPolicyDoc::Verify(pBody, Length, aRoot, Now, LastSeq, "", &Record);
		if(Verdict == KogPolicyDoc::EVerdict::OK)
		{
			if(Record.m_Policy.m_Channel != KOG_CLIENT_CHANNEL)
			{
				log_info("kogpolicy", "Ignoring a policy of another channel");
				return -1;
			}
			m_Record = Record;
			m_HaveRecord = true;
			m_HighestSeq = std::max(m_HighestSeq, Record.m_Policy.m_Seq);
			m_Changed = true;
			if(!FromCache)
				SaveSeq();
			log_info("kogpolicy", "Took in the policy record %lld", static_cast<long long>(Record.m_Policy.m_Seq));
			return 1;
		}
		if(Verdict == KogPolicyDoc::EVerdict::STALE_SEQ)
		{
			// the same record again, or an older one: what is held stays
			return 0;
		}
	}
	log_info("kogpolicy", "Ignoring the %s policy document: it does not verify", FromCache ? "cached" : "fetched");
	return -1;
}

void CKogPolicyFetch::SaveSeq()
{
	IOHANDLE File = m_pStorage->OpenFile(SEQ_FILE, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(File)
	{
		char aBuf[32];
		str_format(aBuf, sizeof(aBuf), "%lld\n", static_cast<long long>(m_HighestSeq));
		io_write(File, aBuf, str_length(aBuf));
		io_close(File);
	}
}

// The first line is the time it was taken in, the rest is the document as served. The certificates are checked at that time when the
// file is read again, so a revoked build stays revoked after the certificates of the policy keys have run out.
void CKogPolicyFetch::SaveCache(const char *pBody, size_t Length, int64_t Now)
{
	IOHANDLE File = m_pStorage->OpenFile(CACHE_FILE, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	char aHead[32];
	str_format(aHead, sizeof(aHead), "%lld\n", static_cast<long long>(Now));
	io_write(File, aHead, str_length(aHead));
	io_write(File, pBody, Length);
	io_close(File);
}

void CKogPolicyFetch::LoadCache()
{
	void *pData;
	unsigned Length;
	if(!m_pStorage->ReadFile(CACHE_FILE, IStorage::TYPE_SAVE, &pData, &Length))
		return;
	const char *pText = static_cast<const char *>(pData);
	const char *pNewline = static_cast<const char *>(memchr(pText, '\n', Length));
	long long TakenAt = 0;
	if(pNewline != nullptr && sscanf(pText, "%lld", &TakenAt) == 1 && TakenAt > 0)
		Accept(pNewline + 1, Length - static_cast<size_t>(pNewline + 1 - pText), TakenAt, true);
	free(pData);
}

KogPolicyDoc::SNotice CKogPolicyFetch::Notice() const
{
	if(!m_HaveRecord || g_Config.m_ClKogPolicy == 0)
		return KogPolicyDoc::SNotice();
	return KogPolicyDoc::NoticeOf(m_Record, time_timestamp());
}

KogPolicy::EDecision CKogPolicyFetch::Decision() const
{
	if(!m_HaveRecord || g_Config.m_ClKogPolicy == 0)
		return KogPolicy::EDecision::OK;
	return KogPolicy::Decide(KOG_CLIENT_VERSION, &m_Record.m_Policy, time_timestamp());
}

bool CKogPolicyFetch::UpdaterDisabled() const
{
	return m_HaveRecord && g_Config.m_ClKogPolicy != 0 && m_Record.m_Policy.m_UpdaterDisabled && !m_Record.m_Policy.m_LockdownMinSecure.empty() && time_timestamp() < m_Record.m_Policy.m_LockdownLiftAt;
}

bool CKogPolicyFetch::TakeChanged()
{
	const bool Changed = m_Changed;
	m_Changed = false;
	return Changed;
}
