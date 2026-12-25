#include <engine/shared/kog_policy_keeper.h>

#include <test/kog_policy_signing_vector.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>

namespace {

CKogPolicyKeeper::SConfig Config(const char *pChannel = "canary")
{
	CKogPolicyKeeper::SConfig Config;
	Config.m_Channel = pChannel;
	CKogPolicyKeeper::SRoot Root;
	const char *pHex = KOG_POLICY_SIGNING_ROOT;
	for(int i = 0; i < KogPolicyDoc::KEY_SIZE; i++)
	{
		const auto Nibble = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
		Root.m_aKey[i] = static_cast<uint8_t>(Nibble(pHex[2 * i]) * 16 + Nibble(pHex[2 * i + 1]));
	}
	Config.m_vRoots.push_back(Root);
	return Config;
}

const SKogPolicySigningCase &Case(const char *pName)
{
	for(const SKogPolicySigningCase &Candidate : KOG_POLICY_SIGNING_CASES)
	{
		if(strcmp(Candidate.m_pName, pName) == 0)
			return Candidate;
	}
	ADD_FAILURE() << pName;
	return KOG_POLICY_SIGNING_CASES[0];
}

// a record of seq 8, signed by one key, that revokes a build
const SKogPolicySigningCase &Good()
{
	return Case("one signature is enough for a revoked build");
}

CKogPolicyKeeper::EOutcome Answer(CKogPolicyKeeper &Keeper, int Status, const std::string &Body, int64_t Now)
{
	return Keeper.OnResponse(Status, Body.c_str(), Body.size(), Now);
}

}

TEST(KogPolicyKeeper, AValidAnswerIsTakenInAndWrittenDown)
{
	CKogPolicyKeeper Keeper(Config());
	const int64_t Now = Good().m_Now;
	ASSERT_TRUE(Keeper.Begin(Now));
	EXPECT_EQ(Answer(Keeper, 200, Good().m_pDocument, Now), CKogPolicyKeeper::EOutcome::TAKEN);
	ASSERT_TRUE(Keeper.HasRecord());
	EXPECT_EQ(Keeper.Record().m_Policy.m_Seq, 8);
	EXPECT_EQ(Keeper.HighestSeq(), 8);
	EXPECT_EQ(Keeper.SeqText(), "8\n");
	EXPECT_EQ(Keeper.CacheText(), std::to_string(Now) + "\n" + Good().m_pDocument) << "the time it was taken in, then the document as served";
	EXPECT_TRUE(Keeper.TakeChanged());
	EXPECT_FALSE(Keeper.TakeChanged());
	EXPECT_EQ(Keeper.Attempt(), 0) << "the first address answered: the mirror was not asked";
}

TEST(KogPolicyKeeper, NotModifiedKeepsWhatIsHeld)
{
	CKogPolicyKeeper Keeper(Config());
	const int64_t Now = Good().m_Now;
	EXPECT_EQ(Answer(Keeper, 304, "", Now), CKogPolicyKeeper::EOutcome::KEEP) << "nothing held and nothing new";
	EXPECT_FALSE(Keeper.HasRecord());
	ASSERT_EQ(Answer(Keeper, 200, Good().m_pDocument, Now), CKogPolicyKeeper::EOutcome::TAKEN);
	EXPECT_EQ(Answer(Keeper, 304, "", Now + 100), CKogPolicyKeeper::EOutcome::KEEP);
	EXPECT_TRUE(Keeper.HasRecord());
	EXPECT_EQ(Keeper.Record().m_Policy.m_Seq, 8);
	EXPECT_EQ(Keeper.Attempt(), 0);
}

TEST(KogPolicyKeeper, AFailureChangesNothingAndTheMirrorIsAskedOnlyAfterIt)
{
	for(int Status : {0, 404, 500, 503, 301})
	{
		CKogPolicyKeeper Keeper(Config());
		ASSERT_TRUE(Keeper.Begin(Good().m_Now));
		EXPECT_EQ(Answer(Keeper, Status, "", Good().m_Now), CKogPolicyKeeper::EOutcome::TRY_NEXT) << Status;
		EXPECT_EQ(Keeper.Attempt(), 1) << "now the mirror";
		EXPECT_EQ(Answer(Keeper, Status, "", Good().m_Now), CKogPolicyKeeper::EOutcome::GIVE_UP) << Status;
		EXPECT_FALSE(Keeper.HasRecord());
		EXPECT_EQ(Keeper.HighestSeq(), -1);
		EXPECT_TRUE(Keeper.CacheText().empty());
	}
}

TEST(KogPolicyKeeper, TheMirrorCanAnswerWhenTheFirstAddressFailed)
{
	CKogPolicyKeeper Keeper(Config());
	ASSERT_TRUE(Keeper.Begin(Good().m_Now));
	EXPECT_EQ(Answer(Keeper, 0, "", Good().m_Now), CKogPolicyKeeper::EOutcome::TRY_NEXT);
	EXPECT_EQ(Answer(Keeper, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TAKEN);
	EXPECT_TRUE(Keeper.HasRecord());
}

TEST(KogPolicyKeeper, ADocumentOverTheLimitIsRefused)
{
	CKogPolicyKeeper Keeper(Config());
	const std::string Big(KogPolicyDoc::MAX_DOCUMENT + 1, ' ');
	ASSERT_TRUE(Keeper.Begin(Good().m_Now));
	EXPECT_EQ(Answer(Keeper, 200, Big, Good().m_Now), CKogPolicyKeeper::EOutcome::TRY_NEXT);
	EXPECT_FALSE(Keeper.HasRecord());
}

TEST(KogPolicyKeeper, ARootThatDidNotSignItIsRefused)
{
	CKogPolicyKeeper::SConfig Wrong = Config();
	Wrong.m_vRoots[0].m_aKey[0] ^= 1;
	CKogPolicyKeeper Keeper(Wrong);
	ASSERT_TRUE(Keeper.Begin(Good().m_Now));
	EXPECT_EQ(Answer(Keeper, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TRY_NEXT);
	EXPECT_FALSE(Keeper.HasRecord());

	CKogPolicyKeeper::SConfig NoRoot = Config();
	NoRoot.m_vRoots.clear();
	CKogPolicyKeeper None(NoRoot);
	EXPECT_NE(Answer(None, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TAKEN);
}

TEST(KogPolicyKeeper, ARecordOfAnotherChannelIsRefused)
{
	CKogPolicyKeeper Keeper(Config("dev"));
	ASSERT_TRUE(Keeper.Begin(Good().m_Now));
	EXPECT_EQ(Answer(Keeper, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TRY_NEXT);
	EXPECT_FALSE(Keeper.HasRecord());
}

TEST(KogPolicyKeeper, ARollbackIsRefusedAlsoWhenTheCacheIsLost)
{
	// the file of the highest seq is there, the cache is gone: a record of seq 8 is not newer than 8
	CKogPolicyKeeper Keeper(Config());
	Keeper.LoadSeq("8\n");
	EXPECT_EQ(Keeper.HighestSeq(), 8);
	ASSERT_TRUE(Keeper.Begin(Good().m_Now));
	EXPECT_EQ(Answer(Keeper, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::KEEP);
	EXPECT_FALSE(Keeper.HasRecord()) << "nothing is shown or blocked from a record that is not newer";

	CKogPolicyKeeper Older(Config());
	Older.LoadSeq("7\n");
	ASSERT_TRUE(Older.Begin(Good().m_Now));
	EXPECT_EQ(Answer(Older, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TAKEN);

	// a file that is not a number changes nothing
	CKogPolicyKeeper Garbage(Config());
	Garbage.LoadSeq("not a number");
	Garbage.LoadSeq(nullptr);
	EXPECT_EQ(Garbage.HighestSeq(), -1);
}

TEST(KogPolicyKeeper, AJumpAboveTheLimitIsRefusedWhenOneIsSet)
{
	CKogPolicyKeeper::SConfig Limited = Config();
	Limited.m_MaxSeqJump = 1;
	CKogPolicyKeeper Keeper(Limited);
	Keeper.LoadSeq("1\n");
	ASSERT_TRUE(Keeper.Begin(Good().m_Now));
	EXPECT_EQ(Answer(Keeper, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TRY_NEXT) << "8 is 7 above 1";
	CKogPolicyKeeper::SConfig Unlimited = Config();
	Unlimited.m_MaxSeqJump = 0;
	CKogPolicyKeeper Free(Unlimited);
	Free.LoadSeq("1\n");
	EXPECT_EQ(Answer(Free, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TAKEN) << "0 is no limit";
}

TEST(KogPolicyKeeper, ALimitIsSetByDefaultAndDoesNotApplyOnAFirstInstall)
{
	EXPECT_EQ(CKogPolicyKeeper::SConfig().m_MaxSeqJump, 1000);

	CKogPolicyKeeper::SConfig Limited = Config();
	Limited.m_MaxSeqJump = 1;
	CKogPolicyKeeper First(Limited);
	ASSERT_TRUE(First.Begin(Good().m_Now));
	EXPECT_EQ(Answer(First, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TAKEN) << "nothing held: the signed seq is taken at any height";
	EXPECT_TRUE(First.HasRecord());
	EXPECT_GT(First.HighestSeq(), 1);

	CKogPolicyKeeper Held(Limited);
	Held.LoadSeq("0\n");
	ASSERT_TRUE(Held.Begin(Good().m_Now));
	EXPECT_EQ(Answer(Held, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TRY_NEXT) << "a seq of 0 is held: the limit applies";
	EXPECT_FALSE(Held.HasRecord());
}

TEST(KogPolicyKeeper, ASeqFileAboveTheBoundIsIgnored)
{
	CKogPolicyKeeper Keeper(Config());
	Keeper.LoadSeq("9007199254740993\n");
	EXPECT_EQ(Keeper.HighestSeq(), -1);
	Keeper.LoadSeq("9007199254740992\n");
	EXPECT_EQ(Keeper.HighestSeq(), CKogPolicyKeeper::MAX_SEQ);
}

TEST(KogPolicyKeeper, ACacheOlderThanTheHighestSeqIsNotTakenBack)
{
	CKogPolicyKeeper First(Config());
	ASSERT_EQ(Answer(First, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TAKEN);
	const std::string Cache = First.CacheText();

	CKogPolicyKeeper Newer(Config());
	Newer.LoadSeq("9\n");
	Newer.LoadCache(Cache.c_str(), Cache.size());
	EXPECT_FALSE(Newer.HasRecord()) << "seq 8 is older than the 9 that was taken in once";
	EXPECT_EQ(Newer.HighestSeq(), 9);

	CKogPolicyKeeper Same(Config());
	Same.LoadSeq("8\n");
	Same.LoadCache(Cache.c_str(), Cache.size());
	EXPECT_TRUE(Same.HasRecord()) << "the record that the seq file counts is still read";
}

TEST(KogPolicyKeeper, TheCacheIsCheckedAtTheTimeItWasTakenInAndAnyChangeDropsIt)
{
	CKogPolicyKeeper First(Config());
	ASSERT_EQ(Answer(First, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TAKEN);
	const std::string Cache = First.CacheText();

	// read again later: the keeper has no clock and checks the certificates at the time in the first line, so the record is still there
	// when the certificates of the policy keys have run out in the meantime
	CKogPolicyKeeper Again(Config());
	Again.LoadCache(Cache.c_str(), Cache.size());
	ASSERT_TRUE(Again.HasRecord());
	EXPECT_EQ(Again.Record().m_Policy.m_Seq, 8);
	EXPECT_EQ(Again.Record().m_Policy.m_RevokedBuilds.size(), 1u);

	std::string Changed = Cache;
	Changed[Changed.size() / 2] ^= 1;
	CKogPolicyKeeper Dropped(Config());
	Dropped.LoadCache(Changed.c_str(), Changed.size());
	EXPECT_FALSE(Dropped.HasRecord());
	CKogPolicyKeeper NoTime(Config());
	NoTime.LoadCache(Good().m_pDocument, strlen(Good().m_pDocument));
	EXPECT_FALSE(NoTime.HasRecord()) << "no first line with the time";
	NoTime.LoadCache(nullptr, 0);
}

TEST(KogPolicyKeeper, AskingIsOneFetchAtStartAndOneForAHintNeverATimer)
{
	CKogPolicyKeeper Keeper(Config());
	const int64_t Start = 1000000;
	Keeper.ScheduleFirstFetch(Start, 12);
	EXPECT_FALSE(Keeper.TakeFirstFetchDue(Start + 11));
	EXPECT_TRUE(Keeper.TakeFirstFetchDue(Start + 12));
	// once, and never again however long it takes
	for(int64_t Later : {Start + 13, Start + 3600, Start + 86400 * 365})
		EXPECT_FALSE(Keeper.TakeFirstFetchDue(Later));

	ASSERT_TRUE(Keeper.Begin(Start + 12));
	EXPECT_FALSE(Keeper.Begin(Start + 20)) << "not again within a minute";
	EXPECT_TRUE(Keeper.Begin(Start + 12 + 60));

	// a hint asks only for a seq above the highest held
	EXPECT_TRUE(Keeper.WantsFetchFor(1));
	ASSERT_EQ(Answer(Keeper, 200, Good().m_pDocument, Good().m_Now), CKogPolicyKeeper::EOutcome::TAKEN);
	EXPECT_FALSE(Keeper.WantsFetchFor(8));
	EXPECT_FALSE(Keeper.WantsFetchFor(3));
	EXPECT_TRUE(Keeper.WantsFetchFor(9));
	EXPECT_FALSE(Keeper.WantsFetchFor(int64_t(1) << 60)) << "an absurd number is not a reason to ask";
}
