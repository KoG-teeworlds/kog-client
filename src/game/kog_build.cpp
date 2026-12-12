#include "kog_build.h"

#include <base/str.h>

#include <engine/shared/kog_network.h>

void KogBuild::Describe(char *pBuf, size_t Size, const char *pPlatform, const char *pRenderer, const char *pCommit)
{
	str_format(pBuf, Size, "%s (%s channel)\nBased on DDNet %s and TClient %s\nSystem: %s\nGraphics: %s\nCommit: %s\nKoG network: %s",
		DISPLAY, CHANNEL, BASE_DDNET, BASE_TCLIENT,
		pPlatform != nullptr ? pPlatform : "unknown",
		pRenderer != nullptr ? pRenderer : "unknown",
		pCommit != nullptr && pCommit[0] != '\0' ? pCommit : "unknown",
		KogNetwork::Summary());
}
