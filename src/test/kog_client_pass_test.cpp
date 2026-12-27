#include <engine/shared/kog_client_pass.h>
#include <engine/shared/kog_hello.h>
#include <engine/shared/kog_login.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

using namespace KogClientPass;

namespace {

std::vector<uint8_t> Hex(const std::string &Text)
{
	std::vector<uint8_t> Out;
	for(size_t i = 0; i + 1 < Text.size(); i += 2)
		Out.push_back((uint8_t)std::stoi(Text.substr(i, 2), nullptr, 16));
	return Out;
}

// Made by the account server's own code (DraftUploadProof::message and libsodium of web2): seed 07 x 32, host kog.tw, time 1800000000,
// nonce 00..0f, device 01234567-89ab-4cde-8f01-23456789abcd
constexpr const char *VECTOR_MESSAGE = "4b6f472d636c69656e742d66656174757265732d763100066b6f672e7477142f6170692f636c69656e742f666561747572657300d2496b00000000000102030405060708090a0b0c0d0e0f0123456789ab4cde8f0123456789abcd00e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
constexpr const char *VECTOR_SIGNATURE = "743b2b77fdf6f444f0998a95c4b0437c1fb60fb3fc87b41ab951fcecf7ca7b93322d50a3b0a069a979df06819355fef71c8a1c5c652a33940a3e2881bfc39a0f";
constexpr const char *VECTOR_PUBLIC = "ea4a6c63e29c520abef5507b132ec5f9954776aebebe7b92421eea691446d22c";
constexpr const char *DEVICE = "01234567-89ab-4cde-8f01-23456789abcd";
constexpr int64_t TIME = 1800000000;

void Nonce(uint8_t (&aNonce)[NONCE_SIZE])
{
	for(int i = 0; i < NONCE_SIZE; i++)
		aNonce[i] = (uint8_t)i;
}

void Seed(uint8_t (&aSeed)[KogLogin::SEED_SIZE])
{
	memset(aSeed, 0x07, sizeof(aSeed));
}

}

TEST(KogClientPass, TheMessageIsWhatTheAccountServerBuilds)
{
	uint8_t aNonce[NONCE_SIZE], aDevice[KogLogin::UUID_SIZE], aMessage[512];
	Nonce(aNonce);
	ASSERT_TRUE(KogLogin::ParseUuid(DEVICE, aDevice));
	const size_t Length = BuildFeaturesMessage(aMessage, sizeof(aMessage), "kog.tw", TIME, aNonce, aDevice);
	const std::vector<uint8_t> Expected = Hex(VECTOR_MESSAGE);
	ASSERT_EQ(Length, Expected.size());
	EXPECT_EQ(0, memcmp(aMessage, Expected.data(), Length));
}

TEST(KogClientPass, TheSignatureIsTheOneTheAccountServerAccepts)
{
	uint8_t aSeed[KogLogin::SEED_SIZE], aNonce[NONCE_SIZE], aDevice[KogLogin::UUID_SIZE], aSignature[KogLogin::SIGNATURE_SIZE];
	Seed(aSeed);
	Nonce(aNonce);
	ASSERT_TRUE(KogLogin::ParseUuid(DEVICE, aDevice));
	ASSERT_TRUE(SignFeatures(aSeed, "kog.tw", TIME, aNonce, aDevice, aSignature));
	const std::vector<uint8_t> Expected = Hex(VECTOR_SIGNATURE);
	EXPECT_EQ(0, memcmp(aSignature, Expected.data(), sizeof(aSignature)));
	char aText[NONCE_LENGTH + 1];
	KogLogin::Base64UrlEncode(aText, sizeof(aText), aNonce, sizeof(aNonce));
	EXPECT_STREQ(aText, "AAECAwQFBgcICQoLDA0ODw");
	uint8_t aPublic[KogLogin::PUBLIC_KEY_SIZE];
	KogLogin::PublicKeyFromSeed(aSeed, aPublic);
	const std::vector<uint8_t> ExpectedPublic = Hex(VECTOR_PUBLIC);
	EXPECT_EQ(0, memcmp(aPublic, ExpectedPublic.data(), sizeof(aPublic)));
	EXPECT_TRUE(VerifyFeatures(aPublic, "kog.tw", TIME, aNonce, aDevice, aSignature));
	// another host, time or device is another message
	EXPECT_FALSE(VerifyFeatures(aPublic, "kog.example", TIME, aNonce, aDevice, aSignature));
	EXPECT_FALSE(VerifyFeatures(aPublic, "kog.tw", TIME + 1, aNonce, aDevice, aSignature));
	aDevice[15] ^= 1;
	EXPECT_FALSE(VerifyFeatures(aPublic, "kog.tw", TIME, aNonce, aDevice, aSignature));
}

TEST(KogClientPass, ABadHostOrTimeSignsNothing)
{
	uint8_t aSeed[KogLogin::SEED_SIZE], aNonce[NONCE_SIZE], aDevice[KogLogin::UUID_SIZE] = {}, aSignature[KogLogin::SIGNATURE_SIZE];
	Seed(aSeed);
	Nonce(aNonce);
	EXPECT_FALSE(SignFeatures(aSeed, "", TIME, aNonce, aDevice, aSignature));
	EXPECT_FALSE(SignFeatures(aSeed, std::string(256, 'a').c_str(), TIME, aNonce, aDevice, aSignature));
	EXPECT_FALSE(SignFeatures(aSeed, "kog.tw", -1, aNonce, aDevice, aSignature));
}

TEST(KogClientPass, TheExpiryIsReadInOneFormAndNoOther)
{
	int64_t Seconds = 0;
	ASSERT_TRUE(ParseExpiry("1970-01-01T00:00:00Z", &Seconds));
	EXPECT_EQ(Seconds, 0);
	ASSERT_TRUE(ParseExpiry("2027-01-26T12:00:00Z", &Seconds));
	EXPECT_EQ(Seconds, 1800964800);
	ASSERT_TRUE(ParseExpiry("2028-02-29T23:59:59Z", &Seconds));
	EXPECT_EQ(Seconds, 1835481599);
	EXPECT_FALSE(ParseExpiry("2027-02-29T00:00:00Z", &Seconds));
	EXPECT_FALSE(ParseExpiry("2027-13-01T00:00:00Z", &Seconds));
	EXPECT_FALSE(ParseExpiry("2027-01-26 12:00:00", &Seconds));
	EXPECT_FALSE(ParseExpiry("2027-01-26T12:00:00+01:00", &Seconds));
	EXPECT_FALSE(ParseExpiry("2027-01-26T24:00:00Z", &Seconds));
	EXPECT_FALSE(ParseExpiry("", &Seconds));
	EXPECT_FALSE(ParseExpiry(nullptr, &Seconds));
}

TEST(KogClientPass, OnlyAnActivePassThatTheListNamesCounts)
{
	int64_t Ends = 0;
	const int64_t Now = 1800900000; // before 2027-01-26T12:00:00Z
	const std::string Held = R"({"features":["client_pass"],"client_pass":{"expires_at":"2027-01-26T12:00:00Z"}})";
	EXPECT_EQ(ReadFeatures(200, Held.c_str(), Held.size(), Now, &Ends), EOutcome::HOLDS);
	EXPECT_EQ(Ends, 1800964800);

	const std::string Both = R"({"features":["tester_upload","client_pass"],"tester_upload":{"max_bytes":1},"client_pass":{"expires_at":"2027-01-26T12:00:00Z"}})";
	EXPECT_EQ(ReadFeatures(200, Both.c_str(), Both.size(), Now, &Ends), EOutcome::HOLDS);

	// the pass has ended since the answer was made
	EXPECT_EQ(ReadFeatures(200, Held.c_str(), Held.size(), 1800964800, &Ends), EOutcome::NONE);
	EXPECT_EQ(Ends, 0);

	const std::string Empty = R"({"features":[]})";
	EXPECT_EQ(ReadFeatures(200, Empty.c_str(), Empty.size(), Now, &Ends), EOutcome::NONE);
	const std::string Tester = R"({"features":["tester_upload"],"client_pass":{"expires_at":"2027-01-26T12:00:00Z"}})";
	EXPECT_EQ(ReadFeatures(200, Tester.c_str(), Tester.size(), Now, &Ends), EOutcome::NONE) << "the object alone is not the list";
}

TEST(KogClientPass, AnythingElseHoldsNothing)
{
	int64_t Ends = 7;
	const std::string Held = R"({"features":["client_pass"],"client_pass":{"expires_at":"2027-01-26T12:00:00Z"}})";
	for(int Status : {0, 204, 400, 401, 404, 429, 500})
		EXPECT_EQ(ReadFeatures(Status, Held.c_str(), Held.size(), 1800900000, &Ends), EOutcome::OTHER) << Status;
	EXPECT_EQ(Ends, 0);

	const char *apBad[] = {
		"", "nope", "[]", "{}", R"({"features":"client_pass"})", R"({"features":["client_pass"]})",
		R"({"features":["client_pass"],"client_pass":"2027-01-26T12:00:00Z"})",
		R"({"features":["client_pass"],"client_pass":{"expires_at":12345}})",
		R"({"features":["client_pass"],"client_pass":{"expires_at":"tomorrow"}})",
		R"({"features":[1,null,{"x":1}],"client_pass":{"expires_at":"2027-01-26T12:00:00Z"}})"};
	for(const char *pBad : apBad)
		EXPECT_NE(ReadFeatures(200, pBad, strlen(pBad), 1800900000, &Ends), EOutcome::HOLDS) << pBad;
	EXPECT_EQ(ReadFeatures(200, nullptr, 0, 1800900000, &Ends), EOutcome::OTHER);
}

TEST(KogClientPass, TheKeyIdIsNeverAnnouncedUnlessEverythingHolds)
{
	EXPECT_TRUE(KogHello::MayAnnounceKeyId(true, true, true));
	EXPECT_FALSE(KogHello::MayAnnounceKeyId(false, true, true)) << "the setting off: the hello is today's";
	EXPECT_FALSE(KogHello::MayAnnounceKeyId(true, false, true)) << "no pass known";
	EXPECT_FALSE(KogHello::MayAnnounceKeyId(true, true, false)) << "a locked key cannot sign";
}
