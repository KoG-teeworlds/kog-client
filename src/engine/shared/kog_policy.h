#ifndef ENGINE_SHARED_KOG_POLICY_H
#define ENGINE_SHARED_KOG_POLICY_H

#include <cstdint>
#include <string>
#include <vector>

// The client policy: which builds of the KoG client may use KoG features. The record, its rules and the test vector are in
// docs/CLIENT-POLICY.md and test_vectors/client-policy.json of the protocol repository. This is the decision only: reading
// the record from a document and checking its signature is not here, so a record that arrives here is already verified.
namespace KogPolicy {

enum
{
	MAX_REVOKED = 64,
	// a record that expired longer ago than this is ignored, as if there were none
	STALE_AFTER_SECONDS = 14 * 24 * 60 * 60,
};

enum class EDecision
{
	OK,
	SOFT, // below the minimum, inside the grace: say so, do not block
	HARD, // below the minimum after the grace, or revoked: no KoG features
};

struct SPolicy
{
	std::string m_Channel; // "stable", "canary" or "dev"
	int64_t m_Seq = 0;
	int64_t m_Issued = 0;
	int64_t m_Expires = 0;
	std::string m_MinBuild;
	std::vector<std::string> m_RevokedBuilds;
	int64_t m_GraceUntil = 0; // 0: none
	std::string m_Reason; // catalogue reference, KOG-CLI-0001
	std::string m_Advisory; // GHSA or CVE id for the screen text
	std::string m_LockdownMinSecure; // empty: no lockdown. Every older build of the channel is hard until m_LockdownLiftAt
	int64_t m_LockdownLiftAt = 0;
	bool m_UpdaterDisabled = false; // only together with a lockdown, and for as long as it lasts
};

// A build string of the KoG client: major.minor.patch (1 to 4 digits each), then nothing, or -canary.N or -dev.N with N at least 1.
// Writes the channel ("stable", "canary", "dev") when it is not null.
bool ParseBuild(const char *pBuild, const char **ppChannel = nullptr);

// What the policy says about this build. Anything that cannot be decided is OK: no policy, one for another channel, one that
// expired more than STALE_AFTER_SECONDS ago, a minimum that is not a build or is of another channel, a build that does not parse.
// A revoked build is hard whatever the age of the record (a revocation is not stale); the lockdown part ends at its lift time.
// A failed lookup must never lock anybody out. The caller passes only a record whose signature it verified.
EDecision Decide(const char *pBuild, const SPolicy *pPolicy, int64_t Now);

}

#endif
