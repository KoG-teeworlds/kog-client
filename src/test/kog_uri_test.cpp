#include <engine/shared/kog_uri.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>

using namespace KogUri;

namespace {

bool Origin(const char *pUrl, SWebOrigin *pOrigin = nullptr)
{
	SWebOrigin Local;
	return ParseWebOrigin(pUrl, strlen(pUrl), pOrigin ? pOrigin : &Local);
}

}

TEST(KogUri, ParsesComponents)
{
	SUri Uri;
	ASSERT_TRUE(Parse("HTTPS://User:pw@Example.COM:8443/a/b%20c?x=1&y=@#frag", &Uri));
	EXPECT_EQ(Uri.m_Scheme, "https");
	EXPECT_TRUE(Uri.m_HasUserInfo);
	EXPECT_EQ(Uri.m_Host, "example.com");
	EXPECT_EQ(Uri.m_Port, 8443);
	EXPECT_EQ(Uri.m_Path, "/a/b%20c");
	EXPECT_TRUE(Uri.m_HasQuery);
	EXPECT_TRUE(Uri.m_HasFragment);
	ASSERT_TRUE(Parse("mailto:a@b.example", &Uri));
	EXPECT_FALSE(Uri.m_HasAuthority);
	ASSERT_TRUE(Parse("https://[2001:db8::1]:443/x", &Uri));
	EXPECT_EQ(Uri.m_Host, "[2001:db8::1]");
}

TEST(KogUri, RejectsWhatTheGrammarForbids)
{
	for(const char *pBad : {
		    "", "kog.tw", "//kog.tw/x", "/x", "1http://a", "https//a", "https://a b/", "https://a\tb/", "https://a\nb/", "https://a\r/",
		    "https://a\\b/", "https://a.example\\@kog.tw/", "https://a/\x7f", "https://a/\xc3\xa4", "https://a/%zz", "https://a/%4", "https://a/%",
		    "https://a/\"", "https://a/<", "https://a/{}", "https://a/|", "https://a/^", "https://a/`",
		    "https://a@b@c/", "https://a:b:c/", "https://a:80x/", "https://[::1/", "https://[::1]x/", "https://[::1%25eth0]/", "https://[fe80::1%eth0]/",
		    "https://[1:2:3:4:5:6:7:8:9]/", "https://[1:2:3]/", "https://[::1::2]/", "https://[:1::]/", "https://[12345::]/", "https://[::1.2.3]/",
		    "https://[::256.1.1.1]/", "https://[::01.1.1.1]/", "https://[1:2:3:4:5:6:7:8::]/", "https://[vx.a]/", "https://[v1.]/",
		    "https://a/#b#c", "https://a/#%", "https://a?%"})
	{
		SUri Uri;
		EXPECT_FALSE(Parse(pBad, &Uri)) << pBad;
	}
	SUri Uri;
	EXPECT_FALSE(Parse("https://a\0b/", 12, &Uri));
}

TEST(KogUri, AcceptsValidIpLiterals)
{
	for(const char *pOk : {"https://[::]/", "https://[::1]/", "https://[1::]/", "https://[1:2:3:4:5:6:7:8]/", "https://[1:2:3:4:5:6:7::]/", "https://[::ffff:1.2.3.4]/", "https://[2001:DB8::1]:8443/", "https://[v1.a:b]/"})
	{
		SUri Uri;
		EXPECT_TRUE(Parse(pOk, &Uri)) << pOk;
	}
}

TEST(KogUri, WebOriginTable)
{
	SWebOrigin O;
	ASSERT_TRUE(Origin("https://kog.tw", &O));
	EXPECT_TRUE(O.m_Https);
	EXPECT_EQ(O.m_Port, 443);
	EXPECT_FALSE(O.m_HasPath);
	ASSERT_TRUE(Origin("http://KOG.tw:80/x", &O));
	EXPECT_FALSE(O.m_Https);
	EXPECT_EQ(O.m_Port, 80);
	EXPECT_EQ(O.m_Host, "kog.tw");
	EXPECT_TRUE(O.m_HasPath);
	ASSERT_TRUE(Origin("https://kog.tw?x", &O));
	EXPECT_TRUE(O.m_HasPath);
	ASSERT_TRUE(Origin("https://kog.tw#x", &O));
	EXPECT_TRUE(O.m_HasPath);
	ASSERT_TRUE(Origin("https://[::1]:8443/x", &O));
	EXPECT_EQ(O.m_Host, "[::1]");
	EXPECT_EQ(O.m_Port, 8443);
	ASSERT_TRUE(Origin("https://kog.tw:0443/x", &O));
	EXPECT_EQ(O.m_Port, 443);
	ASSERT_TRUE(Origin("HTTPS://KOG.TW/x", &O));
	EXPECT_TRUE(O.m_Https);
	ASSERT_TRUE(Origin("https://evil.example#@kog.tw/", &O));
	EXPECT_EQ(O.m_Host, "evil.example");
	ASSERT_TRUE(Origin("https://evil.example/?a=@kog.tw", &O));
	EXPECT_EQ(O.m_Host, "evil.example");
	ASSERT_TRUE(Origin("https://evil.example/%2F@kog.tw", &O));
	EXPECT_EQ(O.m_Host, "evil.example");

	for(const char *pBad : {
		    "https://good.example@evil.example/", "https://good.example:pw@evil.example/", "https://@kog.tw/", "https://evil.example\\@kog.tw/",
		    "https://kog.tw:/x", "https://kog.tw:0/x", "https://kog.tw:65536/x", "https://kog.tw:999999999999999999/x",
		    "https:///x", "https://", "https://:443/", "https://%6bog.tw/", "https://kog%2etw/", "https://[::1%25lo]/", "https://[v1.x]/",
		    "ftp://kog.tw/", "file:///etc/passwd", "javascript:alert(1)", "https:kog.tw", "https:/kog.tw", "//kog.tw/", " https://kog.tw/",
		    "https://kog.tw/ ", "https://kog.tw/\n", "\thttps://kog.tw/", "https://kog.tw/%2", "https://kog.tw:80:80/"})
		EXPECT_FALSE(Origin(pBad)) << pBad;
}

TEST(KogUri, SchemeGate)
{
	EXPECT_TRUE(IsWebUrl("https://kog.tw/a?b=c#d", false));
	EXPECT_FALSE(IsWebUrl("http://kog.tw/", false));
	EXPECT_TRUE(IsWebUrl("http://kog.tw/", true));
	EXPECT_FALSE(IsWebUrl("https://", true));
	EXPECT_FALSE(IsWebUrl("https://kog.tw/ x", true));
	EXPECT_FALSE(IsWebUrl(nullptr, true));
}

TEST(KogUri, LogShowsHostOnly)
{
	std::string Host;
	ASSERT_TRUE(WebHostForLog("https://Kog.tw:8443/oauth?state=SECRET#x", &Host));
	EXPECT_EQ(Host, "kog.tw");
	EXPECT_FALSE(WebHostForLog("https://kog.tw/?state=SECRET with space", &Host));
}

TEST(KogUri, DotSegmentsAndEncodedSeparators)
{
	for(const char *pBad : {"/a/../b", "/a/./b", "/a/%2e%2e/b", "/a/%2E/b", "/a/.%2e/b", "/a%2fb", "/a%5Cb", "/.."})
		EXPECT_TRUE(PathHasDotOrEncodedSeparator(pBad)) << pBad;
	for(const char *pOk : {"/a/b", "/a..b/c", "/.hidden", "/a/b.c/", "/a%20b", "/..."})
		EXPECT_FALSE(PathHasDotOrEncodedSeparator(pOk)) << pOk;
}
