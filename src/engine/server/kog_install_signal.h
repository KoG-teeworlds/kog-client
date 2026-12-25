#ifndef ENGINE_SERVER_KOG_INSTALL_SIGNAL_H
#define ENGINE_SERVER_KOG_INSTALL_SIGNAL_H

#include <base/str.h>

#include <engine/shared/kog_install_info.h>

#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

namespace KogInstallSignal
{
	// Closed set, matching the kinds of the signal event (tw.kog.signal.<kind>.v1).
	enum class EKind
	{
		INSTALL_ID,
		CLIENT_ENV,
	};

	constexpr int INSTALL_ID_QUALITY = 90;
	constexpr int CLIENT_ENV_QUALITY = 60;
	constexpr int INSTALL_ID_TTL_DAYS = 180;
	constexpr int CLIENT_ENV_TTL_DAYS = 90;

	// What a later PR hands to the bus. `m_Canonical` is what gets keyed-hashed (HMAC-SHA256, per-deployment
	// secret, 16 bytes, base64url) before it leaves this process; the raw string is never logged or sent.
	struct SSignal
	{
		EKind m_Kind;
		std::string m_Canonical;
		std::string m_Parts;
		int m_Quality;
		int m_TtlDays;
	};

	class ISink
	{
	public:
		virtual ~ISink() = default;
		virtual void OnSignal(int ClientId, const SSignal &Signal) = 0;
	};

	inline const char *OsName(KogInstallInfo::EOs Os)
	{
		static const char *const s_apNames[] = {"unknown", "windows", "macos", "linux", "android", "ios", "web", "bsd"};
		static_assert(std::size(s_apNames) == (size_t)KogInstallInfo::EOs::NUM);
		return s_apNames[(int)Os];
	}

	inline const char *CpuName(KogInstallInfo::ECpu Cpu)
	{
		static const char *const s_apNames[] = {"unknown", "x86_64", "x86", "arm64", "arm", "wasm", "other"};
		static_assert(std::size(s_apNames) == (size_t)KogInstallInfo::ECpu::NUM);
		return s_apNames[(int)Cpu];
	}

	inline const char *GpuName(KogInstallInfo::EGpu Gpu)
	{
		static const char *const s_apNames[] = {"unknown", "nvidia", "amd", "intel", "apple", "mobile", "software", "other"};
		static_assert(std::size(s_apNames) == (size_t)KogInstallInfo::EGpu::NUM);
		return s_apNames[(int)Gpu];
	}

	inline const char *ResolutionName(KogInstallInfo::EResolution Resolution)
	{
		static const char *const s_apNames[] = {"unknown", "720p", "1080p", "1440p", "2160p", "above"};
		static_assert(std::size(s_apNames) == (size_t)KogInstallInfo::EResolution::NUM);
		return s_apNames[(int)Resolution];
	}

	inline const char *UiScaleName(KogInstallInfo::EUiScale UiScale)
	{
		static const char *const s_apNames[] = {"unknown", "100", "150", "200", "above"};
		static_assert(std::size(s_apNames) == (size_t)KogInstallInfo::EUiScale::NUM);
		return s_apNames[(int)UiScale];
	}

	inline std::string InstallIdCanonical(const KogInstallInfo::SInstallId &Id)
	{
		char aHex[KogInstallInfo::ID_BYTES * 2 + 1];
		KogInstallInfo::IdToHex(Id, aHex);
		return std::string("install:v1:") + aHex;
	}

	inline std::string SettingsHex(const KogInstallInfo::SEnv &Env)
	{
		char aHex[KogInstallInfo::SETTINGS_HASH_BYTES * 2 + 1];
		for(size_t i = 0; i < KogInstallInfo::SETTINGS_HASH_BYTES; i++)
			str_format(aHex + i * 2, 3, "%02x", Env.m_aSettingsHash[i]);
		return aHex;
	}

	inline std::string EnvParts(const KogInstallInfo::SEnv &Env)
	{
		char aBuf[256];
		str_format(aBuf, sizeof(aBuf), "os=%s;cpu=%s;gpu=%s;res=%s;ui=%s;utc=%d;locale=%s;build=%s",
			OsName(Env.m_Os), CpuName(Env.m_Cpu), GpuName(Env.m_Gpu), ResolutionName(Env.m_Resolution), UiScaleName(Env.m_UiScale),
			Env.m_UtcOffsetHours, Env.m_aLocale, Env.m_aBuild);
		return aBuf;
	}

	inline std::string EnvCanonical(const KogInstallInfo::SEnv &Env)
	{
		return "env:v1:" + EnvParts(Env) + ";settings=" + SettingsHex(Env);
	}

	// A message that does not parse produces no signal and no state: a malformed or repeated message is dropped.
	inline std::vector<SSignal> ToSignals(const KogInstallInfo::SMessage &Message)
	{
		std::vector<SSignal> Signals;
		if((Message.m_Parts & KogInstallInfo::PART_INSTALL_ID) != 0)
			Signals.push_back({EKind::INSTALL_ID, InstallIdCanonical(Message.m_Id), "", INSTALL_ID_QUALITY, INSTALL_ID_TTL_DAYS});
		if((Message.m_Parts & KogInstallInfo::PART_CLIENT_ENV) != 0)
			Signals.push_back({EKind::CLIENT_ENV, EnvCanonical(Message.m_Env), EnvParts(Message.m_Env), CLIENT_ENV_QUALITY, CLIENT_ENV_TTL_DAYS});
		return Signals;
	}

	// One message per connection: call Forget when the client slot is freed.
	template<int MaxClients>
	class CReceiver
	{
		bool m_aSeen[MaxClients] = {};

	public:
		bool OnMessage(int ClientId, const uint8_t *pData, size_t Size, ISink *pSink)
		{
			if(ClientId < 0 || ClientId >= MaxClients || m_aSeen[ClientId])
				return false;
			KogInstallInfo::SMessage Message;
			if(!KogInstallInfo::Decode(pData, Size, &Message))
				return false;
			m_aSeen[ClientId] = true;
			for(const SSignal &Signal : ToSignals(Message))
				pSink->OnSignal(ClientId, Signal);
			return true;
		}

		void Forget(int ClientId)
		{
			if(ClientId >= 0 && ClientId < MaxClients)
				m_aSeen[ClientId] = false;
		}
	};
}

#endif
