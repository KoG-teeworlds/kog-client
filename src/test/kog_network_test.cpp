#include <engine/shared/kog_network.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>

using namespace KogNetwork;

namespace
{
	// A fake clock: the tests move it by hand
	struct SClock
	{
		int64_t m_Now = 1000000;
		void Advance(int64_t Ms) { m_Now += Ms; }
	};

	constexpr float NO_JITTER = 0.5f;
}

TEST(KogNetwork, BackoffGrowsByTheFactorAndStopsAtTheCap)
{
	const SBackoff P;
	EXPECT_EQ(BackoffDelayMs(P, 1, 0, NO_JITTER), 2000);
	EXPECT_EQ(BackoffDelayMs(P, 2, 0, NO_JITTER), 4000);
	EXPECT_EQ(BackoffDelayMs(P, 3, 0, NO_JITTER), 8000);
	EXPECT_EQ(BackoffDelayMs(P, 8, 0, NO_JITTER), 256000);
	EXPECT_EQ(BackoffDelayMs(P, 9, 0, NO_JITTER), P.m_CapMs);
	EXPECT_EQ(BackoffDelayMs(P, 1000, 0, NO_JITTER), P.m_CapMs);
	EXPECT_EQ(BackoffDelayMs(P, 2147483647, 0, NO_JITTER), P.m_CapMs);
}

TEST(KogNetwork, JitterSpreadsTheClientsAndNeverPassesTheCap)
{
	const SBackoff P;
	int64_t Lowest = INT64_MAX, Highest = 0;
	for(int i = 0; i < 1000; i++)
	{
		const int64_t D = BackoffDelayMs(P, 3, 0, (float)i / 1000.0f);
		Lowest = std::min(Lowest, D);
		Highest = std::max(Highest, D);
		EXPECT_GE(D, 6000); // 8000 less a quarter
		EXPECT_LE(D, 10000); // 8000 plus a quarter
	}
	EXPECT_LT(Lowest, 6100);
	EXPECT_GT(Highest, 9900);
	for(int i = 0; i < 100; i++)
		EXPECT_LE(BackoffDelayMs(P, 50, 0, (float)i / 100.0f), P.m_CapMs);
}

TEST(KogNetwork, BackoffNeverBusyLoops)
{
	SBackoff P;
	P.m_BaseMs = 0;
	P.m_Jitter = 1.0f;
	for(const float Unit : {0.0f, 0.5f, 0.999f, -1.0f, 5.0f})
		EXPECT_GE(BackoffDelayMs(P, 1, 0, Unit), P.m_MinMs) << Unit;
	EXPECT_GE(BackoffDelayMs(P, 0, 0, 0.0f), P.m_MinMs); // 0 failures is read as 1
}

TEST(KogNetwork, ARandomNumberOutsideTheRangeMeansNoJitter)
{
	const SBackoff P;
	EXPECT_EQ(BackoffDelayMs(P, 2, 0, -0.1f), 4000);
	EXPECT_EQ(BackoffDelayMs(P, 2, 0, 1.0f), 4000);
	EXPECT_EQ(BackoffDelayMs(P, 2, 0, 12.0f), 4000);
}

TEST(KogNetwork, RetryAfterIsHonoredButCapped)
{
	const SBackoff P;
	EXPECT_EQ(BackoffDelayMs(P, 1, 30000, NO_JITTER), 30000); // longer than the backoff
	EXPECT_EQ(BackoffDelayMs(P, 3, 1000, NO_JITTER), 8000); // shorter: the backoff stays
	EXPECT_EQ(BackoffDelayMs(P, 1, 99LL * 24 * 3600 * 1000, NO_JITTER), P.m_MaxRetryAfterMs); // a wrong header cannot silence us for days
	EXPECT_EQ(BackoffDelayMs(P, 1, -5, NO_JITTER), 2000);
}

TEST(KogNetwork, StartsConnectingAndEverythingIsUsableUntilAskedAndFailed)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::CONNECTING);
	EXPECT_EQ(State.View().m_Since, Clock.m_Now);
	for(int i = 0; i < NUM_SERVICES; i++)
	{
		EXPECT_TRUE(State.Usable((EService)i));
		EXPECT_TRUE(State.ShouldAttempt((EService)i, Clock.m_Now));
	}
}

TEST(KogNetwork, ConnectedWhenEveryServiceThatWasAskedAnswered)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	Clock.Advance(500);
	State.OnSuccess(EService::SERVER_LIST, Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::CONNECTED);
	EXPECT_EQ(State.View().m_Since, Clock.m_Now);
	Clock.Advance(1000);
	State.OnSuccess(EService::NEWS, Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::CONNECTED);
	EXPECT_EQ(State.View().m_Since, Clock.m_Now - 1000); // the state did not change, so its start did not either
}

TEST(KogNetwork, DegradedNamesWhichServiceIsDownAndWhy)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	State.OnSuccess(EService::SERVER_LIST, Clock.m_Now);
	State.OnFailure(EService::NEWS, EReason::NetTimeout, 0, NO_JITTER, Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::DEGRADED);
	EXPECT_EQ(State.View().m_Reason, EReason::NetTimeout);
	EXPECT_TRUE(State.Usable(EService::SERVER_LIST));
	EXPECT_FALSE(State.Usable(EService::NEWS));
	EXPECT_TRUE(State.Usable(EService::LOGIN)); // not asked yet
}

TEST(KogNetwork, ReconnectingCountsAttemptsAndOfflineComesAfterFour)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	int64_t LastNext = 0;
	for(int Attempt = 1; Attempt < OFFLINE_AFTER; Attempt++)
	{
		State.OnFailure(EService::SERVER_LIST, EReason::NetDnsFailed, 0, NO_JITTER, Clock.m_Now);
		EXPECT_EQ(State.View().m_Kind, EKind::RECONNECTING) << Attempt;
		EXPECT_EQ(State.View().m_Attempt, Attempt);
		EXPECT_GT(State.View().m_NextRetry, Clock.m_Now);
		EXPECT_GT(State.View().m_NextRetry, LastNext);
		LastNext = State.View().m_NextRetry;
		EXPECT_FALSE(State.ShouldAttempt(EService::SERVER_LIST, Clock.m_Now)); // never again at once
		Clock.m_Now = State.View().m_NextRetry;
		EXPECT_TRUE(State.ShouldAttempt(EService::SERVER_LIST, Clock.m_Now));
	}
	State.OnFailure(EService::SERVER_LIST, EReason::NetDnsFailed, 0, NO_JITTER, Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::OFFLINE);
	EXPECT_EQ(State.View().m_Reason, EReason::NetDnsFailed);
	EXPECT_EQ(State.View().m_NextRetry, 0);
	EXPECT_FALSE(State.Usable(EService::SERVER_LIST));
}

TEST(KogNetwork, OfflineKeepsTryingAndComesBackAtTheFirstAnswer)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	for(int i = 0; i < 10; i++)
	{
		State.OnFailure(EService::SERVER_LIST, EReason::NetTimeout, 0, NO_JITTER, Clock.m_Now);
		Clock.m_Now = State.View().m_aServices[(int)EService::SERVER_LIST].m_NextAttempt;
	}
	EXPECT_EQ(State.View().m_Kind, EKind::OFFLINE);
	State.OnSuccess(EService::SERVER_LIST, Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::CONNECTED);
	EXPECT_EQ(State.View().m_Since, Clock.m_Now);
	EXPECT_EQ(State.View().m_aServices[(int)EService::SERVER_LIST].m_Failures, 0);
	// the backoff starts from the base again
	State.OnFailure(EService::SERVER_LIST, EReason::NetTimeout, 0, NO_JITTER, Clock.m_Now);
	EXPECT_EQ(State.View().m_aServices[(int)EService::SERVER_LIST].m_NextAttempt, Clock.m_Now + 2000);
}

TEST(KogNetwork, RetryAfterOfAServiceMovesItsNextAttempt)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	State.OnFailure(EService::LOGIN, EReason::LimitRateLimited, 45000, NO_JITTER, Clock.m_Now);
	EXPECT_EQ(State.View().m_aServices[(int)EService::LOGIN].m_NextAttempt, Clock.m_Now + 45000);
	EXPECT_FALSE(State.ShouldAttempt(EService::LOGIN, Clock.m_Now + 44999));
	EXPECT_TRUE(State.ShouldAttempt(EService::LOGIN, Clock.m_Now + 45000));
}

TEST(KogNetwork, AReasonThatRetryingDoesNotHelpWaitsTheLongest)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	State.OnFailure(EService::SERVER_LIST, EReason::MasterSignatureInvalid, 0, NO_JITTER, Clock.m_Now);
	EXPECT_EQ(State.View().m_aServices[(int)EService::SERVER_LIST].m_NextAttempt, Clock.m_Now + SBackoff().m_CapMs);
}

TEST(KogNetwork, AnUnknownReasonIsTheGenericOne)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	State.OnFailure(EService::NEWS, EReason::UnknownValue, 0, NO_JITTER, Clock.m_Now);
	EXPECT_EQ(State.View().m_aServices[(int)EService::NEWS].m_Reason, EReason::GenericUnavailable);
}

TEST(KogNetwork, ThePauseOfTheNoticeCoversTheServicesOfItsLevel)
{
	// the levels of docs/EMERGENCY-LOCKDOWN.md: L1 writes only, L2 login and personal data, L3 everything
	for(int i = 0; i < NUM_SERVICES; i++)
		EXPECT_FALSE(PausesService(EPauseLevel::NONE, (EService)i));
	EXPECT_TRUE(PausesService(EPauseLevel::L1_PAUSE_WRITES, EService::EVENTS));
	EXPECT_FALSE(PausesService(EPauseLevel::L1_PAUSE_WRITES, EService::LOGIN)); // sign-in still works
	EXPECT_FALSE(PausesService(EPauseLevel::L1_PAUSE_WRITES, EService::NEWS));
	EXPECT_FALSE(PausesService(EPauseLevel::L1_PAUSE_WRITES, EService::SERVER_LIST));
	EXPECT_TRUE(PausesService(EPauseLevel::L2_PERSONAL_DATA, EService::LOGIN));
	EXPECT_TRUE(PausesService(EPauseLevel::L2_PERSONAL_DATA, EService::EVENTS));
	EXPECT_FALSE(PausesService(EPauseLevel::L2_PERSONAL_DATA, EService::NEWS)); // public reads go on
	EXPECT_FALSE(PausesService(EPauseLevel::L2_PERSONAL_DATA, EService::SERVER_LIST));
	for(int i = 0; i < NUM_SERVICES; i++)
		EXPECT_TRUE(PausesService(EPauseLevel::L3_FULL, (EService)i));
	EXPECT_FALSE(PausesService(EPauseLevel::L3_FULL, EService::COUNT));
	EXPECT_FALSE(PausesService((EPauseLevel)200, EService::LOGIN));
}

TEST(KogNetwork, PausedWinsOverTheRestAndEndsWithTheNotice)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	State.OnSuccess(EService::SERVER_LIST, Clock.m_Now);
	Clock.Advance(100);
	State.SetPause(EPauseLevel::L2_PERSONAL_DATA, EPauseText::PRECAUTION, Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::PAUSED);
	EXPECT_EQ(State.View().m_PauseLevel, EPauseLevel::L2_PERSONAL_DATA);
	EXPECT_EQ(State.View().m_PauseText, EPauseText::PRECAUTION);
	EXPECT_FALSE(State.Usable(EService::LOGIN));
	EXPECT_FALSE(State.ShouldAttempt(EService::LOGIN, Clock.m_Now)); // a paused service is not asked
	EXPECT_TRUE(State.Usable(EService::SERVER_LIST)); // the server list and joining go on
	Clock.Advance(100);
	State.SetPause(EPauseLevel::NONE, EPauseText::UNKNOWN_YET, Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::CONNECTED);
	EXPECT_TRUE(State.Usable(EService::LOGIN));
	EXPECT_EQ(State.View().m_Since, Clock.m_Now);
}

TEST(KogNetwork, AFailureOfAPausedServiceDoesNotCountAgainstTheRest)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	State.OnSuccess(EService::SERVER_LIST, Clock.m_Now);
	State.SetPause(EPauseLevel::L2_PERSONAL_DATA, EPauseText::UNKNOWN_YET, Clock.m_Now);
	State.OnFailure(EService::LOGIN, EReason::GenericUnavailable, 0, NO_JITTER, Clock.m_Now);
	State.SetPause(EPauseLevel::NONE, EPauseText::UNKNOWN_YET, Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::DEGRADED); // the login failed while paused; it is asked again after its wait
}

TEST(KogNetwork, NoServiceOutsideTheListChangesAnything)
{
	SClock Clock;
	CState State;
	State.Start(Clock.m_Now);
	State.OnSuccess(EService::COUNT, Clock.m_Now);
	State.OnFailure(EService::COUNT, EReason::NetTimeout, 0, NO_JITTER, Clock.m_Now);
	EXPECT_EQ(State.View().m_Kind, EKind::CONNECTING);
	EXPECT_FALSE(State.ShouldAttempt(EService::COUNT, Clock.m_Now));
	EXPECT_FALSE(State.Usable(EService::COUNT));
}

TEST(KogNetwork, EveryKindAndServiceHasAName)
{
	for(const EKind Kind : {EKind::CONNECTING, EKind::CONNECTED, EKind::DEGRADED, EKind::RECONNECTING, EKind::OFFLINE, EKind::PAUSED})
		EXPECT_STRNE(KindName(Kind), "unknown");
	for(int i = 0; i < NUM_SERVICES; i++)
		EXPECT_STRNE(ServiceName((EService)i), "unknown");
}

TEST(KogNetwork, ManyClientsDoNotReturnTogether)
{
	// 1000 clients that all failed at the same moment: their next attempts spread over the jitter window (a quarter each way)
	SBackoff P;
	int64_t Lowest = INT64_MAX, Highest = 0;
	for(int i = 0; i < 1000; i++)
	{
		CState State(P);
		State.Start(0);
		State.OnFailure(EService::SERVER_LIST, EReason::NetTimeout, 0, (float)i / 1000.0f, 0);
		const int64_t Next = State.View().m_aServices[(int)EService::SERVER_LIST].m_NextAttempt;
		Lowest = std::min(Lowest, Next);
		Highest = std::max(Highest, Next);
	}
	EXPECT_LT(Lowest, 1600);
	EXPECT_GT(Highest, 2400);
}
