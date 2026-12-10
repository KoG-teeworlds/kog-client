#ifndef GAME_KOG_CHANNEL_H
#define GAME_KOG_CHANNEL_H

#include "kog_version.h"

// The update channels of a build. The one place that lists them and what depends on the channel: CMakeLists.txt checks
// KOG_CHANNEL against the same names, and scripts/kog/check_brand_assets.sh checks both and that every file named here exists
enum class EKogChannel
{
	STABLE,
	CANARY,
	DEV,
};

struct SKogChannelInfo
{
	EKogChannel m_Channel;
	const char *m_pName;
	// Window icon in data/. Stable keeps the original logo, the others are derived from it by scripts/kog/make_channel_icons.py
	const char *m_pWindowIcon;
};

inline constexpr SKogChannelInfo KOG_CHANNELS[] = {
	{EKogChannel::STABLE, "stable", "kog_icon.png"},
	{EKogChannel::CANARY, "canary", "kog_icon_canary.png"},
	{EKogChannel::DEV, "dev", "kog_icon_dev.png"},
};

constexpr bool KogSameName(const char *pA, const char *pB)
{
	while(*pA != '\0' && *pA == *pB)
	{
		pA++;
		pB++;
	}
	return *pA == *pB;
}

// The entry of a channel name, or nullptr for a name that is none
constexpr const SKogChannelInfo *KogChannelByName(const char *pName)
{
	for(const SKogChannelInfo &Info : KOG_CHANNELS)
	{
		if(KogSameName(Info.m_pName, pName))
			return &Info;
	}
	return nullptr;
}

// The channel this build was made for (KOG_CLIENT_CHANNEL comes from CMake)
inline constexpr const SKogChannelInfo *KOG_THIS_CHANNEL = KogChannelByName(KOG_CLIENT_CHANNEL);
static_assert(KOG_THIS_CHANNEL != nullptr, "KOG_CLIENT_CHANNEL is not a channel listed in kog_channel.h");

#endif
