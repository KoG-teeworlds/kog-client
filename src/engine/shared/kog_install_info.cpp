#include "kog_install_info.h"

#include <base/hash.h>
#include <base/io.h>
#include <base/mem.h>
#include <base/secure.h>
#include <base/str.h>

#include <engine/shared/packer.h>
#include <engine/storage.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <iterator>

namespace KogInstallInfo
{
	constexpr int MIN_UTC_HOURS = -12;
	constexpr int MAX_UTC_HOURS = 14;
	constexpr char ID_TEMP_FILE[] = "kog_share_id.tmp";

	bool SInstallId::operator==(const SInstallId &Other) const
	{
		return mem_comp(m_aBytes, Other.m_aBytes, sizeof(m_aBytes)) == 0;
	}

	bool SInstallId::IsNil() const
	{
		return std::all_of(std::begin(m_aBytes), std::end(m_aBytes), [](uint8_t Byte) { return Byte == 0; });
	}

	void GenerateId(SInstallId *pId)
	{
		do
		{
			secure_random_fill(pId->m_aBytes, sizeof(pId->m_aBytes));
		} while(pId->IsNil());
	}

	void IdToHex(const SInstallId &Id, char (&aHex)[ID_BYTES * 2 + 1])
	{
		static const char s_aDigits[] = "0123456789abcdef";
		for(size_t i = 0; i < ID_BYTES; i++)
		{
			aHex[i * 2] = s_aDigits[Id.m_aBytes[i] >> 4];
			aHex[i * 2 + 1] = s_aDigits[Id.m_aBytes[i] & 15];
		}
		aHex[ID_BYTES * 2] = '\0';
	}

	bool IdFromHex(const char *pHex, SInstallId *pId)
	{
		if(pHex == nullptr || str_length(pHex) != (int)(ID_BYTES * 2))
			return false;
		SInstallId Parsed;
		if(str_hex_decode(Parsed.m_aBytes, sizeof(Parsed.m_aBytes), pHex) != 0 || Parsed.IsNil())
			return false;
		*pId = Parsed;
		return true;
	}

	bool LoadId(IStorage *pStorage, SInstallId *pId)
	{
		char *pText = pStorage->ReadFileStr(ID_FILE, IStorage::TYPE_SAVE);
		if(pText == nullptr)
			return false;
		char *pEnd = pText + str_length(pText);
		while(pEnd > pText && (pEnd[-1] == '\n' || pEnd[-1] == '\r' || pEnd[-1] == ' '))
			*--pEnd = '\0';
		const bool Valid = IdFromHex(pText, pId);
		free(pText);
		return Valid;
	}

	bool SaveId(IStorage *pStorage, const SInstallId &Id)
	{
		char aHex[ID_BYTES * 2 + 1];
		IdToHex(Id, aHex);
		IOHANDLE File = pStorage->OpenFile(ID_TEMP_FILE, IOFLAG_WRITE, IStorage::TYPE_SAVE);
		if(!File)
			return false;
		const bool Written = io_write(File, aHex, ID_BYTES * 2) == ID_BYTES * 2 && io_write_newline(File);
		const bool Synced = io_sync(File) == 0;
		const bool Closed = io_close(File) == 0;
		if(!Written || !Synced || !Closed)
		{
			pStorage->RemoveFile(ID_TEMP_FILE, IStorage::TYPE_SAVE);
			return false;
		}
		return pStorage->RenameFile(ID_TEMP_FILE, ID_FILE, IStorage::TYPE_SAVE);
	}

	bool LoadOrCreateId(IStorage *pStorage, SInstallId *pId, bool *pCreated)
	{
		if(pCreated != nullptr)
			*pCreated = false;
		if(LoadId(pStorage, pId))
			return true;
		SInstallId Fresh;
		GenerateId(&Fresh);
		if(!SaveId(pStorage, Fresh))
			return false;
		*pId = Fresh;
		if(pCreated != nullptr)
			*pCreated = true;
		return true;
	}

	bool ResetId(IStorage *pStorage, SInstallId *pId)
	{
		SInstallId Fresh;
		do
		{
			GenerateId(&Fresh);
		} while(Fresh == *pId);
		if(!SaveId(pStorage, Fresh))
			return false;
		*pId = Fresh;
		return true;
	}

	EOs CurrentOs()
	{
#if defined(CONF_PLATFORM_ANDROID)
		return EOs::ANDROID;
#elif defined(CONF_PLATFORM_IOS)
		return EOs::IOS;
#elif defined(CONF_PLATFORM_MACOS)
		return EOs::MACOS;
#elif defined(CONF_PLATFORM_EMSCRIPTEN)
		return EOs::WEB;
#elif defined(CONF_FAMILY_WINDOWS)
		return EOs::WINDOWS;
#elif defined(CONF_PLATFORM_LINUX)
		return EOs::LINUX;
#elif defined(CONF_PLATFORM_FREEBSD) || defined(CONF_PLATFORM_NETBSD) || defined(CONF_PLATFORM_OPENBSD)
		return EOs::BSD;
#else
		return EOs::UNKNOWN;
#endif
	}

	ECpu CurrentCpu()
	{
#if defined(CONF_ARCH_AMD64)
		return ECpu::X86_64;
#elif defined(CONF_ARCH_IA32)
		return ECpu::X86;
#elif defined(CONF_ARCH_ARM64)
		return ECpu::ARM64;
#elif defined(CONF_ARCH_ARM)
		return ECpu::ARM;
#elif defined(CONF_ARCH_WASM)
		return ECpu::WASM;
#else
		return ECpu::OTHER;
#endif
	}

	static bool ContainsAny(const char *pText, std::initializer_list<const char *> Needles)
	{
		return pText != nullptr && std::any_of(Needles.begin(), Needles.end(), [pText](const char *pNeedle) { return str_find_nocase(pText, pNeedle) != nullptr; });
	}

	EGpu GpuClass(const char *pVendor, const char *pRenderer)
	{
		const bool HasVendor = pVendor != nullptr && pVendor[0] != '\0';
		const bool HasRenderer = pRenderer != nullptr && pRenderer[0] != '\0';
		if(!HasVendor && !HasRenderer)
			return EGpu::UNKNOWN;
		// Software rasterizers first: their vendor string is the host's ("Mesa", "Microsoft").
		if(ContainsAny(pRenderer, {"llvmpipe", "softpipe", "swiftshader", "software rasterizer", "basic render"}))
			return EGpu::SOFTWARE;
		if(ContainsAny(pVendor, {"nvidia"}) || ContainsAny(pRenderer, {"nvidia", "geforce"}))
			return EGpu::NVIDIA;
		if(ContainsAny(pVendor, {"amd", "ati technologies", "advanced micro"}) || ContainsAny(pRenderer, {"radeon", "amd "}))
			return EGpu::AMD;
		if(ContainsAny(pVendor, {"intel"}) || ContainsAny(pRenderer, {"intel"}))
			return EGpu::INTEL;
		if(ContainsAny(pVendor, {"apple"}) || ContainsAny(pRenderer, {"apple"}))
			return EGpu::APPLE;
		if(ContainsAny(pVendor, {"qualcomm", "arm", "imagination", "broadcom"}) || ContainsAny(pRenderer, {"adreno", "mali", "powervr", "videocore"}))
			return EGpu::MOBILE;
		return EGpu::OTHER;
	}

	EResolution ResolutionBucket(int Width, int Height)
	{
		if(Width <= 0 || Height <= 0)
			return EResolution::UNKNOWN;
		const int64_t Pixels = (int64_t)Width * Height;
		if(Pixels <= 1000000)
			return EResolution::UP_TO_720P;
		if(Pixels <= 2200000)
			return EResolution::UP_TO_1080P;
		if(Pixels <= 4000000)
			return EResolution::UP_TO_1440P;
		if(Pixels <= 8900000)
			return EResolution::UP_TO_2160P;
		return EResolution::ABOVE_2160P;
	}

	EUiScale UiScaleBucket(float HiDpiScale)
	{
		if(!(HiDpiScale > 0.0f))
			return EUiScale::UNKNOWN;
		if(HiDpiScale <= 1.25f)
			return EUiScale::P100;
		if(HiDpiScale <= 1.75f)
			return EUiScale::P150;
		if(HiDpiScale <= 2.25f)
			return EUiScale::P200;
		return EUiScale::ABOVE_200;
	}

	int LocalUtcOffsetSeconds(int64_t Now)
	{
		const time_t Time = static_cast<time_t>(Now);
		if(static_cast<int64_t>(Time) != Now)
			return 0;
		tm Local;
		tm Utc;
#if defined(CONF_FAMILY_WINDOWS)
		if(localtime_s(&Local, &Time) != 0 || gmtime_s(&Utc, &Time) != 0)
			return 0;
#else
		if(localtime_r(&Time, &Local) == nullptr || gmtime_r(&Time, &Utc) == nullptr)
			return 0;
#endif
		Utc.tm_isdst = Local.tm_isdst;
		const time_t LocalSeconds = mktime(&Local);
		const time_t UtcSeconds = mktime(&Utc);
		if(LocalSeconds == static_cast<time_t>(-1) || UtcSeconds == static_cast<time_t>(-1))
			return 0;
		return static_cast<int>(difftime(LocalSeconds, UtcSeconds));
	}

	int UtcOffsetBucket(int OffsetSeconds)
	{
		// Round half away from zero to whole hours, then clamp to the real range of time zones.
		const int Hours = (OffsetSeconds >= 0 ? OffsetSeconds + 1800 : OffsetSeconds - 1800) / 3600;
		return std::clamp(Hours, MIN_UTC_HOURS, MAX_UTC_HOURS);
	}

	void LocaleTag(const char *pLanguageFile, char *pBuf, size_t BufSize)
	{
		pBuf[0] = '\0';
		if(pLanguageFile == nullptr || BufSize == 0)
			return;
		const char *pName = pLanguageFile;
		for(const char *p = pLanguageFile; *p != '\0'; p++)
		{
			if(*p == '/' || *p == '\\')
				pName = p + 1;
		}
		size_t Len = 0;
		for(const char *p = pName; *p != '\0' && *p != '.' && Len + 1 < BufSize && Len + 1 < MAX_LOCALE; p++)
		{
			const char c = *p;
			if(c >= 'A' && c <= 'Z')
				pBuf[Len++] = c - 'A' + 'a';
			else if((c >= 'a' && c <= 'z') || c == '-' || c == '_')
				pBuf[Len++] = c;
		}
		pBuf[Len] = '\0';
	}

	void SettingsHash(const SSetting *pSettings, size_t Num, uint8_t (&aHash)[SETTINGS_HASH_BYTES])
	{
		// The order of the allow-list is part of the hash: the list is versioned with the revision.
		char aCanonical[1024];
		aCanonical[0] = '\0';
		for(size_t i = 0; i < Num; i++)
		{
			char aLine[96];
			str_format(aLine, sizeof(aLine), "%s=%d\n", pSettings[i].m_pName, pSettings[i].m_Value);
			str_append(aCanonical, aLine);
		}
		const SHA256_DIGEST Digest = sha256(aCanonical, str_length(aCanonical));
		mem_copy(aHash, Digest.data, SETTINGS_HASH_BYTES);
	}

	EShare DecideShare(bool HelloEnabled, bool ServerAdvertises, bool Shared, bool Asked)
	{
		if(!HelloEnabled || !ServerAdvertises)
			return EShare::NONE;
		if(Shared)
			return EShare::SEND;
		return Asked ? EShare::NONE : EShare::ASK;
	}

	bool Encode(const SMessage &Message, uint8_t *pOut, size_t OutSize, size_t *pLen)
	{
		if((Message.m_Parts & ~PARTS_ALL) != 0 || Message.m_Parts == 0)
			return false;
		CPacker Packer;
		Packer.Reset();
		Packer.AddInt(REVISION);
		Packer.AddInt(Message.m_Parts);
		if((Message.m_Parts & PART_INSTALL_ID) != 0)
			Packer.AddRaw(Message.m_Id.m_aBytes, ID_BYTES);
		if((Message.m_Parts & PART_CLIENT_ENV) != 0)
		{
			const SEnv &Env = Message.m_Env;
			Packer.AddInt((int)Env.m_Os);
			Packer.AddInt((int)Env.m_Cpu);
			Packer.AddInt((int)Env.m_Gpu);
			Packer.AddInt((int)Env.m_Resolution);
			Packer.AddInt((int)Env.m_UiScale);
			Packer.AddInt(Env.m_UtcOffsetHours);
			Packer.AddString(Env.m_aLocale, MAX_LOCALE, false);
			Packer.AddString(Env.m_aBuild, MAX_BUILD, false);
			Packer.AddRaw(Env.m_aSettingsHash, SETTINGS_HASH_BYTES);
		}
		if(Packer.Error() || (size_t)Packer.Size() > OutSize)
			return false;
		mem_copy(pOut, Packer.Data(), Packer.Size());
		*pLen = Packer.Size();
		return true;
	}

	static bool AllChars(const char *pText, bool (*pfnAllowed)(char))
	{
		for(; *pText != '\0'; pText++)
		{
			if(!pfnAllowed(*pText))
				return false;
		}
		return true;
	}

	static bool IsLocaleChar(char c)
	{
		return (c >= 'a' && c <= 'z') || c == '-' || c == '_';
	}

	static bool IsBuildChar(char c)
	{
		return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '+' || c == '_';
	}

	template<typename T>
	static bool InRange(int Value, T Num)
	{
		return Value >= 0 && Value < (int)Num;
	}

	bool Decode(const uint8_t *pData, size_t Size, SMessage *pOut)
	{
		CUnpacker Unpacker;
		Unpacker.Reset(pData, (int)Size);
		SMessage Message;
		if(Unpacker.GetInt() != REVISION)
			return false;
		Message.m_Parts = Unpacker.GetInt();
		if(Unpacker.Error() || Message.m_Parts == 0 || (Message.m_Parts & ~PARTS_ALL) != 0)
			return false;
		if((Message.m_Parts & PART_INSTALL_ID) != 0)
		{
			const unsigned char *pId = Unpacker.GetRaw(ID_BYTES);
			if(pId == nullptr)
				return false;
			mem_copy(Message.m_Id.m_aBytes, pId, ID_BYTES);
			if(Message.m_Id.IsNil())
				return false;
		}
		if((Message.m_Parts & PART_CLIENT_ENV) != 0)
		{
			SEnv &Env = Message.m_Env;
			const int Os = Unpacker.GetInt();
			const int Cpu = Unpacker.GetInt();
			const int Gpu = Unpacker.GetInt();
			const int Resolution = Unpacker.GetInt();
			const int UiScale = Unpacker.GetInt();
			const int Utc = Unpacker.GetInt();
			const char *pLocale = Unpacker.GetString(CUnpacker::SANITIZE_CC);
			const char *pBuild = Unpacker.GetString(CUnpacker::SANITIZE_CC);
			const unsigned char *pHash = Unpacker.GetRaw(SETTINGS_HASH_BYTES);
			if(Unpacker.Error() || pHash == nullptr)
				return false;
			if(!InRange(Os, EOs::NUM) || !InRange(Cpu, ECpu::NUM) || !InRange(Gpu, EGpu::NUM) || !InRange(Resolution, EResolution::NUM) || !InRange(UiScale, EUiScale::NUM))
				return false;
			if(Utc < MIN_UTC_HOURS || Utc > MAX_UTC_HOURS)
				return false;
			if(str_length(pLocale) >= (int)MAX_LOCALE || str_length(pBuild) >= (int)MAX_BUILD)
				return false;
			if(!AllChars(pLocale, IsLocaleChar) || !AllChars(pBuild, IsBuildChar))
				return false;
			Env.m_Os = (EOs)Os;
			Env.m_Cpu = (ECpu)Cpu;
			Env.m_Gpu = (EGpu)Gpu;
			Env.m_Resolution = (EResolution)Resolution;
			Env.m_UiScale = (EUiScale)UiScale;
			Env.m_UtcOffsetHours = Utc;
			str_copy(Env.m_aLocale, pLocale);
			str_copy(Env.m_aBuild, pBuild);
			mem_copy(Env.m_aSettingsHash, pHash, SETTINGS_HASH_BYTES);
		}
		if(Unpacker.Error())
			return false;
		*pOut = Message;
		return true;
	}
}
