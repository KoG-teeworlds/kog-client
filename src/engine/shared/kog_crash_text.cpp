#include "kog_crash_text.h"

#include <base/str.h>

#include <game/kog_version.h>

namespace KogCrashText
{
void Report(char *pBuf, size_t Size, bool HasCrashLog)
{
	str_format(pBuf, static_cast<int>(Size),
		"Please take a screenshot and report this error at " KOG_ISSUES_URL "\n"
		"Nothing is sent automatically.\n"
		"The assert log in the 'dumps' folder of your config directory holds the last log lines before the error: "
		"they can name the server you were on, player names and file paths. Read it before you post it.\n"
		"%s\n",
		HasCrashLog ? "The crash log in the same folder lists program code and library paths, which can contain your user name." : "");
}
}
