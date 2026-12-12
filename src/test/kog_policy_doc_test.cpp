#include <engine/shared/kog_policy_doc.h>

#include <test/kog_policy_signing_vector.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>

using namespace KogPolicyDoc;

namespace {

void RootKey(uint8_t (&aKey)[KEY_SIZE])
{
	const char *pHex = KOG_POLICY_SIGNING_ROOT;
	for(int i = 0; i < KEY_SIZE; i++)
	{
		const auto Nibble = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
		aKey[i] = static_cast<uint8_t>(Nibble(pHex[2 * i]) * 16 + Nibble(pHex[2 * i + 1]));
	}
}

std::string DocumentOf(const SKogPolicySigningCase &Case)
{
	return Case.m_pDocument != nullptr ? std::string(Case.m_pDocument) : std::string(Case.m_Spaces, ' ');
}

const SKogPolicySigningCase &Find(const char *pName)
{
	for(const SKogPolicySigningCase &Case : KOG_POLICY_SIGNING_CASES)
	{
		if(strcmp(Case.m_pName, pName) == 0)
			return Case;
	}
	ADD_FAILURE() << pName;
	return KOG_POLICY_SIGNING_CASES[0];
}

EVerdict Run(const SKogPolicySigningCase &Case, int64_t Now, int64_t LastSeq, SRecord *pRecord)
{
	uint8_t aRoot[KEY_SIZE];
	RootKey(aRoot);
	const std::string Document = DocumentOf(Case);
	return Verify(Document.c_str(), Document.size(), aRoot, Now, LastSeq, KOG_POLICY_SIGNING_NEWEST, pRecord);
}

}

TEST(KogPolicyDoc, EveryDocumentOfTheProtocolVectorGetsTheVerdictOfTheProtocol)
{
	ASSERT_GT(std::size(KOG_POLICY_SIGNING_CASES), 30u);
	for(const SKogPolicySigningCase &Case : KOG_POLICY_SIGNING_CASES)
	{
		SRecord Record;
		const EVerdict Verdict = Run(Case, Case.m_Now, Case.m_LastSeq, &Record);
		EXPECT_EQ(Verdict == EVerdict::OK, Case.m_Ok) << Case.m_pName;
		if(Case.m_Ok)
		{
			const SNotice Notice = NoticeOf(Record, Case.m_Now);
			EXPECT_EQ(Notice.m_Level != KogNetwork::EPauseLevel::NONE, Case.m_pNoticeLevel != nullptr) << Case.m_pName;
			if(Case.m_pNoticeLevel != nullptr)
			{
				const char *pLevel = Notice.m_Level == KogNetwork::EPauseLevel::L1_PAUSE_WRITES ? "l1_pause_writes" : Notice.m_Level == KogNetwork::EPauseLevel::L2_PERSONAL_DATA ? "l2_personal_data" : "l3_full";
				EXPECT_STREQ(pLevel, Case.m_pNoticeLevel) << Case.m_pName;
				const char *apText[] = {"unknown_yet", "precaution", "no_evidence_of_access", "data_may_be_affected"};
				EXPECT_STREQ(apText[static_cast<int>(Notice.m_Text)], Case.m_pNoticeText) << Case.m_pName;
			}
		}
		else
		{
			ASSERT_NE(Case.m_pReason, nullptr) << Case.m_pName;
			ASSERT_NE(VerdictName(Verdict), nullptr) << Case.m_pName;
			EXPECT_STREQ(VerdictName(Verdict), Case.m_pReason) << Case.m_pName;
		}
	}
}

TEST(KogPolicyDoc, ARefusedDocumentLeavesTheRecordAlone)
{
	SRecord Record;
	Record.m_Policy.m_Seq = 99;
	EXPECT_NE(Run(Find("no signature"), Find("no signature").m_Now, 7, &Record), EVerdict::OK);
	EXPECT_EQ(Record.m_Policy.m_Seq, 99);
}

TEST(KogPolicyDoc, ARollbackIsRefused)
{
	const SKogPolicySigningCase &Case = Find("one signature is enough for a revoked build"); // seq 8
	SRecord Record;
	EXPECT_EQ(Run(Case, Case.m_Now, 7, &Record), EVerdict::OK);
	EXPECT_EQ(Record.m_Policy.m_Seq, 8);
	EXPECT_EQ(Run(Case, Case.m_Now, 8, &Record), EVerdict::STALE_SEQ) << "the same seq again is a replay";
	EXPECT_EQ(Run(Case, Case.m_Now, 9, &Record), EVerdict::STALE_SEQ) << "a lower seq is a rollback";
	EXPECT_EQ(Run(Case, Case.m_Now, -1, &Record), EVerdict::OK) << "nothing held yet";
}

TEST(KogPolicyDoc, ClockSkewOfFiveMinutesIsAccepted)
{
	const SKogPolicySigningCase &Case = Find("a record from the future");
	SRecord Record;
	// issued is Case.m_Now + one day; the certificates are valid for months
	const int64_t Issued = Case.m_Now + 86400;
	EXPECT_EQ(Run(Case, Issued - SKEW_SECONDS, 7, &Record), EVerdict::OK);
	EXPECT_EQ(Run(Case, Issued - SKEW_SECONDS - 1, 7, &Record), EVerdict::FROM_THE_FUTURE);
}

TEST(KogPolicyDoc, ADocumentOverTheLimitIsNotLookedAt)
{
	uint8_t aRoot[KEY_SIZE];
	RootKey(aRoot);
	SRecord Record;
	const std::string Big(MAX_DOCUMENT + 1, ' ');
	EXPECT_EQ(Verify(Big.c_str(), Big.size(), aRoot, 0, -1, "0.1.0-canary.68", &Record), EVerdict::TOO_BIG);
	EXPECT_EQ(Verify(nullptr, 0, aRoot, 0, -1, "0.1.0-canary.68", &Record), EVerdict::TOO_BIG);
	EXPECT_EQ(Verify("", 0, aRoot, 0, -1, "0.1.0-canary.68", &Record), EVerdict::BAD_JSON);
}

TEST(KogPolicyDoc, AnotherRootKeyVerifiesNothing)
{
	const SKogPolicySigningCase &Case = Find("one signature is enough for a soft minimum");
	uint8_t aRoot[KEY_SIZE];
	RootKey(aRoot);
	aRoot[0] ^= 1;
	const std::string Document = DocumentOf(Case);
	SRecord Record;
	EXPECT_EQ(Verify(Document.c_str(), Document.size(), aRoot, Case.m_Now, 7, KOG_POLICY_SIGNING_NEWEST, &Record), EVerdict::BAD_SIGNATURE);
}

TEST(KogPolicyDoc, AnUnknownTextIdIsAValidRecordThatShowsNothing)
{
	const SKogPolicySigningCase &Case = Find("a notice with an id that this client does not have is a record that shows nothing");
	SRecord Record;
	ASSERT_EQ(Run(Case, Case.m_Now, 7, &Record), EVerdict::OK);
	EXPECT_TRUE(Record.m_HasServiceStatus);
	EXPECT_FALSE(Record.m_Status.m_KnownText);
	EXPECT_EQ(NoticeOf(Record, Case.m_Now).m_Level, KogNetwork::EPauseLevel::NONE);
}

TEST(KogPolicyDoc, ANoticeEndsAtLiftAtAndNeverBlocks)
{
	const SKogPolicySigningCase &Case = Find("a notice alone, signed by one key, with no build requirement");
	SRecord Record;
	ASSERT_EQ(Run(Case, Case.m_Now, 7, &Record), EVerdict::OK);
	EXPECT_NE(NoticeOf(Record, Record.m_Status.m_LiftAt - 1).m_Level, KogNetwork::EPauseLevel::NONE);
	EXPECT_EQ(NoticeOf(Record, Record.m_Status.m_LiftAt).m_Level, KogNetwork::EPauseLevel::NONE);
	EXPECT_EQ(KogPolicy::Decide("0.1.0-canary.1", &Record.m_Policy, Case.m_Now), KogPolicy::EDecision::OK) << "a notice has no build requirement";
}

TEST(KogPolicyDoc, ALockdownRecordMakesOlderBuildsHardUntilItEnds)
{
	const SKogPolicySigningCase &Case = Find("a lockdown with two keys");
	SRecord Record;
	ASSERT_EQ(Run(Case, Case.m_Now, 7, &Record), EVerdict::OK);
	EXPECT_EQ(KogPolicy::Decide("0.1.0-canary.67", &Record.m_Policy, Case.m_Now), KogPolicy::EDecision::HARD);
	EXPECT_EQ(KogPolicy::Decide("0.1.0-canary.68", &Record.m_Policy, Case.m_Now), KogPolicy::EDecision::OK);
	EXPECT_EQ(KogPolicy::Decide("0.1.0-canary.67", &Record.m_Policy, Record.m_Policy.m_LockdownLiftAt), KogPolicy::EDecision::OK);
}
