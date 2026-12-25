#include <game/kog_build.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>

using namespace KogBuild;

TEST(KogBuild, ParsesTheVersionsOfTheThreeChannels)
{
	static_assert(Parse("1.2.3").m_Valid);
	static_assert(Parse("0.1.0-canary.68").m_Channel == EKogChannel::CANARY);
	static_assert(Parse("0.1.0-canary.68").m_Build == 68);
	static_assert(Parse("10.20.30-dev.7").m_Channel == EKogChannel::DEV);
	EXPECT_EQ(Parse("1.2.3").m_Build, 0);
	EXPECT_EQ(Parse("1.2.3").m_Channel, EKogChannel::STABLE);
}

TEST(KogBuild, RefusesWhatIsNotAVersion)
{
	for(const char *pText : {"", "1", "1.2", "1.2.3.4", "1.2.3-", "1.2.3-canary", "1.2.3-canary.", "1.2.3-canary.0", "1.2.3-beta.1", "1.2.3-canary.1x", "a.b.c", "1.2.3 ", "1.2.3-canary.1234567", "1234567.1.1", "-1.2.3"})
		EXPECT_FALSE(Parse(pText).m_Valid) << pText;
	EXPECT_FALSE(Parse(nullptr).m_Valid);
}

TEST(KogBuild, TheVersionOfThisBuildIsValidAndMatchesItsChannel)
{
	const SVersion V = Parse(VERSION);
	ASSERT_TRUE(V.m_Valid) << VERSION;
	EXPECT_EQ(V.m_Channel, KOG_THIS_CHANNEL->m_Channel) << "the version suffix and the channel of the build differ";
	EXPECT_EQ(V.m_Channel == EKogChannel::STABLE, V.m_Build == 0);
}

TEST(KogBuild, TheShortFormIsTheNameAndTheVersion)
{
	EXPECT_EQ(std::strcmp(DISPLAY, (std::string("KoG ") + VERSION).c_str()), 0);
}

TEST(KogBuild, TheUpstreamBasesAreTheConstantsOfUpstream)
{
	// not typed a second time: they are the macros of version.h
	EXPECT_STREQ(KOG_BASED_ON_DDNET, GAME_RELEASE_VERSION);
	EXPECT_STREQ(KOG_BASED_ON_TCLIENT, TCLIENT_VERSION);
	EXPECT_STREQ(BASE_DDNET, GAME_RELEASE_VERSION);
	EXPECT_STREQ(BASE_TCLIENT, TCLIENT_VERSION);
}

// What vanilla Teeworlds and DDNet servers compare. This must not change with the KoG version: the strings are the ones of DDNet 20.1
// and of the Teeworlds 0.6 and 0.7 protocols. A change here breaks joining vanilla servers; change it only with an upstream merge.
TEST(KogBuild, TheStringsOfTheHandshakeAreTheVanillaOnes)
{
	EXPECT_STREQ(GAME_NETVERSION, "0.6 626fce9a778df4d4");
	EXPECT_STREQ(GAME_NETVERSION7, "0.7 802f1be60a05665f");
	EXPECT_EQ(CLIENT_VERSION7, 0x0705);
	EXPECT_EQ(std::strncmp(GAME_VERSION, "0.6, ", 5), 0);
	EXPECT_STREQ(GAME_VERSION + 5, GAME_RELEASE_VERSION);
	EXPECT_EQ(std::strstr(GAME_VERSION, "KoG"), nullptr);
	EXPECT_EQ(std::strstr(GAME_NETVERSION, "KoG"), nullptr);
}

TEST(KogBuild, DescribeNamesEverythingAndNeverPrintsNull)
{
	char aBuf[512];
	Describe(aBuf, sizeof(aBuf), "linux x86_64", "OpenGL 3.3 Mesa", "abc1234");
	EXPECT_NE(std::strstr(aBuf, DISPLAY), nullptr);
	EXPECT_NE(std::strstr(aBuf, BASE_DDNET), nullptr);
	EXPECT_NE(std::strstr(aBuf, "linux x86_64"), nullptr);
	EXPECT_NE(std::strstr(aBuf, "abc1234"), nullptr);
	EXPECT_NE(std::strstr(aBuf, "KoG network: "), nullptr); // the state and the last reason, nothing else about the network
	Describe(aBuf, sizeof(aBuf), nullptr, nullptr, nullptr);
	EXPECT_NE(std::strstr(aBuf, "unknown"), nullptr);
	char aSmall[16];
	Describe(aSmall, sizeof(aSmall), "linux", "gl", "abc"); // cut, never overflows
	EXPECT_LT(std::strlen(aSmall), sizeof(aSmall));
}
