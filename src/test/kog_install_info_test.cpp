#include "test.h"

#include <base/hash.h>
#include <base/io.h>
#include <base/str.h>

#include <engine/server/kog_install_signal.h>
#include <engine/shared/kog_hello.h>
#include <engine/shared/kog_install_info.h>
#include <engine/storage.h>

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace KogInstallInfo;

// Vectors of fixtures/kog-install-info.json of the protocol repository
static const char HEX_BOTH[] = "0103000102030405060708090a0b0c0d0e0f0301010201026765726d616e00302e312e300050bd5d42d69d9d25e11db2102e0e9d39";
static const char HEX_ID_ONLY[] = "0101000102030405060708090a0b0c0d0e0f";
static const char HEX_ENV_ONLY[] = "0102020304030344656e00302e322e302d63616e6172792e35370050bd5d42d69d9d25e11db2102e0e9d39";
static const char HEX_ID_BYTES[] = "000102030405060708090a0b0c0d0e0f";

static std::vector<uint8_t> FromHex(const char *pHex)
{
	std::vector<uint8_t> Bytes(str_length(pHex) / 2);
	if(Bytes.empty())
		return Bytes;
	EXPECT_EQ(str_hex_decode(Bytes.data(), (int)Bytes.size(), pHex), 0);
	return Bytes;
}

static std::string ToHex(const uint8_t *pData, size_t Size)
{
	std::string Result;
	for(size_t i = 0; i < Size; i++)
	{
		char aByte[3];
		str_format(aByte, sizeof(aByte), "%02x", pData[i]);
		Result += aByte;
	}
	return Result;
}

static SMessage VectorMessage(bool WithId, bool WithEnv)
{
	SMessage Message;
	if(WithId)
	{
		Message.m_Parts |= PART_INSTALL_ID;
		EXPECT_TRUE(IdFromHex(HEX_ID_BYTES, &Message.m_Id));
	}
	if(WithEnv)
	{
		Message.m_Parts |= PART_CLIENT_ENV;
		SEnv &Env = Message.m_Env;
		Env.m_Os = EOs::LINUX;
		Env.m_Cpu = ECpu::X86_64;
		Env.m_Gpu = EGpu::NVIDIA;
		Env.m_Resolution = EResolution::UP_TO_1080P;
		Env.m_UiScale = EUiScale::P100;
		Env.m_UtcOffsetHours = 2;
		str_copy(Env.m_aLocale, "german");
		str_copy(Env.m_aBuild, "0.1.0");
		const SSetting aSettings[] = {{"gfx_fullscreen", 0}, {"gfx_vsync", 1}};
		SettingsHash(aSettings, std::size(aSettings), Env.m_aSettingsHash);
	}
	return Message;
}

TEST(KogInstallInfo, GenerateIsRandomAndNeverNil)
{
	SInstallId A, B;
	GenerateId(&A);
	GenerateId(&B);
	EXPECT_FALSE(A.IsNil());
	EXPECT_FALSE(B.IsNil());
	EXPECT_FALSE(A == B);
}

TEST(KogInstallInfo, HexRoundTrip)
{
	SInstallId Id;
	GenerateId(&Id);
	char aHex[ID_BYTES * 2 + 1];
	IdToHex(Id, aHex);
	EXPECT_EQ(str_length(aHex), 32);
	SInstallId Parsed;
	ASSERT_TRUE(IdFromHex(aHex, &Parsed));
	EXPECT_TRUE(Id == Parsed);
}

TEST(KogInstallInfo, HexRejectsBadInput)
{
	SInstallId Id;
	EXPECT_FALSE(IdFromHex(nullptr, &Id));
	EXPECT_FALSE(IdFromHex("", &Id));
	EXPECT_FALSE(IdFromHex("000102030405060708090a0b0c0d0e", &Id));
	EXPECT_FALSE(IdFromHex("000102030405060708090a0b0c0d0e0f00", &Id));
	EXPECT_FALSE(IdFromHex("000102030405060708090a0b0c0d0e0g", &Id));
	EXPECT_FALSE(IdFromHex("00000000000000000000000000000000", &Id));
	EXPECT_TRUE(Id.IsNil());
}

TEST(KogInstallInfo, PersistenceCreateThenLoad)
{
	CTestInfo Info;
	Info.m_DeleteTestStorageFilesOnSuccess = true;
	std::unique_ptr<IStorage> pStorage = Info.CreateTestStorage();
	ASSERT_NE(pStorage, nullptr);

	SInstallId First;
	bool Created = false;
	ASSERT_TRUE(LoadOrCreateId(pStorage.get(), &First, &Created));
	EXPECT_TRUE(Created);
	EXPECT_FALSE(First.IsNil());

	SInstallId Second;
	ASSERT_TRUE(LoadOrCreateId(pStorage.get(), &Second, &Created));
	EXPECT_FALSE(Created);
	EXPECT_TRUE(First == Second);
	EXPECT_FALSE(pStorage->FileExists("kog_share_id.tmp", IStorage::TYPE_SAVE));
}

TEST(KogInstallInfo, DamagedFileIsReplaced)
{
	CTestInfo Info;
	Info.m_DeleteTestStorageFilesOnSuccess = true;
	std::unique_ptr<IStorage> pStorage = Info.CreateTestStorage();
	ASSERT_NE(pStorage, nullptr);

	IOHANDLE File = pStorage->OpenFile(ID_FILE, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	ASSERT_TRUE(File);
	io_write(File, "not an id", 9);
	io_close(File);

	SInstallId Id;
	EXPECT_FALSE(LoadId(pStorage.get(), &Id));
	bool Created = false;
	ASSERT_TRUE(LoadOrCreateId(pStorage.get(), &Id, &Created));
	EXPECT_TRUE(Created);
	SInstallId Loaded;
	ASSERT_TRUE(LoadId(pStorage.get(), &Loaded));
	EXPECT_TRUE(Id == Loaded);
}

TEST(KogInstallInfo, ResetReplacesAndPersists)
{
	CTestInfo Info;
	Info.m_DeleteTestStorageFilesOnSuccess = true;
	std::unique_ptr<IStorage> pStorage = Info.CreateTestStorage();
	ASSERT_NE(pStorage, nullptr);

	SInstallId Id;
	ASSERT_TRUE(LoadOrCreateId(pStorage.get(), &Id));
	const SInstallId Old = Id;
	ASSERT_TRUE(ResetId(pStorage.get(), &Id));
	EXPECT_FALSE(Id == Old);
	SInstallId Loaded;
	ASSERT_TRUE(LoadId(pStorage.get(), &Loaded));
	EXPECT_TRUE(Loaded == Id);
}

TEST(KogInstallInfo, GpuClass)
{
	EXPECT_EQ(GpuClass("NVIDIA Corporation", "NVIDIA GeForce RTX 3060/PCIe/SSE2"), EGpu::NVIDIA);
	EXPECT_EQ(GpuClass("ATI Technologies Inc.", "AMD Radeon RX 6700 XT"), EGpu::AMD);
	EXPECT_EQ(GpuClass("Intel", "Mesa Intel(R) UHD Graphics 620"), EGpu::INTEL);
	EXPECT_EQ(GpuClass("Apple", "Apple M2"), EGpu::APPLE);
	EXPECT_EQ(GpuClass("Qualcomm", "Adreno (TM) 650"), EGpu::MOBILE);
	EXPECT_EQ(GpuClass("Mesa", "llvmpipe (LLVM 15.0.7, 256 bits)"), EGpu::SOFTWARE);
	EXPECT_EQ(GpuClass("Microsoft Corporation", "GDI Generic"), EGpu::OTHER);
	EXPECT_EQ(GpuClass("", ""), EGpu::UNKNOWN);
	EXPECT_EQ(GpuClass(nullptr, nullptr), EGpu::UNKNOWN);
}

TEST(KogInstallInfo, ResolutionBucket)
{
	EXPECT_EQ(ResolutionBucket(0, 0), EResolution::UNKNOWN);
	EXPECT_EQ(ResolutionBucket(-5, 100), EResolution::UNKNOWN);
	EXPECT_EQ(ResolutionBucket(1280, 720), EResolution::UP_TO_720P);
	EXPECT_EQ(ResolutionBucket(1366, 768), EResolution::UP_TO_1080P);
	EXPECT_EQ(ResolutionBucket(1920, 1080), EResolution::UP_TO_1080P);
	EXPECT_EQ(ResolutionBucket(2560, 1440), EResolution::UP_TO_1440P);
	EXPECT_EQ(ResolutionBucket(3840, 2160), EResolution::UP_TO_2160P);
	EXPECT_EQ(ResolutionBucket(5120, 2880), EResolution::ABOVE_2160P);
}

TEST(KogInstallInfo, UiScaleBucket)
{
	EXPECT_EQ(UiScaleBucket(0.0f), EUiScale::UNKNOWN);
	EXPECT_EQ(UiScaleBucket(-1.0f), EUiScale::UNKNOWN);
	EXPECT_EQ(UiScaleBucket(1.0f), EUiScale::P100);
	EXPECT_EQ(UiScaleBucket(1.5f), EUiScale::P150);
	EXPECT_EQ(UiScaleBucket(2.0f), EUiScale::P200);
	EXPECT_EQ(UiScaleBucket(3.0f), EUiScale::ABOVE_200);
}

TEST(KogInstallInfo, LocalUtcOffsetSeconds)
{
	const int Offset = LocalUtcOffsetSeconds(0);
	EXPECT_GE(Offset, -12 * 3600);
	EXPECT_LE(Offset, 14 * 3600);
	// a time the system cannot convert is no offset, not a crash
	EXPECT_EQ(LocalUtcOffsetSeconds(INT64_MAX), 0);
	EXPECT_EQ(LocalUtcOffsetSeconds(INT64_MIN), 0);
}

TEST(KogInstallInfo, UtcOffsetBucket)
{
	EXPECT_EQ(UtcOffsetBucket(0), 0);
	EXPECT_EQ(UtcOffsetBucket(3600), 1);
	EXPECT_EQ(UtcOffsetBucket(5400), 2); // 1:30 rounds away from zero
	EXPECT_EQ(UtcOffsetBucket(19800), 6); // 5:30
	EXPECT_EQ(UtcOffsetBucket(-18000), -5);
	EXPECT_EQ(UtcOffsetBucket(-5400), -2);
	EXPECT_EQ(UtcOffsetBucket(100000), 14);
	EXPECT_EQ(UtcOffsetBucket(-100000), -12);
}

TEST(KogInstallInfo, LocaleTag)
{
	char aBuf[MAX_LOCALE];
	LocaleTag("languages/German.txt", aBuf, sizeof(aBuf));
	EXPECT_STREQ(aBuf, "german");
	LocaleTag("C:\\Users\\someone\\zh-CN.json", aBuf, sizeof(aBuf));
	EXPECT_STREQ(aBuf, "zh-cn");
	LocaleTag("", aBuf, sizeof(aBuf));
	EXPECT_STREQ(aBuf, "");
	LocaleTag("a_very_long_language_name_that_does_not_fit.txt", aBuf, sizeof(aBuf));
	EXPECT_EQ(str_length(aBuf), (int)MAX_LOCALE - 1);
	LocaleTag("../../etc/pass wd 123", aBuf, sizeof(aBuf));
	EXPECT_STREQ(aBuf, "passwd");
}

TEST(KogInstallInfo, CurrentOsAndCpuAreKnownValues)
{
	EXPECT_LT((int)CurrentOs(), (int)EOs::NUM);
	EXPECT_LT((int)CurrentCpu(), (int)ECpu::NUM);
}

TEST(KogInstallInfo, SettingsHash)
{
	const SSetting aA[] = {{"gfx_fullscreen", 0}, {"gfx_vsync", 1}};
	const SSetting aB[] = {{"gfx_fullscreen", 1}, {"gfx_vsync", 1}};
	uint8_t aHashA[SETTINGS_HASH_BYTES], aHashA2[SETTINGS_HASH_BYTES], aHashB[SETTINGS_HASH_BYTES];
	SettingsHash(aA, std::size(aA), aHashA);
	SettingsHash(aA, std::size(aA), aHashA2);
	SettingsHash(aB, std::size(aB), aHashB);
	EXPECT_EQ(ToHex(aHashA, sizeof(aHashA)), ToHex(aHashA2, sizeof(aHashA2)));
	EXPECT_NE(ToHex(aHashA, sizeof(aHashA)), ToHex(aHashB, sizeof(aHashB)));
	EXPECT_EQ(ToHex(aHashA, sizeof(aHashA)), "50bd5d42d69d9d25e11db2102e0e9d39");
}

TEST(KogInstallInfo, OptInLogic)
{
	// kog_hello off or server without the feature: nothing happens, whatever the player chose
	EXPECT_EQ(DecideShare(false, true, true, true), EShare::NONE);
	EXPECT_EQ(DecideShare(true, false, true, true), EShare::NONE);
	EXPECT_EQ(DecideShare(true, false, false, false), EShare::NONE);
	// first connect to a KoG server: ask once
	EXPECT_EQ(DecideShare(true, true, false, false), EShare::ASK);
	// asked and dismissed or declined: off, never asked again
	EXPECT_EQ(DecideShare(true, true, false, true), EShare::NONE);
	// opted in
	EXPECT_EQ(DecideShare(true, true, true, true), EShare::SEND);
	EXPECT_EQ(DecideShare(true, true, true, false), EShare::SEND);
}

TEST(KogInstallInfo, EncodeMatchesVectors)
{
	uint8_t aOut[256];
	size_t Len = 0;
	ASSERT_TRUE(Encode(VectorMessage(true, true), aOut, sizeof(aOut), &Len));
	EXPECT_EQ(ToHex(aOut, Len), HEX_BOTH);
	ASSERT_TRUE(Encode(VectorMessage(true, false), aOut, sizeof(aOut), &Len));
	EXPECT_EQ(ToHex(aOut, Len), HEX_ID_ONLY);

	SMessage EnvOnly = VectorMessage(false, true);
	EnvOnly.m_Env.m_Os = EOs::MACOS;
	EnvOnly.m_Env.m_Cpu = ECpu::ARM64;
	EnvOnly.m_Env.m_Gpu = EGpu::APPLE;
	EnvOnly.m_Env.m_Resolution = EResolution::UP_TO_1440P;
	EnvOnly.m_Env.m_UiScale = EUiScale::P200;
	EnvOnly.m_Env.m_UtcOffsetHours = -5;
	str_copy(EnvOnly.m_Env.m_aLocale, "en");
	str_copy(EnvOnly.m_Env.m_aBuild, "0.2.0-canary.57");
	ASSERT_TRUE(Encode(EnvOnly, aOut, sizeof(aOut), &Len));
	EXPECT_EQ(ToHex(aOut, Len), HEX_ENV_ONLY);
}

TEST(KogInstallInfo, EncodeRefusesBadParts)
{
	uint8_t aOut[256];
	size_t Len = 0;
	SMessage Message = VectorMessage(true, true);
	Message.m_Parts = 0;
	EXPECT_FALSE(Encode(Message, aOut, sizeof(aOut), &Len));
	Message.m_Parts = 8;
	EXPECT_FALSE(Encode(Message, aOut, sizeof(aOut), &Len));
	EXPECT_FALSE(Encode(VectorMessage(true, true), aOut, 10, &Len));
}

TEST(KogInstallInfo, DecodeRoundTrip)
{
	for(const char *pHex : {HEX_BOTH, HEX_ID_ONLY, HEX_ENV_ONLY})
	{
		const std::vector<uint8_t> Bytes = FromHex(pHex);
		SMessage Message;
		ASSERT_TRUE(Decode(Bytes.data(), Bytes.size(), &Message)) << pHex;
		uint8_t aOut[256];
		size_t Len = 0;
		ASSERT_TRUE(Encode(Message, aOut, sizeof(aOut), &Len));
		EXPECT_EQ(ToHex(aOut, Len), pHex);
	}
	const std::vector<uint8_t> Bytes = FromHex(HEX_BOTH);
	SMessage Message;
	ASSERT_TRUE(Decode(Bytes.data(), Bytes.size(), &Message));
	EXPECT_EQ(Message.m_Env.m_Gpu, EGpu::NVIDIA);
	EXPECT_EQ(Message.m_Env.m_UtcOffsetHours, 2);
	EXPECT_STREQ(Message.m_Env.m_aLocale, "german");
	EXPECT_STREQ(Message.m_Env.m_aBuild, "0.1.0");
}

TEST(KogInstallInfo, DecodeRejectsBadMessages)
{
	const char *apRejected[] = {
		"0203000102030405060708090a0b0c0d0e0f0301010201026765726d616e00302e312e300050bd5d42d69d9d25e11db2102e0e9d39", // unknown revision
		"0100", // no parts
		"0107000102030405060708090a0b0c0d0e0f0301010201026765726d616e00302e312e300050bd5d42d69d9d25e11db2102e0e9d39", // unknown part bit
		"010100000000000000000000000000000000", // nil id
		"01020301a3010201026765726d616e00302e312e300050bd5d42d69d9d25e11db2102e0e9d39", // gpu out of range
		"01020301010201146765726d616e00302e312e300050bd5d42d69d9d25e11db2102e0e9d39", // offset out of range
		"010203010102010264653100302e312e300050bd5d42d69d9d25e11db2102e0e9d39", // locale with a digit
		"0103000102030405060708090a0b0c0d0e0f0301010201026765726d616e00302e312e300050bd5d42d69d9d25e11db2102e", // truncated
		"01", // only the revision
		"",
	};
	for(const char *pHex : apRejected)
	{
		const std::vector<uint8_t> Bytes = FromHex(pHex);
		SMessage Message;
		EXPECT_FALSE(Decode(Bytes.data(), Bytes.size(), &Message)) << pHex;
	}
}

namespace
{
	class CCollectSink : public KogInstallSignal::ISink
	{
	public:
		std::vector<std::pair<int, KogInstallSignal::SSignal>> m_Signals;
		void OnSignal(int ClientId, const KogInstallSignal::SSignal &Signal) override { m_Signals.emplace_back(ClientId, Signal); }
	};
}

TEST(KogInstallSignal, SignalsFromMessage)
{
	CCollectSink Sink;
	KogInstallSignal::CReceiver<64> Receiver;
	const std::vector<uint8_t> Bytes = FromHex(HEX_BOTH);
	ASSERT_TRUE(Receiver.OnMessage(3, Bytes.data(), Bytes.size(), &Sink));
	ASSERT_EQ(Sink.m_Signals.size(), 2u);
	EXPECT_EQ(Sink.m_Signals[0].first, 3);
	EXPECT_EQ(Sink.m_Signals[0].second.m_Kind, KogInstallSignal::EKind::INSTALL_ID);
	EXPECT_EQ(Sink.m_Signals[0].second.m_Canonical, std::string("install:v1:") + HEX_ID_BYTES);
	EXPECT_EQ(Sink.m_Signals[0].second.m_TtlDays, KogInstallSignal::INSTALL_ID_TTL_DAYS);
	EXPECT_EQ(Sink.m_Signals[1].second.m_Kind, KogInstallSignal::EKind::CLIENT_ENV);
	EXPECT_EQ(Sink.m_Signals[1].second.m_Canonical,
		"env:v1:os=linux;cpu=x86_64;gpu=nvidia;res=1080p;ui=100;utc=2;locale=german;build=0.1.0;settings=50bd5d42d69d9d25e11db2102e0e9d39");
	EXPECT_EQ(Sink.m_Signals[1].second.m_Parts, "os=linux;cpu=x86_64;gpu=nvidia;res=1080p;ui=100;utc=2;locale=german;build=0.1.0");
	EXPECT_LT(Sink.m_Signals[1].second.m_Quality, Sink.m_Signals[0].second.m_Quality);
}

TEST(KogInstallSignal, OneMessagePerConnectionAndMalformedDropped)
{
	CCollectSink Sink;
	KogInstallSignal::CReceiver<64> Receiver;
	const std::vector<uint8_t> Good = FromHex(HEX_ID_ONLY);
	const std::vector<uint8_t> Bad = FromHex("0100");

	EXPECT_FALSE(Receiver.OnMessage(1, Bad.data(), Bad.size(), &Sink));
	EXPECT_TRUE(Sink.m_Signals.empty());
	EXPECT_TRUE(Receiver.OnMessage(1, Good.data(), Good.size(), &Sink));
	EXPECT_FALSE(Receiver.OnMessage(1, Good.data(), Good.size(), &Sink));
	EXPECT_EQ(Sink.m_Signals.size(), 1u);
	Receiver.Forget(1);
	EXPECT_TRUE(Receiver.OnMessage(1, Good.data(), Good.size(), &Sink));
	EXPECT_FALSE(Receiver.OnMessage(-1, Good.data(), Good.size(), &Sink));
	EXPECT_FALSE(Receiver.OnMessage(64, Good.data(), Good.size(), &Sink));
}

TEST(KogInstallInfo, CapabilityIdIsNine)
{
	EXPECT_EQ(KogHello::WireId(EKogCap::INSTALL_INFO), 9);
	EXPECT_STREQ(KogHello::Label(EKogCap::INSTALL_INFO), "install_info");
}
