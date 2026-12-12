#include "kog_network.h"

#include <algorithm>
#include <cstring>

namespace KogNetwork
{
	int64_t BackoffDelayMs(const SBackoff &Params, int Failures, int64_t RetryAfterMs, float Unit)
	{
		Failures = std::max(Failures, 1);
		const float Spread = Unit >= 0.0f && Unit < 1.0f ? Unit : 0.5f; // a number that is not in [0, 1) is the middle: no jitter
		int64_t Delay = std::max<int64_t>(Params.m_BaseMs, 1);
		for(int i = 1; i < Failures && Delay < Params.m_CapMs; i++)
			Delay *= std::max(Params.m_Factor, 1);
		Delay = std::min(Delay, Params.m_CapMs);
		// +- Jitter around the delay, and the cap holds after it
		const float Factor = 1.0f + Params.m_Jitter * (2.0f * Spread - 1.0f);
		Delay = std::min<int64_t>((int64_t)((float)Delay * Factor), Params.m_CapMs);
		Delay = std::max(Delay, Params.m_MinMs);
		if(RetryAfterMs > 0)
			Delay = std::max(Delay, std::min(RetryAfterMs, Params.m_MaxRetryAfterMs));
		return Delay;
	}

	namespace
	{
		constexpr uint32_t Bit(EService Service) { return 1u << (unsigned)Service; }

		// What each level of the notice pauses, as data (infra-github docs/EMERGENCY-LOCKDOWN.md, sections 3.1 to 3.3):
		// L1 pauses writes (new accounts, profile changes, exports, name claims, event writes): sign-in, news and the server list go on.
		// L2 pauses login and the pages of personal data (guest play and public reads go on).
		// L3 pauses everything of the website and its services, login and news included.
		constexpr uint32_t PAUSED_BY_LEVEL[] = {
			0, // NONE
			Bit(EService::EVENTS), // L1_PAUSE_WRITES
			Bit(EService::LOGIN) | Bit(EService::EVENTS), // L2_PERSONAL_DATA
			Bit(EService::SERVER_LIST) | Bit(EService::LOGIN) | Bit(EService::NEWS) | Bit(EService::EVENTS) | Bit(EService::UPDATES), // L3_FULL
		};
	}

	bool PausesService(EPauseLevel Level, EService Service)
	{
		if((unsigned)Level >= sizeof(PAUSED_BY_LEVEL) / sizeof(PAUSED_BY_LEVEL[0]) || Service >= EService::COUNT)
			return false;
		return (PAUSED_BY_LEVEL[(unsigned)Level] & Bit(Service)) != 0;
	}

	const char *KindName(EKind Kind)
	{
		switch(Kind)
		{
		case EKind::CONNECTING: return "connecting";
		case EKind::CONNECTED: return "connected";
		case EKind::DEGRADED: return "degraded";
		case EKind::RECONNECTING: return "reconnecting";
		case EKind::OFFLINE: return "offline";
		case EKind::PAUSED: return "paused";
		}
		return "unknown";
	}

	const char *ServiceName(EService Service)
	{
		switch(Service)
		{
		case EService::SERVER_LIST: return "server list";
		case EService::LOGIN: return "login";
		case EService::NEWS: return "news";
		case EService::EVENTS: return "events";
		case EService::UPDATES: return "updates";
		case EService::COUNT: break;
		}
		return "unknown";
	}

	void CState::Start(int64_t Now)
	{
		m_View = SView();
		m_View.m_Since = Now;
	}

	bool CState::IsPaused(EService Service) const
	{
		return PausesService(m_View.m_PauseLevel, Service);
	}

	bool CState::ShouldAttempt(EService Service, int64_t Now) const
	{
		if(Service >= EService::COUNT || IsPaused(Service))
			return false;
		return Now >= m_View.m_aServices[(int)Service].m_NextAttempt;
	}

	bool CState::Usable(EService Service) const
	{
		if(Service >= EService::COUNT || IsPaused(Service))
			return false;
		const SServiceView &S = m_View.m_aServices[(int)Service];
		return S.m_Asked ? S.m_Ok : true;
	}

	void CState::OnSuccess(EService Service, int64_t Now)
	{
		if(Service >= EService::COUNT)
			return;
		SServiceView &S = m_View.m_aServices[(int)Service];
		S.m_Asked = true;
		S.m_Ok = true;
		S.m_Failures = 0;
		S.m_LastOk = Now;
		S.m_NextAttempt = 0; // the caller's own refresh interval decides when to ask again
		Recompute(Now);
	}

	void CState::OnFailure(EService Service, EReason Reason, int64_t RetryAfterMs, float Unit, int64_t Now)
	{
		if(Service >= EService::COUNT)
			return;
		SServiceView &S = m_View.m_aServices[(int)Service];
		S.m_Asked = true;
		S.m_Ok = false;
		S.m_Failures = std::min(S.m_Failures + 1, 1000);
		S.m_Reason = Reason == EReason::UnknownValue ? EReason::GenericUnavailable : Reason;
		// A reason that retrying does not help (a bad signature, a refusal) waits the longest, the others grow from the base
		const SReasonInfo *pInfo = ReasonInfo(S.m_Reason);
		const int Failures = pInfo != nullptr && !pInfo->m_Retryable ? 1000 : S.m_Failures;
		S.m_NextAttempt = Now + BackoffDelayMs(m_Backoff, Failures, RetryAfterMs, Unit);
		Recompute(Now);
	}

	void CState::SetPause(EPauseLevel Level, EPauseText Text, int64_t Now)
	{
		m_View.m_PauseLevel = Level;
		m_View.m_PauseText = Text;
		Recompute(Now);
	}

	void CState::Recompute(int64_t Now)
	{
		int Asked = 0, Ok = 0, Failing = 0, MaxFailures = 0;
		int64_t Next = 0;
		int64_t LastFailureAt = 0;
		EReason Reason = EReason::UnknownValue;
		for(int i = 0; i < NUM_SERVICES; i++)
		{
			const SServiceView &S = m_View.m_aServices[i];
			if(!S.m_Asked || IsPaused((EService)i))
				continue;
			Asked++;
			if(S.m_Ok)
			{
				Ok++;
				continue;
			}
			Failing++;
			MaxFailures = std::max(MaxFailures, S.m_Failures);
			if(Next == 0 || S.m_NextAttempt < Next)
				Next = S.m_NextAttempt;
			// the reason shown is the one of the service that failed last (the one with the latest next attempt is a fair proxy)
			if(S.m_NextAttempt >= LastFailureAt)
			{
				LastFailureAt = S.m_NextAttempt;
				Reason = S.m_Reason;
			}
		}

		EKind Kind;
		int Attempt = 0;
		int64_t NextRetry = 0;
		if(m_View.m_PauseLevel != EPauseLevel::NONE)
			Kind = EKind::PAUSED;
		else if(Asked == 0)
			Kind = EKind::CONNECTING;
		else if(Failing == 0)
			Kind = EKind::CONNECTED;
		else if(Ok > 0)
		{
			Kind = EKind::DEGRADED;
		}
		else if(MaxFailures >= OFFLINE_AFTER)
			Kind = EKind::OFFLINE;
		else
		{
			Kind = EKind::RECONNECTING;
			Attempt = MaxFailures;
			NextRetry = Next;
		}
		if(Kind != m_View.m_Kind)
			m_View.m_Since = Now;
		m_View.m_Kind = Kind;
		m_View.m_Attempt = Attempt;
		m_View.m_NextRetry = NextRetry;
		m_View.m_Reason = Failing > 0 ? Reason : EReason::UnknownValue;
	}

	namespace
	{
		char gs_aSummary[96] = "starting";
	}

	void SetSummary(const char *pText)
	{
		if(pText == nullptr)
			return;
		const size_t Length = std::min(std::strlen(pText), sizeof(gs_aSummary) - 1);
		std::memcpy(gs_aSummary, pText, Length);
		gs_aSummary[Length] = '\0';
	}

	const char *Summary()
	{
		return gs_aSummary;
	}
}
