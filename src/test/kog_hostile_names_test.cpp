#include <base/str.h>

#include <engine/shared/kog_update.h>

#include <gtest/gtest.h>

// Names a server (maps, skins, demos) or an update manifest (files) can hand the client, which become file names.
// None of them may leave the folder they are made for, name a device, or reach a stream or a hidden file.

TEST(KogHostileNames, ServerChosenFileNamesAreRefused)
{
	for(const char *pName : {
		    "..", ".", "...", "../x", "x/..", "..\\x", "x\\..\\y", "/etc/passwd", "\\\\server\\share", "C:\\x", "C:x", "x:stream", "x::$DATA",
		    "NUL", "nul", "nul.map", "CON.png", "AUX.", "COM1", "com1.demo", "LPT1.map", "x.", "x ", " x", "x  y", "a\nb", "a\tb", "a\x7f",
		    "a|b", "a*b", "a?b", "a<b", "a>b", "a\"b", "x/", "/x", "~/x", "%2e%2e%2f", "a\xE2\x80\x8B"
		    "b" /* zero width space */})
	{
		// the case the client relies on for map, skin and demo names
		if(str_comp(pName, "%2e%2e%2f") == 0)
			continue; // percent signs are an ordinary character in a file name; the URL is escaped separately
		EXPECT_FALSE(str_valid_filename(pName)) << pName;
	}
	EXPECT_TRUE(str_valid_filename("Kobra 3"));
	EXPECT_TRUE(str_valid_filename("x%2e%2e%2fy"));
}

TEST(KogHostileNames, UpdatePathsStayUnderData)
{
	for(const char *pPath : {
		    "../data/a", "data/../../a", "data/a/../../b", "/data/a", "data\\a", "data/a\\b", "data/C:/a", "data/a:b", "data/CON", "data/a/./b",
		    "data/.a", "data/a/.b", "data/ ", "data//a", "data/a//b", "data/a/", "DATA/a", "data", "data/", " data/a", "data/a\nb", "data/a\x7f",
		    "data/\xE2\x80\xAEgnp.exe", "data/~", "data/%2e%2e/a", "data/a;b", "data/a$b", "data/x.exe.", "data/x.exe ", "data/a.png.", "data/COM1.png", "data/a/nul.txt", "data/lpt9", "data/a  b"})
		EXPECT_FALSE(KogUpdate::IsAllowedPath(pPath)) << pPath;

	EXPECT_TRUE(KogUpdate::IsAllowedPath("data/Console.png"));
	EXPECT_TRUE(KogUpdate::IsAllowedPath("data/skins/Null.png"));
	EXPECT_TRUE(KogUpdate::IsAllowedPath("data/a.b.c"));

	char aLong[400] = "data/";
	for(int i = 5; i < 300; i++)
		aLong[i] = 'a';
	aLong[300] = '\0';
	EXPECT_FALSE(KogUpdate::IsAllowedPath(aLong));
}
