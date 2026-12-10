#include <base/str.h>

#include <engine/shared/config.h>
#include <engine/shared/kog_streamer.h>

#include <gtest/gtest.h>

#include <string>

namespace {

std::string Masked(const char *pLine, bool *pChanged = nullptr)
{
	char aBuf[1024];
	const bool Changed = KogStreamer::MaskCommandLine(aBuf, sizeof(aBuf), pLine);
	if(pChanged)
		*pChanged = Changed;
	return aBuf;
}

} // namespace

TEST(KogStreamer, MasksTheArgumentsOfSecretCommands)
{
	EXPECT_EQ(Masked("/login 0123456789abcdef"), "/login ***");
	EXPECT_EQ(Masked("login 0123456789abcdef"), "login ***");
	EXPECT_EQ(Masked("/timeout abc"), "/timeout ***");
	EXPECT_EQ(Masked("/save secretcode"), "/save ***");
	EXPECT_EQ(Masked("/LOAD a b c"), "/LOAD ***");
	EXPECT_EQ(Masked("password hunter2"), "password ***");
	EXPECT_EQ(Masked("cl_run_on_join \"login 0123\""), "cl_run_on_join ***");
}

TEST(KogStreamer, LooksInsideChatAndSeparatedCommands)
{
	EXPECT_EQ(Masked("say /login 0123"), "say /login ***");
	EXPECT_EQ(Masked("say \"/login 0123\""), "say \"/login ***\"");
	EXPECT_EQ(Masked("say_team /code 77"), "say_team /code ***");
	EXPECT_EQ(Masked("/mc;timeout abc;emote happy 1"), "/mc;timeout ***;emote happy 1");
	EXPECT_EQ(Masked("echo hi; login 0123"), "echo hi;login ***");
}

TEST(KogStreamer, MasksBindLinesWithASecretAndOnlyThose)
{
	EXPECT_EQ(Masked("bind f4 \"say /login 0123\""), "bind f4 ***");
	EXPECT_EQ(Masked("bind f4 say /login 0123"), "bind f4 ***");
	EXPECT_EQ(Masked("bind f4 \"say /login 0123;say hi\""), "bind f4 ***");
	bool Changed = true;
	EXPECT_EQ(Masked("bind f5 \"say hello\"", &Changed), "bind f5 \"say hello\"");
	EXPECT_FALSE(Changed);
}

TEST(KogStreamer, LeavesOtherLinesAlone)
{
	const char *apLines[] = {
		"say hello there",
		"say /rank",
		"login", // no argument, nothing to hide
		"cl_showhud 1",
		"echo the load of the map",
		"; ;",
		"",
	};
	for(const char *pLine : apLines)
	{
		bool Changed = true;
		EXPECT_EQ(Masked(pLine, &Changed), pLine);
		EXPECT_FALSE(Changed) << pLine;
	}
}

TEST(KogStreamer, ASemicolonInQuotesDoesNotSplit)
{
	EXPECT_EQ(Masked("say \"a;b\""), "say \"a;b\"");
	EXPECT_EQ(Masked("say \"a;login 1\""), "say \"a;login 1\"");
}

TEST(KogStreamer, NeverGrowsPastTheBuffer)
{
	char aSmall[8];
	EXPECT_TRUE(KogStreamer::MaskCommandLine(aSmall, sizeof(aSmall), "/login 0123456789abcdef"));
	EXPECT_EQ(str_length(aSmall), 7);
}

TEST(KogStreamer, SecretNames)
{
	EXPECT_TRUE(KogStreamer::IsSecretVariable("password"));
	EXPECT_TRUE(KogStreamer::IsSecretVariable("cl_run_on_join"));
	EXPECT_TRUE(KogStreamer::IsSecretVariable("cl_kog_account_name"));
	EXPECT_FALSE(KogStreamer::IsSecretVariable("cl_kog_login"));
	EXPECT_FALSE(KogStreamer::IsSecretVariable("player_name"));
	EXPECT_TRUE(KogStreamer::IsSecretCommand("login"));
	EXPECT_FALSE(KogStreamer::IsSecretCommand("say"));
}

TEST(KogStreamer, TheSettingSwitchesTheHelpers)
{
	const int OldKog = g_Config.m_ClKogStreamerMode;
	const int OldDdnet = g_Config.m_ClStreamerMode;
	char aBuf[256];

	g_Config.m_ClKogStreamerMode = 0;
	g_Config.m_ClStreamerMode = 0;
	EXPECT_FALSE(KogStreamer::On());
	EXPECT_STREQ(KogStreamer::MaskPrivate("You won"), "You won");
	EXPECT_STREQ(KogStreamer::ShownCommand("login 0123", aBuf, sizeof(aBuf)), "login 0123");

	g_Config.m_ClKogStreamerMode = 1;
	EXPECT_TRUE(KogStreamer::On());
	EXPECT_STREQ(KogStreamer::MaskPrivate("You won"), KogStreamer::PRIVATE_TEXT);
	EXPECT_STREQ(KogStreamer::ShownCommand("login 0123", aBuf, sizeof(aBuf)), "login ***");
	EXPECT_STREQ(KogStreamer::ShownCommand("say hi", aBuf, sizeof(aBuf)), "say hi");

	g_Config.m_ClKogStreamerMode = 0;
	g_Config.m_ClStreamerMode = 1;
	EXPECT_TRUE(KogStreamer::On());

	g_Config.m_ClKogStreamerMode = OldKog;
	g_Config.m_ClStreamerMode = OldDdnet;
}
