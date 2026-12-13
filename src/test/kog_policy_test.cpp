#include <engine/shared/json.h>
#include <engine/shared/kog_policy.h>

#include <test/kog_policy_vector.h>

#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>

using namespace KogPolicy;

namespace {

int64_t Int(const json_value *pObject, const char *pName)
{
	const json_value *pValue = json_object_get(pObject, pName);
	return pValue->type == json_integer ? pValue->u.integer : 0;
}

std::string Str(const json_value *pObject, const char *pName)
{
	const json_value *pValue = json_object_get(pObject, pName);
	return pValue->type == json_string ? pValue->u.string.ptr : "";
}

EDecision Expected(const std::string &Name)
{
	return Name == "ok" ? EDecision::OK : Name == "soft" ? EDecision::SOFT : EDecision::HARD;
}

class VectorFile : public ::testing::Test
{
protected:
	json_value *m_pRoot = nullptr;
	void SetUp() override { m_pRoot = JsonParse(KOG_POLICY_VECTOR, strlen(KOG_POLICY_VECTOR)); }
	void TearDown() override { json_value_free(m_pRoot); }
};

}

TEST_F(VectorFile, EveryBuildStringIsReadAsTheProtocolSaysAndNothingElseParses)
{
	ASSERT_NE(m_pRoot, nullptr);
	const json_value *pBuilds = json_object_get(m_pRoot, "builds");
	ASSERT_GT(json_array_length(pBuilds), 10);
	for(int i = 0; i < json_array_length(pBuilds); i++)
	{
		const json_value *pCase = json_array_get(pBuilds, i);
		const std::string Build = Str(pCase, "build");
		const json_value *pParsed = json_object_get(pCase, "parsed");
		const char *pChannel = nullptr;
		const bool Ok = ParseBuild(Build.c_str(), &pChannel);
		EXPECT_EQ(Ok, pParsed->type == json_array) << Build;
		if(Ok && pParsed->type == json_array)
		{
			EXPECT_STREQ(pChannel, json_array_get(pParsed, 3)->u.string.ptr) << Build;
		}
	}
}

TEST_F(VectorFile, EveryDecisionIsTheOneOfTheProtocol)
{
	ASSERT_NE(m_pRoot, nullptr);
	EXPECT_EQ(Int(m_pRoot, "stale_after_seconds"), STALE_AFTER_SECONDS);
	const json_value *pDecisions = json_object_get(m_pRoot, "decisions");
	ASSERT_GT(json_array_length(pDecisions), 15);
	for(int i = 0; i < json_array_length(pDecisions); i++)
	{
		const json_value *pCase = json_array_get(pDecisions, i);
		const json_value *pPolicy = json_object_get(pCase, "policy");
		SPolicy Policy;
		const SPolicy *pUse = nullptr;
		// a record whose signature was not verified never reaches Decide
		if(pPolicy->type == json_object && json_object_get(pPolicy, "verified")->u.boolean)
		{
			Policy.m_Channel = Str(pPolicy, "channel");
			Policy.m_Expires = Int(pPolicy, "expires");
			Policy.m_MinBuild = Str(pPolicy, "min_build");
			Policy.m_GraceUntil = Int(pPolicy, "grace_until");
			const json_value *pLockdown = json_object_get(pPolicy, "lockdown");
			if(pLockdown->type == json_object)
			{
				Policy.m_LockdownMinSecure = Str(pLockdown, "min_secure_build");
				Policy.m_LockdownLiftAt = Int(pLockdown, "lift_at");
			}
			const json_value *pRevoked = json_object_get(pPolicy, "revoked_builds");
			for(int r = 0; r < json_array_length(pRevoked); r++)
				Policy.m_RevokedBuilds.push_back(json_array_get(pRevoked, r)->u.string.ptr);
			pUse = &Policy;
		}
		EXPECT_EQ(Decide(Str(pCase, "build").c_str(), pUse, Int(pCase, "now")), Expected(Str(pCase, "decision"))) << Str(pCase, "name");
	}
}

TEST(KogPolicy, TheRealBuildsOfTheCanaryChannel)
{
	SPolicy Policy;
	Policy.m_Channel = "canary";
	Policy.m_Expires = 2000;
	Policy.m_MinBuild = "0.1.0-canary.60";
	for(int n = 54; n <= 68; n++)
	{
		char aBuild[32];
		snprintf(aBuild, sizeof(aBuild), "0.1.0-canary.%d", n);
		EXPECT_EQ(Decide(aBuild, &Policy, 1000), n >= 60 ? EDecision::OK : EDecision::HARD) << aBuild;
	}
	Policy.m_GraceUntil = 1500;
	EXPECT_EQ(Decide("0.1.0-canary.59", &Policy, 1000), EDecision::SOFT);
	EXPECT_EQ(Decide("0.1.0-canary.59", &Policy, 1500), EDecision::HARD);
}

TEST(KogPolicy, ARevokedBuildIsHardWhateverTheGrace)
{
	SPolicy Policy;
	Policy.m_Channel = "canary";
	Policy.m_Expires = 2000;
	Policy.m_MinBuild = "0.1.0-canary.1";
	Policy.m_GraceUntil = 5000;
	Policy.m_RevokedBuilds = {"0.1.0-canary.68"};
	EXPECT_EQ(Decide("0.1.0-canary.68", &Policy, 1000), EDecision::HARD);
	EXPECT_EQ(Decide("0.1.0-canary.67", &Policy, 1000), EDecision::OK);
}

TEST(KogPolicy, NothingThatCannotBeDecidedBlocks)
{
	EXPECT_EQ(Decide("0.1.0-canary.1", nullptr, 0), EDecision::OK);
	SPolicy Policy;
	Policy.m_Channel = "canary";
	Policy.m_Expires = 1000;
	Policy.m_MinBuild = "0.1.0-canary.60";
	EXPECT_EQ(Decide(nullptr, &Policy, 0), EDecision::OK);
	EXPECT_EQ(Decide("", &Policy, 0), EDecision::OK);
	EXPECT_EQ(Decide("0.1.0-canary.1", &Policy, 1000 + STALE_AFTER_SECONDS + 1), EDecision::OK);
	EXPECT_EQ(Decide("0.1.0-canary.1", &Policy, 1000 + STALE_AFTER_SECONDS), EDecision::HARD);
}
