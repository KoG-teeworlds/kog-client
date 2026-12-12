#include "kog_policy_fetch.h"

#include "kog_trust_pins.h"

#include <base/io.h>
#include <base/log.h>
#include <base/secure.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/console.h>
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

namespace {

CKogPolicyKeeper::SConfig MakeConfig()
{
	CKogPolicyKeeper::SConfig Config;
	Config.m_Channel = KOG_CLIENT_CHANNEL;
	const SPinned Pinned = PinnedRoots();
	for(const std::vector<uint8_t> &Key : KogTrust::AnchorsFromHex(Pinned.m_ppKeys, Pinned.m_Num).m_Keys)
	{
		CKogPolicyKeeper::SRoot Root;
		if(Key.size() == sizeof(Root.m_aKey))
		{
			std::copy(Key.begin(), Key.end(), Root.m_aKey);
			Config.m_vRoots.push_back(Root);
		}
	}
	return Config;
}

}

bool CKogPolicyFetch::Enabled() const
{
	return g_Config.m_ClKogPolicy != 0 && m_pKeeper != nullptr && m_pHttp != nullptr;
}

void CKogPolicyFetch::Init(IStorage *pStorage, IHttp *pHttp)
{
	m_pStorage = pStorage;
	m_pHttp = pHttp;
	m_aUrls[0] = std::string(KOG_UPDATE_BASE_URL) + "/" + KOG_CLIENT_CHANNEL + "/policy.json";
	m_aUrls[1] = std::string(KOG_UPDATE_FALLBACK_URL) + "/" + KOG_CLIENT_CHANNEL + "/policy.json";
	CKogPolicyKeeper::SConfig Config = MakeConfig();
	if(g_Config.m_ClKogPolicy == 0 || Config.m_vRoots.empty())
		return; // no switch or no pinned root: nothing is fetched, shown or blocked
	m_pKeeper = std::make_unique<CKogPolicyKeeper>(Config);
	char *pSeq = m_pStorage->ReadFileStr(SEQ_FILE, IStorage::TYPE_SAVE);
	m_pKeeper->LoadSeq(pSeq);
	free(pSeq);
	void *pData;
	unsigned Length;
	if(m_pStorage->ReadFile(CACHE_FILE, IStorage::TYPE_SAVE, &pData, &Length))
	{
		m_pKeeper->LoadCache(static_cast<const char *>(pData), Length);
		free(pData);
		if(m_pKeeper->HasRecord())
			m_Source = ESource::CACHE;
	}
	m_pKeeper->ScheduleFirstFetch(time_timestamp(), secure_rand_below(MAX_START_DELAY_SECONDS + 1));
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
	if(!Enabled() || m_pRequest || !m_pKeeper->WantsFetchFor(Seq))
		return;
	StartFetch();
}

void CKogPolicyFetch::StartFetch()
{
	if(!m_pKeeper->Begin(time_timestamp()))
		return;
	StartAttempt();
}

void CKogPolicyFetch::StartAttempt()
{
	if(m_pKeeper->Attempt() >= 2)
	{
		m_pRequest = nullptr;
		return;
	}
	m_pRequest = HttpGet(m_aUrls[m_pKeeper->Attempt()].c_str());
	m_pRequest->KogUserAgent();
	m_pRequest->WriteToMemory();
	m_pRequest->FollowRedirects(false);
	m_pRequest->FailOnErrorStatus(false);
	m_pRequest->LogProgress(HTTPLOG::NONE);
	m_pRequest->MaxResponseSize(static_cast<int64_t>(KogPolicyDoc::MAX_DOCUMENT));
	m_pRequest->Timeout(CTimeout{10000, 0, 500, 10});
	if(m_pKeeper->HasRecord() && m_LastModified > 0)
	{
		char aDate[64];
		HttpDate(m_LastModified, aDate, sizeof(aDate));
		m_pRequest->HeaderString("If-Modified-Since", aDate);
	}
	m_pHttp->Run(m_pRequest);
}

void CKogPolicyFetch::Update()
{
	if(!Enabled())
		return;
	const int64_t Now = time_timestamp();
	if(!m_pRequest && m_pKeeper->TakeFirstFetchDue(Now))
		StartFetch();
	if(!m_pRequest || !m_pRequest->Done())
		return;
	std::shared_ptr<IHttpRequest> pRequest = std::move(m_pRequest);
	m_pRequest = nullptr;
	const bool Answered = pRequest->State() == EHttpState::DONE;
	const char *pBody = nullptr;
	size_t Length = 0;
	if(Answered && pRequest->StatusCode() == 200)
	{
		unsigned char *pResult;
		pRequest->Result(&pResult, &Length);
		pBody = reinterpret_cast<const char *>(pResult);
	}
	const CKogPolicyKeeper::EOutcome Outcome = m_pKeeper->OnResponse(Answered ? pRequest->StatusCode() : 0, pBody, Length, Now);
	if(Outcome == CKogPolicyKeeper::EOutcome::TAKEN)
	{
		if(const std::optional<int64_t> Modified = pRequest->ResultLastModified())
			m_LastModified = *Modified;
		m_Source = m_pKeeper->Attempt() == 0 ? ESource::PRIMARY : ESource::MIRROR;
		WriteFiles();
		log_info("kogpolicy", "Took in the policy record %lld", static_cast<long long>(m_pKeeper->Record().m_Policy.m_Seq));
	}
	else if(Outcome == CKogPolicyKeeper::EOutcome::TRY_NEXT)
		StartAttempt();
	else if(Outcome == CKogPolicyKeeper::EOutcome::GIVE_UP)
		log_debug("kogpolicy", "Could not fetch the policy");
}

void CKogPolicyFetch::WriteFiles()
{
	const std::string Seq = m_pKeeper->SeqText();
	if(IOHANDLE File = m_pStorage->OpenFile(SEQ_FILE, IOFLAG_WRITE, IStorage::TYPE_SAVE))
	{
		io_write(File, Seq.data(), static_cast<unsigned>(Seq.size()));
		io_close(File);
	}
	const std::string &Cache = m_pKeeper->CacheText();
	if(IOHANDLE File = m_pStorage->OpenFile(CACHE_FILE, IOFLAG_WRITE, IStorage::TYPE_SAVE))
	{
		io_write(File, Cache.data(), static_cast<unsigned>(Cache.size()));
		io_close(File);
	}
}

KogPolicyDoc::SNotice CKogPolicyFetch::Notice() const
{
	if(!Enabled() || !m_pKeeper->HasRecord())
		return KogPolicyDoc::SNotice();
	return KogPolicyDoc::NoticeOf(m_pKeeper->Record(), time_timestamp());
}

KogPolicy::EDecision CKogPolicyFetch::Decision() const
{
	if(!Enabled() || !m_pKeeper->HasRecord())
		return KogPolicy::EDecision::OK;
	return KogPolicy::Decide(KOG_CLIENT_VERSION, &m_pKeeper->Record().m_Policy, time_timestamp());
}

bool CKogPolicyFetch::UpdaterDisabled() const
{
	if(!Enabled() || !m_pKeeper->HasRecord())
		return false;
	const KogPolicy::SPolicy &Policy = m_pKeeper->Record().m_Policy;
	return Policy.m_UpdaterDisabled && !Policy.m_LockdownMinSecure.empty() && time_timestamp() < Policy.m_LockdownLiftAt;
}

void CKogPolicyFetch::PrintStatus(IConsole *pConsole) const
{
	const auto Say = [pConsole](const char *pText) { pConsole->Print(IConsole::OUTPUT_LEVEL_STANDARD, "kogpolicy", pText); };
	char aBuf[256];
	if(g_Config.m_ClKogPolicy == 0)
	{
		Say("The client policy is off (cl_kog_policy 0): nothing is fetched, shown or blocked.");
		return;
	}
	if(m_pKeeper == nullptr)
	{
		Say("The client policy has no pinned root for this channel: nothing is fetched, shown or blocked.");
		return;
	}
	if(!m_pKeeper->HasRecord())
	{
		str_format(aBuf, sizeof(aBuf), "No policy record is held (the highest seq seen: %lld).", static_cast<long long>(m_pKeeper->HighestSeq()));
		Say(aBuf);
		return;
	}
	const int64_t Now = time_timestamp();
	const KogPolicy::SPolicy &Policy = m_pKeeper->Record().m_Policy;
	const char *apSource[] = {"none", "the cache", "the first address", "the mirror"};
	str_format(aBuf, sizeof(aBuf), "Held record: seq %lld, channel %s, taken in %lld s ago from %s, issued %lld, expires %lld.", static_cast<long long>(Policy.m_Seq), Policy.m_Channel.c_str(), static_cast<long long>(Now - m_pKeeper->TakenAt()), apSource[static_cast<int>(m_Source)], static_cast<long long>(Policy.m_Issued), static_cast<long long>(Policy.m_Expires));
	Say(aBuf);
	const char *apDecision[] = {"ok", "soft (update soon)", "hard (this version must be updated)"};
	str_format(aBuf, sizeof(aBuf), "This build (%s): %s.", KOG_CLIENT_VERSION, apDecision[static_cast<int>(Decision())]);
	Say(aBuf);
	const KogPolicyDoc::SNotice Notice = KogPolicyDoc::NoticeOf(m_pKeeper->Record(), Now);
	if(Notice.m_Level == KogPolicyDoc::ELevel::NONE)
		Say("Notice of an incident: none.");
	else
	{
		const char *apLevel[] = {"none", "l1_pause_writes", "l2_personal_data", "l3_full"};
		const char *apState[] = {"unknown_yet", "precaution", "no_evidence_of_access", "data_may_be_affected"};
		str_format(aBuf, sizeof(aBuf), "Notice of an incident: %s, %s, ref %s, since %lld, next update by %lld, lifted at %lld.", apLevel[static_cast<int>(Notice.m_Level)], apState[static_cast<int>(Notice.m_Text)], Notice.m_Ref.c_str(), static_cast<long long>(Notice.m_Since), static_cast<long long>(Notice.m_NextUpdateBy), static_cast<long long>(m_pKeeper->Record().m_Status.m_LiftAt));
		Say(aBuf);
	}
	if(!Policy.m_LockdownMinSecure.empty())
	{
		str_format(aBuf, sizeof(aBuf), "Lockdown: builds older than %s until %lld%s.", Policy.m_LockdownMinSecure.c_str(), static_cast<long long>(Policy.m_LockdownLiftAt), Policy.m_UpdaterDisabled ? ", the updater is off" : "");
		Say(aBuf);
	}
}
