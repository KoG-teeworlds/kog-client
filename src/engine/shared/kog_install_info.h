#ifndef ENGINE_SHARED_KOG_INSTALL_INFO_H
#define ENGINE_SHARED_KOG_INSTALL_INFO_H

#include <base/detect.h>

#include <cstddef>
#include <cstdint>

class IStorage;

namespace KogInstallInfo
{
	constexpr int REVISION = 1;
	constexpr size_t ID_BYTES = 16;
	constexpr size_t SETTINGS_HASH_BYTES = 16;
	constexpr size_t MAX_LOCALE = 16;
	constexpr size_t MAX_BUILD = 32;
	constexpr char ID_FILE[] = "kog_share_id";

	// Values are wire values: never renumber, only append.
	enum class EOs : int
	{
		UNKNOWN = 0,
		WINDOWS,
		MACOS,
		LINUX,
		ANDROID,
		IOS,
		WEB,
		BSD,
		NUM
	};

	enum class ECpu : int
	{
		UNKNOWN = 0,
		X86_64,
		X86,
		ARM64,
		ARM,
		WASM,
		OTHER,
		NUM
	};

	enum class EGpu : int
	{
		UNKNOWN = 0,
		NVIDIA,
		AMD,
		INTEL,
		APPLE,
		MOBILE,
		SOFTWARE,
		OTHER,
		NUM
	};

	enum class EResolution : int
	{
		UNKNOWN = 0,
		UP_TO_720P,
		UP_TO_1080P,
		UP_TO_1440P,
		UP_TO_2160P,
		ABOVE_2160P,
		NUM
	};

	enum class EUiScale : int
	{
		UNKNOWN = 0,
		P100,
		P150,
		P200,
		ABOVE_200,
		NUM
	};

	enum EPart : int
	{
		PART_INSTALL_ID = 1 << 0,
		PART_CLIENT_ENV = 1 << 1,
		PARTS_ALL = PART_INSTALL_ID | PART_CLIENT_ENV,
	};

	enum class EShare : int
	{
		NONE,
		ASK,
		SEND,
	};

	struct SInstallId
	{
		uint8_t m_aBytes[ID_BYTES] = {};
		bool operator==(const SInstallId &Other) const;
		bool IsNil() const;
	};

	struct SEnv
	{
		EOs m_Os = EOs::UNKNOWN;
		ECpu m_Cpu = ECpu::UNKNOWN;
		EGpu m_Gpu = EGpu::UNKNOWN;
		EResolution m_Resolution = EResolution::UNKNOWN;
		EUiScale m_UiScale = EUiScale::UNKNOWN;
		int m_UtcOffsetHours = 0;
		char m_aLocale[MAX_LOCALE] = "";
		char m_aBuild[MAX_BUILD] = "";
		uint8_t m_aSettingsHash[SETTINGS_HASH_BYTES] = {};
	};

	struct SMessage
	{
		int m_Parts = 0;
		SInstallId m_Id;
		SEnv m_Env;
	};

	struct SSetting
	{
		const char *m_pName;
		int m_Value;
	};

	// Identity
	void GenerateId(SInstallId *pId);
	void IdToHex(const SInstallId &Id, char (&aHex)[ID_BYTES * 2 + 1]);
	bool IdFromHex(const char *pHex, SInstallId *pId);
	bool LoadId(IStorage *pStorage, SInstallId *pId);
	bool SaveId(IStorage *pStorage, const SInstallId &Id);
	bool LoadOrCreateId(IStorage *pStorage, SInstallId *pId, bool *pCreated = nullptr);
	// A reset is always allowed: the install simply looks new to every server.
	bool ResetId(IStorage *pStorage, SInstallId *pId);

	// Buckets: each one reduces a value to a closed, coarse set.
	EOs CurrentOs();
	ECpu CurrentCpu();
	EGpu GpuClass(const char *pVendor, const char *pRenderer);
	EResolution ResolutionBucket(int Width, int Height);
	EUiScale UiScaleBucket(float HiDpiScale);
	// 0 if the system cannot convert the time
	int LocalUtcOffsetSeconds(int64_t Now);
	int UtcOffsetBucket(int OffsetSeconds);
	void LocaleTag(const char *pLanguageFile, char *pBuf, size_t BufSize);
	void SettingsHash(const SSetting *pSettings, size_t Num, uint8_t (&aHash)[SETTINGS_HASH_BYTES]);

	// Opt-in: asking happens once; a dismissed question stays "off".
	EShare DecideShare(bool HelloEnabled, bool ServerAdvertises, bool Shared, bool Asked);

	// Wire: the bytes after the message id and uuid of kog-install-info@kog.tw.
	bool Encode(const SMessage &Message, uint8_t *pOut, size_t OutSize, size_t *pLen);
	bool Decode(const uint8_t *pData, size_t Size, SMessage *pOut);
}

#endif
