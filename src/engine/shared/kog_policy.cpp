#include "kog_policy.h"

#include <engine/shared/kog_update.h>

#include <base/str.h>

namespace KogPolicy {

bool ParseBuild(const char *pBuild, const char **ppChannel)
{
	if(pBuild == nullptr)
		return false;
	KogUpdate::SVersion Version;
	if(!KogUpdate::ParseVersion(pBuild, &Version))
		return false;
	// prerelease numbers start at 1
	if(Version.m_Kind != 2 && Version.m_Number < 1)
		return false;
	if(ppChannel != nullptr)
		*ppChannel = KogUpdate::ChannelOfVersion(pBuild);
	return true;
}

EDecision Decide(const char *pBuild, const SPolicy *pPolicy, int64_t Now)
{
	const char *pChannel = nullptr;
	if(pPolicy == nullptr || !ParseBuild(pBuild, &pChannel) || pChannel == nullptr)
		return EDecision::OK;
	if(pPolicy->m_Channel != pChannel)
		return EDecision::OK;
	for(const std::string &Revoked : pPolicy->m_RevokedBuilds)
	{
		if(Revoked == pBuild)
			return EDecision::HARD;
	}
	if(Now > pPolicy->m_Expires + STALE_AFTER_SECONDS)
		return EDecision::OK;
	if(!pPolicy->m_LockdownMinSecure.empty() && Now < pPolicy->m_LockdownLiftAt)
	{
		const char *pSecureChannel = nullptr;
		bool Ok = false;
		if(ParseBuild(pPolicy->m_LockdownMinSecure.c_str(), &pSecureChannel) && pSecureChannel != nullptr && str_comp(pSecureChannel, pChannel) == 0 &&
			KogUpdate::CompareVersions(pBuild, pPolicy->m_LockdownMinSecure.c_str(), &Ok) < 0 && Ok)
			return EDecision::HARD;
	}
	const char *pMinChannel = nullptr;
	if(!ParseBuild(pPolicy->m_MinBuild.c_str(), &pMinChannel) || pMinChannel == nullptr || str_comp(pMinChannel, pChannel) != 0)
		return EDecision::OK;
	bool Ok = false;
	if(KogUpdate::CompareVersions(pBuild, pPolicy->m_MinBuild.c_str(), &Ok) >= 0 || !Ok)
		return EDecision::OK;
	return pPolicy->m_GraceUntil != 0 && Now < pPolicy->m_GraceUntil ? EDecision::SOFT : EDecision::HARD;
}

}
