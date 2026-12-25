#include <engine/shared/kog_crash_text.h>

#include <game/kog_version.h>

#include <gtest/gtest.h>

#include <string>

namespace
{
	std::string Text(bool HasCrashLog)
	{
		char aBuf[768];
		KogCrashText::Report(aBuf, sizeof(aBuf), HasCrashLog);
		return aBuf;
	}
}

TEST(KogCrashText, PointsToTheKogReportPage)
{
	for(const bool HasCrashLog : {false, true})
	{
		const std::string Report = Text(HasCrashLog);
		EXPECT_NE(Report.find(KOG_ISSUES_URL), std::string::npos);
		EXPECT_EQ(Report.find("ddnet"), std::string::npos);
		EXPECT_EQ(Report.find("DDNet"), std::string::npos);
		EXPECT_EQ(Report.find("wiki"), std::string::npos);
	}
	EXPECT_EQ(std::string(KOG_ISSUES_URL).rfind(KOG_REPOSITORY_URL, 0), 0u);
}

TEST(KogCrashText, SaysWhatIsSentAndWhatTheFilesHold)
{
	const std::string Report = Text(false);
	EXPECT_NE(Report.find("Nothing is sent automatically"), std::string::npos);
	EXPECT_NE(Report.find("assert log"), std::string::npos);
	EXPECT_NE(Report.find("server you were on"), std::string::npos);
	EXPECT_EQ(Report.find("crash log"), std::string::npos);
	EXPECT_NE(Text(true).find("crash log"), std::string::npos);
}

TEST(KogCrashText, HoldsNoPathOrUserName)
{
	for(const bool HasCrashLog : {false, true})
	{
		const std::string Report = Text(HasCrashLog);
		EXPECT_EQ(Report.find("/Users/"), std::string::npos);
		EXPECT_EQ(Report.find("/home/"), std::string::npos);
		EXPECT_EQ(Report.find("C:\\"), std::string::npos);
	}
}

TEST(KogCrashText, FitsTheBufferOfTheDialog)
{
	EXPECT_LT(Text(true).size(), 700u);
}
