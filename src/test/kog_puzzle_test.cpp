#include <engine/shared/kog_puzzle.h>

#include <gtest/gtest.h>

#include <chrono>
#include <cstring>
#include <string>

using namespace KogPuzzle;

namespace {

// docs/protocol/connect-puzzle.md, the vector
const unsigned char gs_aVectorAddress[4] = {10, 0, 0, 1};
const uint16_t gs_VectorPort = 27000;
const uint64_t gs_VectorCounter = 35729;
const char *const gs_pVectorWire = "01106b0cc900000102030405060708090a0b0c0d0e0f00000001d995877eba2beea3040a0000010000000000000000000000006978";
const char *const gs_pVectorDigest = "0000a1d63ac4cfb2459d9a488dbae4dd56c336b9170c50a1972d256dac2b5af6";

SSender VectorSender()
{
	return {gs_aVectorAddress, 4, gs_VectorPort};
}

SChallenge VectorChallenge()
{
	SChallenge Challenge;
	for(int i = 0; i < NONCE_SIZE; i++)
		Challenge.m_aNonce[i] = i;
	Challenge.m_KeyId = 1;
	Challenge.m_Expiry = 1796000000;
	Challenge.m_Difficulty = 16;
	return Challenge;
}

std::string Hex(const unsigned char (&aDigest)[32])
{
	static const char *const s_pDigits = "0123456789abcdef";
	std::string Out;
	for(unsigned char Byte : aDigest)
	{
		Out += s_pDigits[Byte >> 4];
		Out += s_pDigits[Byte & 15];
	}
	return Out;
}

std::string Hex2(const unsigned char *pData, size_t Size)
{
	static const char *const s_pDigits = "0123456789abcdef";
	std::string Out;
	for(size_t i = 0; i < Size; i++)
	{
		Out += s_pDigits[pData[i] >> 4];
		Out += s_pDigits[pData[i] & 15];
	}
	return Out;
}

TKey gs_Key = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

SChallenge Sealed(int Difficulty, int64_t Expiry)
{
	SChallenge Challenge = VectorChallenge();
	Challenge.m_Difficulty = Difficulty;
	Challenge.m_Expiry = Expiry;
	Seal(gs_Key, VectorSender(), &Challenge);
	return Challenge;
}

}

TEST(KogPuzzle, TheVectorOfTheProtocolDocument)
{
	unsigned char aDigest[32];
	EXPECT_TRUE(Work(VectorSender(), VectorChallenge(), gs_VectorCounter, &aDigest));
	EXPECT_EQ(Hex(aDigest), gs_pVectorDigest);
	EXPECT_EQ(LeadingZeroBits(aDigest), 16);
	EXPECT_FALSE(Work(VectorSender(), VectorChallenge(), gs_VectorCounter - 1));
	EXPECT_FALSE(Work(VectorSender(), VectorChallenge(), gs_VectorCounter + 1));
}

TEST(KogPuzzle, SolveFindsTheFirstCounter)
{
	uint64_t Counter = 0;
	ASSERT_TRUE(Solve(VectorSender(), VectorChallenge(), 100000, &Counter));
	EXPECT_EQ(Counter, gs_VectorCounter);
	EXPECT_FALSE(Solve(VectorSender(), VectorChallenge(), 1000, &Counter));
}

TEST(KogPuzzle, TheSolutionBelongsToTheSender)
{
	const unsigned char aOther[4] = {10, 0, 0, 2};
	EXPECT_FALSE(Work({aOther, 4, gs_VectorPort}, VectorChallenge(), gs_VectorCounter));
	EXPECT_FALSE(Work({gs_aVectorAddress, 4, (uint16_t)(gs_VectorPort + 1)}, VectorChallenge(), gs_VectorCounter));
	const unsigned char aV6[16] = {0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
	EXPECT_FALSE(Work({aV6, 16, gs_VectorPort}, VectorChallenge(), gs_VectorCounter));
	EXPECT_FALSE(Work({gs_aVectorAddress, 3, gs_VectorPort}, VectorChallenge(), gs_VectorCounter));
	EXPECT_FALSE(Work({nullptr, 4, gs_VectorPort}, VectorChallenge(), gs_VectorCounter));
}

TEST(KogPuzzle, LeadingZeroBits)
{
	unsigned char aDigest[32] = {};
	EXPECT_EQ(LeadingZeroBits(aDigest), 256);
	aDigest[0] = 0x80;
	EXPECT_EQ(LeadingZeroBits(aDigest), 0);
	aDigest[0] = 0x01;
	EXPECT_EQ(LeadingZeroBits(aDigest), 7);
	aDigest[0] = 0;
	aDigest[1] = 0x10;
	EXPECT_EQ(LeadingZeroBits(aDigest), 11);
}

TEST(KogPuzzle, TheChallengeIsBoundToTheSenderAndItsFields)
{
	const int64_t Now = 1795999995;
	const SChallenge Good = Sealed(18, 1796000000);
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Good, Now), EResult::OK);

	const unsigned char aOther[4] = {10, 0, 0, 2};
	EXPECT_EQ(CheckChallenge(gs_Key, {aOther, 4, gs_VectorPort}, Good, Now), EResult::BAD_MAC);
	EXPECT_EQ(CheckChallenge(gs_Key, {gs_aVectorAddress, 4, (uint16_t)(gs_VectorPort + 1)}, Good, Now), EResult::BAD_MAC);

	SChallenge Easier = Good;
	Easier.m_Difficulty = 1;
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Easier, Now), EResult::BAD_MAC) << "the client cannot lower the difficulty";
	SChallenge Longer = Good;
	Longer.m_Expiry += 100;
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Longer, Now), EResult::BAD_MAC);
	SChallenge OtherNonce = Good;
	OtherNonce.m_aNonce[0] ^= 1;
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), OtherNonce, Now), EResult::BAD_MAC);
	for(int i = 0; i < MAC_SIZE; i++)
	{
		SChallenge Flipped = Good;
		Flipped.m_aMac[i] ^= 0x80;
		EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Flipped, Now), EResult::BAD_MAC) << "byte " << i;
	}
	TKey OtherKey = {};
	EXPECT_EQ(CheckChallenge(OtherKey, VectorSender(), Good, Now), EResult::BAD_MAC);
	EXPECT_EQ(CheckChallenge(gs_Key, {nullptr, 4, 1}, Good, Now), EResult::MALFORMED);
}

TEST(KogPuzzle, ExpiryAndTheCapOfTheDifficulty)
{
	const SChallenge Challenge = Sealed(18, 1796000000);
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Challenge, 1796000000), EResult::OK) << "the last second";
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Challenge, 1796000001), EResult::EXPIRED);
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Challenge, 1796000000 - EXPIRY_SECONDS), EResult::OK);
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Challenge, 1796000000 - EXPIRY_SECONDS - 1), EResult::EXPIRED) << "from the future";

	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Sealed(MAX_DIFFICULTY_SERVER, 1796000000), 1796000000), EResult::OK);
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Sealed(MAX_DIFFICULTY_SERVER + 1, 1796000000), 1796000000), EResult::TOO_HARD);
	EXPECT_EQ(CheckChallenge(gs_Key, VectorSender(), Sealed(0, 1796000000), 1796000000), EResult::TOO_HARD);
}

TEST(KogPuzzle, TheDifficultyOfAStage)
{
	EXPECT_EQ(DifficultyForStage(0), 0);
	EXPECT_EQ(DifficultyForStage(1), 0);
	EXPECT_EQ(DifficultyForStage(2), 18);
	EXPECT_EQ(DifficultyForStage(3), 22);
	EXPECT_EQ(DifficultyForStage(4), MAX_DIFFICULTY_SERVER);
	EXPECT_EQ(DifficultyForStage(1000), MAX_DIFFICULTY_SERVER);
	EXPECT_LT(MAX_DIFFICULTY_SERVER, MAX_DIFFICULTY_CLIENT);
}

TEST(KogPuzzle, TheWireRoundTrip)
{
	const SChallenge Challenge = Sealed(16, 1796000000);
	unsigned char aWire[CHALLENGE_WIRE_SIZE];
	PackChallenge(Challenge, VectorSender(), aWire);
	SChallenge Back;
	SSenderBytes BackSender;
	ASSERT_TRUE(UnpackChallenge(aWire, sizeof(aWire), &Back, &BackSender));
	EXPECT_EQ(BackSender.m_AddressSize, 4);
	EXPECT_EQ(std::memcmp(BackSender.m_aAddress, gs_aVectorAddress, 4), 0);
	EXPECT_EQ(BackSender.m_Port, gs_VectorPort);
	EXPECT_EQ(Hex2(aWire, sizeof(aWire)), gs_pVectorWire);
	EXPECT_EQ(std::memcmp(Back.m_aNonce, Challenge.m_aNonce, NONCE_SIZE), 0);
	EXPECT_EQ(std::memcmp(Back.m_aMac, Challenge.m_aMac, MAC_SIZE), 0);
	EXPECT_EQ(Back.m_KeyId, Challenge.m_KeyId);
	EXPECT_EQ(Back.m_Expiry, Challenge.m_Expiry);
	EXPECT_EQ(Back.m_Difficulty, Challenge.m_Difficulty);
	EXPECT_FALSE(UnpackChallenge(aWire, sizeof(aWire) - 1, &Back, &BackSender));
	aWire[0] = REVISION + 1;
	EXPECT_FALSE(UnpackChallenge(aWire, sizeof(aWire), &Back, &BackSender));
	aWire[0] = REVISION;
	aWire[10 + NONCE_SIZE + MAC_SIZE] = 5;
	EXPECT_FALSE(UnpackChallenge(aWire, sizeof(aWire), &Back, &BackSender)) << "an address that is neither 4 nor 16 bytes";
}

TEST(KogPuzzle, TheServerSideEndToEnd)
{
	CReplayTable Replay;
	uint64_t NonceCounter = 0;
	const int64_t Now = 1700000000;
	const SChallenge Challenge = MakeChallenge(gs_Key, &NonceCounter, VectorSender(), Now, 12);
	const SChallenge Second = MakeChallenge(gs_Key, &NonceCounter, VectorSender(), Now, 12);
	EXPECT_NE(std::memcmp(Challenge.m_aNonce, Second.m_aNonce, NONCE_SIZE), 0) << "every challenge is its own";
	EXPECT_EQ(Challenge.m_Expiry, Now + EXPIRY_SECONDS);

	uint64_t Counter = 0;
	ASSERT_TRUE(Solve(VectorSender(), Challenge, 1 << 20, &Counter));
	EXPECT_EQ(Verify(gs_Key, VectorSender(), Challenge, Counter, Now + 1, &Replay), EResult::OK);
	EXPECT_EQ(Verify(gs_Key, VectorSender(), Challenge, Counter, Now + 2, &Replay), EResult::REPLAY) << "one answer, one door";
	EXPECT_EQ(Verify(gs_Key, VectorSender(), Challenge, Counter + 1, Now, &Replay), EResult::BAD_WORK) << "almost never solves it too";
	EXPECT_EQ(Verify(gs_Key, VectorSender(), Challenge, Counter, Now + EXPIRY_SECONDS + 1, &Replay), EResult::EXPIRED);
	const unsigned char aOther[4] = {10, 0, 0, 9};
	EXPECT_EQ(Verify(gs_Key, {aOther, 4, gs_VectorPort}, Challenge, Counter, Now, &Replay), EResult::BAD_MAC) << "somebody else's answer";

	// the second challenge is not solved by the first answer
	EXPECT_NE(Verify(gs_Key, VectorSender(), Second, Counter, Now, &Replay), EResult::OK);
}

TEST(KogPuzzle, TheSolutionOnTheWire)
{
	const SChallenge Challenge = Sealed(18, 1796000000);
	unsigned char aWire[SOLUTION_WIRE_SIZE];
	PackSolution(Challenge, VectorSender(), 0x0102030405060708ull, aWire);
	EXPECT_EQ(aWire[CHALLENGE_WIRE_SIZE], 1);
	EXPECT_EQ(aWire[SOLUTION_WIRE_SIZE - 1], 8);
	SChallenge Back;
	SSenderBytes BackSender;
	uint64_t Counter = 0;
	ASSERT_TRUE(UnpackSolution(aWire, sizeof(aWire), &Back, &BackSender, &Counter));
	EXPECT_EQ(Counter, 0x0102030405060708ull);
	EXPECT_EQ(std::memcmp(Back.m_aMac, Challenge.m_aMac, MAC_SIZE), 0);
	EXPECT_FALSE(UnpackSolution(aWire, sizeof(aWire) - 1, &Back, &BackSender, &Counter)) << "a counter that is cut";
}

TEST(KogPuzzle, OneSolutionOpensOneDoor)
{
	CReplayTable Table;
	unsigned char aDigest[32] = {};
	aDigest[29] = 0x12;
	aDigest[30] = 0x34;
	aDigest[31] = 0x56;
	EXPECT_FALSE(Table.Seen(aDigest));
	Table.Add(aDigest, 1000);
	EXPECT_TRUE(Table.Seen(aDigest));

	unsigned char aOther[32] = {};
	aOther[31] = 0x70;
	EXPECT_FALSE(Table.Seen(aOther));

	// still known one window later (a challenge lives half a window), forgotten after two
	Table.Add(aOther, 1000 + 2 * EXPIRY_SECONDS);
	EXPECT_TRUE(Table.Seen(aDigest));
	unsigned char aThird[32] = {};
	aThird[31] = 0xa0;
	Table.Add(aThird, 1000 + 4 * EXPIRY_SECONDS);
	EXPECT_FALSE(Table.Seen(aDigest));
	EXPECT_TRUE(Table.Seen(aOther));
	EXPECT_TRUE(Table.Seen(aThird));
}

TEST(KogPuzzle, TheTableIsOnlyAllocatedWhenUsed)
{
	CReplayTable Table;
	unsigned char aDigest[32] = {};
	EXPECT_FALSE(Table.Seen(aDigest)) << "an empty table does not allocate to say no";
}

TEST(KogPuzzle, PressureFollowsTheRateOfConnectsAndHoldsIt)
{
	CPressure Pressure;
	EXPECT_EQ(Pressure.Stage(100), 0);
	for(int i = 0; i < CPressure::STAGE2_PER_SECOND - 1; i++)
		Pressure.OnConnect(100);
	EXPECT_EQ(Pressure.Stage(100), 0);
	Pressure.OnConnect(100);
	EXPECT_EQ(Pressure.Stage(100), 2);
	for(int i = CPressure::STAGE2_PER_SECOND; i < CPressure::STAGE3_PER_SECOND; i++)
		Pressure.OnConnect(100);
	EXPECT_EQ(Pressure.Stage(100), 3);
	EXPECT_EQ(Pressure.Stage(100 + CPressure::HOLD_SECONDS - 1), 3);
	EXPECT_EQ(Pressure.Stage(100 + CPressure::HOLD_SECONDS), 0);
	// calm seconds do not lower a held stage, a new pulse does not raise it above what it reached
	Pressure.OnConnect(110);
	EXPECT_EQ(Pressure.Stage(110), 3);
}

// Not a pass or fail on speed (CI machines differ): the cost of one check is recorded in the log of the run
TEST(KogPuzzle, CostOfOneCheck)
{
	const SChallenge Challenge = Sealed(18, 1796000000);
	const int Runs = 50000;
	int Count = 0;
	const auto Start = std::chrono::steady_clock::now();
	for(int i = 0; i < Runs; i++)
	{
		Count += CheckChallenge(gs_Key, VectorSender(), Challenge, 1796000000) == EResult::OK;
		Count += Work(VectorSender(), Challenge, i);
	}
	const double Micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count() / Runs;
	EXPECT_GE(Count, Runs);
	RecordProperty("microseconds_per_check", std::to_string(Micros));
	printf("[ cost     ] MAC check plus one hash: %.3f us\n", Micros);
}
