#ifndef GAME_KOG_BUILD_H
#define GAME_KOG_BUILD_H

#include <base/detect.h>

#include "kog_channel.h"
#include "version.h"

#include <cstddef>

// The one place that says which version of the client this is (docs/VERSIONS.md). Everything a player reads, copies into a report,
// or a log and a crash report prints comes from here. Nothing in this file is sent as the game version of the handshake: that stays
// GAME_VERSION, GAME_NETVERSION and GAME_NETVERSION7 of version.h, which vanilla Teeworlds and DDNet servers compare.
namespace KogBuild
{
	// "1.2.3" or "1.2.3-canary.45": semver of the release data (kog_version.h, CMake adds the channel and the build number)
	inline constexpr const char *VERSION = KOG_CLIENT_VERSION;
	// "KoG 1.2.3-canary.45": the short form for the main menu and for reports
	inline constexpr const char *DISPLAY = "KoG " KOG_CLIENT_VERSION;
	inline constexpr const char *CHANNEL = KOG_CLIENT_CHANNEL;
	// The upstream bases, from the constants of version.h
	inline constexpr const char *BASE_DDNET = GAME_RELEASE_VERSION;
	inline constexpr const char *BASE_TCLIENT = TCLIENT_VERSION;

	struct SVersion
	{
		bool m_Valid = false;
		int m_Major = 0;
		int m_Minor = 0;
		int m_Patch = 0;
		EKogChannel m_Channel = EKogChannel::STABLE;
		int m_Build = 0; // 0 for a stable build
	};

	namespace Detail
	{
		constexpr bool Number(const char *&pText, int *pOut)
		{
			if(*pText < '0' || *pText > '9')
				return false;
			long long Value = 0;
			int Digits = 0;
			while(*pText >= '0' && *pText <= '9')
			{
				Value = Value * 10 + (*pText - '0');
				pText++;
				if(++Digits > 6)
					return false;
			}
			*pOut = (int)Value;
			return true;
		}

		constexpr bool Prefix(const char *&pText, const char *pWord)
		{
			const char *p = pText;
			while(*pWord != '\0')
			{
				if(*p++ != *pWord++)
					return false;
			}
			pText = p;
			return true;
		}
	}

	// "1.2.3", "1.2.3-canary.45" or "1.2.3-dev.7"; anything else is not valid. A prerelease needs a build number above 0.
	constexpr SVersion Parse(const char *pText)
	{
		SVersion V;
		if(pText == nullptr)
			return V;
		if(!Detail::Number(pText, &V.m_Major) || *pText++ != '.' || !Detail::Number(pText, &V.m_Minor) || *pText++ != '.' || !Detail::Number(pText, &V.m_Patch))
			return V;
		if(*pText == '\0')
		{
			V.m_Valid = true;
			return V;
		}
		if(Detail::Prefix(pText, "-canary."))
			V.m_Channel = EKogChannel::CANARY;
		else if(Detail::Prefix(pText, "-dev."))
			V.m_Channel = EKogChannel::DEV;
		else
			return V;
		if(!Detail::Number(pText, &V.m_Build) || V.m_Build == 0 || *pText != '\0')
			return SVersion();
		V.m_Valid = true;
		return V;
	}

	// What the build says about itself, in the form that goes into a bug report: version, base, channel, system, graphics, commit.
	// pCommit and pRenderer may be null.
	void Describe(char *pBuf, size_t Size, const char *pPlatform, const char *pRenderer, const char *pCommit);
}

#endif
