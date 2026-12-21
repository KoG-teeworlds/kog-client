#ifndef ENGINE_SHARED_KOG_NETWORK_H
#define ENGINE_SHARED_KOG_NETWORK_H

#include "kog_reasons.h"

#include <cstdint>

// The state of the client's connection to the KoG Global Network: the services behind the KoG website (server list, login,
// news, events, updates). There is no persistent connection: each service is asked now and then over HTTPS, and this is the
// one typed state machine that turns the answers into what the player sees (docs/NETWORK-STATE.md).
//
// It is a pure model: no clock, no random numbers, no I/O. The caller passes the time (milliseconds, any steady clock) and one
// random number in [0, 1) for the jitter of a retry, so a test drives it with a fake transport and a fake clock.
// It never blocks anything: joining a game server does not ask it, and a state of Offline only means that these services are
// not available; the vanilla, DDNet and KoG game servers keep working.
namespace KogNetwork
{
	enum class EService : uint8_t
	{
		SERVER_LIST, // the signed list of KoG servers
		LOGIN, // Log in with KoG and the devices of the account
		NEWS,
		EVENTS, // the event calendar
		UPDATES, // the update check and the release notes
		COUNT,
	};
	inline constexpr int NUM_SERVICES = (int)EService::COUNT;

	enum class EKind : uint8_t
	{
		CONNECTING, // no service has answered yet
		CONNECTED, // every service that was asked answered
		DEGRADED, // some answered, some did not
		RECONNECTING, // none answered, and we are still trying with growing waits
		OFFLINE, // none answered for several attempts
		PAUSED, // a signed notice of an incident says KoG paused services (the lockdown of the client policy)
	};

	// The levels and the reviewed state sentences of the service notice of the client policy (protocol docs/CLIENT-POLICY.md): the
	// client never shows free text of a notice. The player reads one generic sentence ("Some or all KoG services are paused while we
	// fix a problem.") and the sentence of the state.
	enum class EPauseLevel : uint8_t
	{
		NONE,
		L1_PAUSE_WRITES, // writes are paused (events claims, name claims, ...); sign-in, news and the server list go on
		L2_PERSONAL_DATA, // login and the services of personal data are paused; public reads go on
		L3_FULL, // every KoG service is paused, login and news included
	};

	enum class EPauseText : uint8_t
	{
		UNKNOWN_YET,
		PRECAUTION,
		NO_EVIDENCE_OF_ACCESS,
		DATA_MAY_BE_AFFECTED,
	};

	// Exponential backoff with jitter. The wait before attempt number Failures + 1 is Base * Factor^(Failures - 1), at most Cap,
	// spread by +- Jitter so that many clients do not come back together, never below Min (no busy loop), and never sooner than
	// the Retry-After of the service (itself capped at MaxRetryAfter, so a wrong header cannot silence the client for days).
	struct SBackoff
	{
		int64_t m_BaseMs = 2000;
		int m_Factor = 2;
		int64_t m_CapMs = 5 * 60 * 1000;
		float m_Jitter = 0.25f;
		int64_t m_MinMs = 1000;
		int64_t m_MaxRetryAfterMs = 60 * 60 * 1000;
	};

	// Unit is a random number in [0, 1); Failures is the number of failed attempts in a row (at least 1)
	int64_t BackoffDelayMs(const SBackoff &Params, int Failures, int64_t RetryAfterMs, float Unit);

	// Failed attempts of every service, in a row, before the state says Offline and not Reconnecting
	inline constexpr int OFFLINE_AFTER = 4;

	struct SServiceView
	{
		bool m_Asked = false; // has answered or failed at least once
		bool m_Ok = false; // the last answer was good
		int m_Failures = 0; // failed attempts in a row
		EReason m_Reason = EReason::UnknownValue; // of the last failure
		int64_t m_LastOk = 0;
		int64_t m_NextAttempt = 0; // not before this time
	};

	struct SView
	{
		EKind m_Kind = EKind::CONNECTING;
		int64_t m_Since = 0; // when the state began
		int m_Attempt = 0; // Reconnecting: the failed attempts in a row
		int64_t m_NextRetry = 0; // Reconnecting: the earliest next attempt of any service; 0 when not
		EReason m_Reason = EReason::UnknownValue; // Degraded, Reconnecting, Offline: the last failure
		EPauseLevel m_PauseLevel = EPauseLevel::NONE;
		EPauseText m_PauseText = EPauseText::UNKNOWN_YET;
		SServiceView m_aServices[NUM_SERVICES];
	};

	class CState
	{
	public:
		explicit CState(const SBackoff &Backoff = SBackoff()) :
			m_Backoff(Backoff) {}

		void Start(int64_t Now);
		// Whether a caller should start a request for the service now: it is not before its next attempt time. A service that is
		// paused is never due.
		bool ShouldAttempt(EService Service, int64_t Now) const;
		void OnSuccess(EService Service, int64_t Now);
		// RetryAfterMs is 0 when the service sent none. Unit in [0, 1) is the random number of the jitter.
		void OnFailure(EService Service, EReason Reason, int64_t RetryAfterMs, float Unit, int64_t Now);
		// The service notice of the client policy. None ends it.
		void SetPause(EPauseLevel Level, EPauseText Text, int64_t Now);

		// Whether the service can be used now: its last answer was good, or it was not asked yet and nothing is paused
		bool Usable(EService Service) const;
		// True when the pause of the notice covers the service
		bool IsPaused(EService Service) const;
		const SView &View() const { return m_View; }

	private:
		void Recompute(int64_t Now);

		SBackoff m_Backoff;
		SView m_View;
	};

	// The services a level of the notice pauses
	bool PausesService(EPauseLevel Level, EService Service);
	const char *KindName(EKind Kind); // for logs and the version info: "connected", "reconnecting", ...
	const char *ServiceName(EService Service);

	// One short line for crash reports and version info: the state and the reference of the last reason, "reconnecting (KOG-MST-0001)".
	// Written by the component of the game client, read anywhere (the crash handler too); it holds no more than that.
	void SetSummary(const char *pText);
	const char *Summary();
}

#endif
