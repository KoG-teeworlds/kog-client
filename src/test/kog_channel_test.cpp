#include <game/kog_channel.h>

#include <gtest/gtest.h>

TEST(KogChannel, EveryNameResolvesToItsEntry)
{
	for(const SKogChannelInfo &Info : KOG_CHANNELS)
	{
		const SKogChannelInfo *pFound = KogChannelByName(Info.m_pName);
		ASSERT_NE(pFound, nullptr) << Info.m_pName;
		EXPECT_EQ(pFound->m_Channel, Info.m_Channel);
	}
}

TEST(KogChannel, UnknownNamesResolveToNothing)
{
	EXPECT_EQ(KogChannelByName(""), nullptr);
	EXPECT_EQ(KogChannelByName("Stable"), nullptr);
	EXPECT_EQ(KogChannelByName("canary2"), nullptr);
	EXPECT_EQ(KogChannelByName("dev "), nullptr);
}

TEST(KogChannel, StableKeepsTheOriginalWindowIcon)
{
	const SKogChannelInfo *pStable = KogChannelByName("stable");
	ASSERT_NE(pStable, nullptr);
	EXPECT_STREQ(pStable->m_pWindowIcon, "kog_icon.png");
}

TEST(KogChannel, EachChannelHasItsOwnWindowIcon)
{
	for(const SKogChannelInfo &A : KOG_CHANNELS)
	{
		for(const SKogChannelInfo &B : KOG_CHANNELS)
		{
			if(A.m_Channel != B.m_Channel)
			{
				EXPECT_STRNE(A.m_pWindowIcon, B.m_pWindowIcon);
			}
		}
	}
}

TEST(KogChannel, ThisBuildIsAChannel)
{
	ASSERT_NE(KOG_THIS_CHANNEL, nullptr);
	EXPECT_STREQ(KOG_THIS_CHANNEL->m_pName, KOG_CLIENT_CHANNEL);
}
