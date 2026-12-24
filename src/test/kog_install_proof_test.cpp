#include "kog_install_proof_vector.h"
#include "test.h"

#include <base/detect.h>
#include <base/fs.h>
#include <base/io.h>
#include <base/str.h>

#include <engine/shared/json.h>
#include <engine/shared/kog_hello.h>
#include <engine/shared/kog_install_key.h>
#include <engine/shared/kog_install_proof.h>
#include <engine/shared/packer.h>
#include <engine/shared/uuid_manager.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

using namespace KogInstallProof;

namespace {

std::vector<uint8_t> Hex(const std::string &Text)
{
	std::vector<uint8_t> Out;
	for(size_t i = 0; i + 1 < Text.size(); i += 2)
		Out.push_back((uint8_t)std::stoi(Text.substr(i, 2), nullptr, 16));
	return Out;
}

std::string ToHex(const uint8_t *pData, size_t Size)
{
	static const char *s_pDigits = "0123456789abcdef";
	std::string Out;
	for(size_t i = 0; i < Size; i++)
	{
		Out += s_pDigits[pData[i] >> 4];
		Out += s_pDigits[pData[i] & 15];
	}
	return Out;
}

std::string Uuid(const char *pName)
{
	char aBuf[UUID_MAXSTRSIZE];
	FormatUuid(CalculateUuid(pName), aBuf, sizeof(aBuf));
	return aBuf;
}

std::string Str(const json_value *pObject, const char *pName)
{
	const json_value *pValue = json_object_get(pObject, pName);
	EXPECT_TRUE(pValue != nullptr && pValue->type == json_string) << pName;
	return pValue != nullptr && pValue->type == json_string ? pValue->u.string.ptr : "";
}

class CVector
{
public:
	json_value *m_pRoot;
	CVector() { m_pRoot = JsonParse(KOG_INSTALL_PROOF_VECTOR, str_length(KOG_INSTALL_PROOF_VECTOR)); }
	~CVector()
	{
		if(m_pRoot != nullptr)
			json_value_free(m_pRoot);
	}
	std::string Text(const char *pName) const { return Str(m_pRoot, pName); }
	const json_value *Object(const char *pName) const { return json_object_get(m_pRoot, pName); }
};

// the fixed seed of the vector: 00 01 02 .. 1f
void TestSeed(uint8_t (&aSeed)[SEED_SIZE])
{
	for(int i = 0; i < SEED_SIZE; i++)
		aSeed[i] = (uint8_t)i;
}

template<size_t N>
void Copy(uint8_t (&aDst)[N], const std::string &Hexed)
{
	const std::vector<uint8_t> Bytes = Hex(Hexed);
	ASSERT_EQ(Bytes.size(), N);
	memcpy(aDst, Bytes.data(), N);
}

// the message id (1 byte) and the uuid (16 bytes) come first
constexpr size_t HEAD = 17;

} // namespace

TEST(KogInstallProof, MessagesAndCapabilityMatchTheVector)
{
	CVector Vector;
	ASSERT_TRUE(Vector.m_pRoot != nullptr);
	const json_value *pMessages = Vector.Object("messages");
	EXPECT_EQ(Uuid("kog-install-proof-challenge@kog.tw"), Str(pMessages, "kog-install-proof-challenge@kog.tw"));
	EXPECT_EQ(Uuid("kog-install-proof@kog.tw"), Str(pMessages, "kog-install-proof@kog.tw"));
	const json_value *pCapability = Vector.Object("capability");
	EXPECT_EQ(json_object_get(pCapability, "id")->u.integer, 10);
	EXPECT_EQ(KogHello::WireId(EKogCap::INSTALL_PROOF), 10);
	EXPECT_EQ(Str(pCapability, "name"), KogHello::Label(EKogCap::INSTALL_PROOF));
	EXPECT_EQ(Vector.Text("domain"), ToHex(reinterpret_cast<const uint8_t *>(SIGN_DOMAIN), str_length(SIGN_DOMAIN) + 1));
	EXPECT_EQ(Vector.Text("id_domain"), ToHex(reinterpret_cast<const uint8_t *>(ID_DOMAIN), str_length(ID_DOMAIN) + 1));
}

TEST(KogInstallProof, PublicKeyAndIdAreThoseOfTheVector)
{
	CVector Vector;
	uint8_t aSeed[SEED_SIZE];
	TestSeed(aSeed);
	uint8_t aPublicKey[KEY_SIZE];
	PublicKey(aSeed, aPublicKey);
	EXPECT_EQ(ToHex(aPublicKey, sizeof(aPublicKey)), Vector.Text("public_key"));
	uint8_t aId[ID_SIZE];
	DeriveId(aPublicKey, aId);
	EXPECT_EQ(ToHex(aId, sizeof(aId)), Vector.Text("install_id"));
}

TEST(KogInstallProof, ReadsTheChallengeOfTheVector)
{
	CVector Vector;
	const json_value *pChallenge = Vector.Object("challenge");
	const std::vector<uint8_t> Bytes = Hex(Str(pChallenge, "wire"));
	ASSERT_GT(Bytes.size(), HEAD);
	CUnpacker Unpacker;
	Unpacker.Reset(Bytes.data() + HEAD, (int)Bytes.size() - (int)HEAD);
	SChallenge Challenge;
	ASSERT_TRUE(UnpackChallenge(&Unpacker, &Challenge));
	EXPECT_EQ(ToHex(Challenge.m_aNonce, NONCE_SIZE), Str(pChallenge, "nonce"));
	EXPECT_STREQ(Challenge.m_aServerId, Str(pChallenge, "server_id").c_str());
	EXPECT_EQ(Challenge.m_TtlMs, 30000);
}

TEST(KogInstallProof, SignsTheChallengeOfTheVectorToTheExpectedAnswer)
{
	CVector Vector;
	const json_value *pChallengeJson = Vector.Object("challenge");
	SChallenge Challenge;
	Copy(Challenge.m_aNonce, Str(pChallengeJson, "nonce"));
	str_copy(Challenge.m_aServerId, Str(pChallengeJson, "server_id").c_str());
	Challenge.m_TtlMs = 30000;

	uint8_t aSeed[SEED_SIZE];
	TestSeed(aSeed);
	uint8_t aPublicKey[KEY_SIZE];
	uint8_t aSignature[SIGNATURE_SIZE];
	ASSERT_TRUE(Sign(aSeed, "203.0.113.7:8303", Challenge, aPublicKey, aSignature));
	EXPECT_EQ(ToHex(aSignature, sizeof(aSignature)), Vector.Text("signature"));

	// the signed bytes themselves
	uint8_t aId[ID_SIZE];
	DeriveId(aPublicKey, aId);
	uint8_t aSigned[MAX_SIGNED_SIZE];
	const size_t Length = BuildSigned(aSigned, sizeof(aSigned), "203.0.113.7:8303", Challenge.m_aServerId, Challenge.m_aNonce, aId);
	EXPECT_EQ(ToHex(aSigned, Length), Vector.Text("signed_bytes"));

	// the bytes of the answer: the message id and the uuid are put in front by the message packer
	CPacker Packer;
	Packer.Reset();
	PackAnswer(&Packer, aPublicKey, aSignature);
	const std::vector<uint8_t> Valid = Hex(Str(Vector.Object("cases")->u.array.values[0], "wire"));
	ASSERT_EQ(Valid.size(), HEAD + Packer.Size());
	EXPECT_EQ(0, memcmp(Valid.data() + HEAD, Packer.Data(), Packer.Size()));
}

TEST(KogInstallProof, OnlyTheInputsOfTheValidCaseGiveTheSignatureOfTheVector)
{
	CVector Vector;
	const json_value *pCases = Vector.Object("cases");
	ASSERT_TRUE(pCases != nullptr);
	uint8_t aSeed[SEED_SIZE];
	TestSeed(aSeed);
	int Checked = 0;
	for(unsigned i = 0; i < pCases->u.array.length; i++)
	{
		const json_value *pCase = pCases->u.array.values[i];
		const std::string Name = Str(pCase, "name");
		const bool Binds = Name == "valid" || Name.rfind("replay", 0) == 0 || Name == "wrong server id" || Name == "wrong address";
		if(!Binds)
			continue;
		SCOPED_TRACE(Name);
		SChallenge Challenge;
		Copy(Challenge.m_aNonce, Str(pCase, "nonce"));
		str_copy(Challenge.m_aServerId, Str(pCase, "server_id").c_str());
		Challenge.m_TtlMs = 30000;
		uint8_t aPublicKey[KEY_SIZE];
		uint8_t aSignature[SIGNATURE_SIZE];
		ASSERT_TRUE(Sign(aSeed, Str(pCase, "addr").c_str(), Challenge, aPublicKey, aSignature));
		const std::vector<uint8_t> Wire = Hex(Str(pCase, "wire"));
		ASSERT_EQ(Wire.size(), HEAD + 1 + KEY_SIZE + SIGNATURE_SIZE);
		const bool Same = memcmp(Wire.data() + HEAD + 1 + KEY_SIZE, aSignature, SIGNATURE_SIZE) == 0;
		EXPECT_EQ(Same, Name == "valid");
		Checked++;
	}
	EXPECT_EQ(Checked, 4);
}

TEST(KogInstallProof, TheSignedBytesNeedAnAddressAndAServerId)
{
	const uint8_t aNonce[NONCE_SIZE] = {};
	const uint8_t aId[ID_SIZE] = {};
	uint8_t aOut[MAX_SIGNED_SIZE];
	EXPECT_EQ(BuildSigned(aOut, sizeof(aOut), "", "id", aNonce, aId), 0u);
	EXPECT_EQ(BuildSigned(aOut, sizeof(aOut), "1.2.3.4:5", "", aNonce, aId), 0u);
	EXPECT_EQ(BuildSigned(aOut, sizeof(aOut), "1.2.3.4:5", "id", aNonce, aId), 21u + 1 + 9 + 1 + 2 + NONCE_SIZE + ID_SIZE);
	EXPECT_EQ(BuildSigned(aOut, 10, "1.2.3.4:5", "id", aNonce, aId), 0u);
	const std::string Long(MAX_ADDRESS_SIZE + 1, 'a');
	EXPECT_EQ(BuildSigned(aOut, sizeof(aOut), Long.c_str(), "id", aNonce, aId), 0u);
	EXPECT_EQ(BuildSigned(aOut, sizeof(aOut), "1.2.3.4:5", Long.c_str(), aNonce, aId), 0u);
}

namespace {

void PackChallenge(CPacker &Packer, int Revision, const char *pServerId, int TtlMs)
{
	Packer.Reset();
	Packer.AddInt(Revision);
	const std::string Nonce(NONCE_SIZE, 'n');
	Packer.AddRaw(Nonce.data(), NONCE_SIZE);
	Packer.AddString(pServerId, MAX_SERVER_ID_SIZE + 1);
	Packer.AddInt(TtlMs);
}

bool Read(const CPacker &Packer, SChallenge *pChallenge)
{
	CUnpacker Unpacker;
	Unpacker.Reset(Packer.Data(), Packer.Size());
	return UnpackChallenge(&Unpacker, pChallenge);
}

} // namespace

TEST(KogInstallProof, MalformedChallengesAreNotUnderstood)
{
	SChallenge Challenge;
	CPacker Packer;
	PackChallenge(Packer, 1, "kog-ger-4", 30000);
	EXPECT_TRUE(Read(Packer, &Challenge));
	PackChallenge(Packer, 0, "kog-ger-4", 30000);
	EXPECT_FALSE(Read(Packer, &Challenge));
	PackChallenge(Packer, 2, "kog-ger-4", 30000);
	EXPECT_FALSE(Read(Packer, &Challenge)) << "another revision";
	PackChallenge(Packer, 1, "", 30000);
	EXPECT_FALSE(Read(Packer, &Challenge)) << "no server id";
	Packer.Reset();
	Packer.AddInt(1);
	EXPECT_FALSE(Read(Packer, &Challenge)) << "cut short";
	Packer.Reset();
	EXPECT_FALSE(Read(Packer, &Challenge)) << "empty";
}

TEST(KogInstallProof, TheDecisionNeedsEverythingAndOneAnswerPerConnection)
{
	SChallenge Challenge;
	Challenge.m_TtlMs = 30000;
	SDecision Decision{true, true, false, true};
	CJoin Join;
	EXPECT_EQ(Join.Decide(Decision, Challenge), EDecision::ANSWER);

	SDecision Off = Decision;
	Off.m_SwitchOn = false;
	EXPECT_EQ(Join.Decide(Off, Challenge), EDecision::SWITCH_OFF);
	SDecision Vanilla = Decision;
	Vanilla.m_ServerIsKog = false;
	EXPECT_EQ(Join.Decide(Vanilla, Challenge), EDecision::NOT_KOG);
	SDecision Sixup = Decision;
	Sixup.m_Sixup = true;
	EXPECT_EQ(Join.Decide(Sixup, Challenge), EDecision::SIXUP);
	SDecision NoCapability = Decision;
	NoCapability.m_CapabilityNegotiated = false;
	EXPECT_EQ(Join.Decide(NoCapability, Challenge), EDecision::NO_CAPABILITY);

	Challenge.m_TtlMs = MIN_TTL_MS - 1;
	EXPECT_EQ(Join.Decide(Decision, Challenge), EDecision::BAD_TTL);
	Challenge.m_TtlMs = MAX_TTL_MS + 1;
	EXPECT_EQ(Join.Decide(Decision, Challenge), EDecision::BAD_TTL);
	Challenge.m_TtlMs = 30000;

	Join.Commit();
	EXPECT_EQ(Join.Decide(Decision, Challenge), EDecision::ALREADY_ANSWERED);
	Join.Reset();
	EXPECT_EQ(Join.Decide(Decision, Challenge), EDecision::ANSWER);
}

namespace {

struct SScratch
{
	CTestInfo m_Info;
	char m_aPath[IO_MAX_PATH_LENGTH];
	SScratch()
	{
		m_Info.Filename(m_aPath, sizeof(m_aPath), ".key");
		(void)fs_remove(m_aPath);
	}
	~SScratch() { (void)fs_remove(m_aPath); }
};

} // namespace

TEST(KogInstallKey, IsMadeOnceAndReadBackTheSame)
{
	SScratch Scratch;
	EXPECT_FALSE(KogInstallKey::Exists(Scratch.m_aPath));
	uint8_t aFirst[KogInstallKey::SEED_SIZE];
	uint8_t aSecond[KogInstallKey::SEED_SIZE];
	ASSERT_EQ(KogInstallKey::LoadOrCreate(Scratch.m_aPath, aFirst), KogInstallKey::EResult::CREATED);
	EXPECT_TRUE(KogInstallKey::Exists(Scratch.m_aPath));
	ASSERT_EQ(KogInstallKey::LoadOrCreate(Scratch.m_aPath, aSecond), KogInstallKey::EResult::LOADED);
	EXPECT_EQ(0, memcmp(aFirst, aSecond, sizeof(aFirst)));
	uint8_t aZero[KogInstallKey::SEED_SIZE] = {};
	EXPECT_NE(0, memcmp(aFirst, aZero, sizeof(aFirst)));
}

TEST(KogInstallKey, ADamagedFileIsLeftAloneAndRemoveGivesANewKey)
{
	SScratch Scratch;
	uint8_t aSeed[KogInstallKey::SEED_SIZE];
	ASSERT_EQ(KogInstallKey::LoadOrCreate(Scratch.m_aPath, aSeed), KogInstallKey::EResult::CREATED);
	IOHANDLE File = io_open(Scratch.m_aPath, IOFLAG_WRITE);
	ASSERT_TRUE(File != nullptr);
	io_write(File, "not a key", 9);
	io_close(File);
	EXPECT_EQ(KogInstallKey::LoadOrCreate(Scratch.m_aPath, aSeed), KogInstallKey::EResult::FAILED);
	EXPECT_TRUE(KogInstallKey::Exists(Scratch.m_aPath)) << "not overwritten";
	ASSERT_TRUE(KogInstallKey::Remove(Scratch.m_aPath));
	EXPECT_FALSE(KogInstallKey::Exists(Scratch.m_aPath));
	EXPECT_EQ(KogInstallKey::LoadOrCreate(Scratch.m_aPath, aSeed), KogInstallKey::EResult::CREATED);
}

#if defined(CONF_FAMILY_UNIX)
#include <sys/stat.h>

TEST(KogInstallKey, TheFileIsForTheOwnerOnly)
{
	SScratch Scratch;
	uint8_t aSeed[KogInstallKey::SEED_SIZE];
	ASSERT_EQ(KogInstallKey::LoadOrCreate(Scratch.m_aPath, aSeed), KogInstallKey::EResult::CREATED);
	struct stat Info;
	ASSERT_EQ(stat(Scratch.m_aPath, &Info), 0);
	EXPECT_EQ(Info.st_mode & 0777, 0600u);
}
#endif
