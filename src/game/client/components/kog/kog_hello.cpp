#include "kog_hello.h"

#include <base/mem.h>
#include <base/str.h>

#include <engine/client.h>
#include <engine/message.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/shared/kog_login.h>
#include <engine/shared/packer.h>
#include <engine/shared/protocol.h>
#include <engine/shared/protocol_ex.h>
#include <engine/storage.h>

#include <game/client/gameclient.h>
#include <game/kog_version.h>
#include <game/version.h>

#include <algorithm>
#include <ctime>

using namespace KogInstallInfo;

void CKogHello::ConKogVersion(IConsole::IResult *pResult, void *pUserData)
{
	CKogHello *pThis = static_cast<CKogHello *>(pUserData);
	char aBuf[256];
	str_format(aBuf, sizeof(aBuf), "%s %s (based on TClient %s and DDNet %s)", KOG_CLIENT_NAME, KOG_CLIENT_VERSION, KOG_BASED_ON_TCLIENT, KOG_BASED_ON_DDNET);
	pThis->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "kog", aBuf);
}

void CKogHello::ConKogCaps(IConsole::IResult *pResult, void *pUserData)
{
	CKogHello *pThis = static_cast<CKogHello *>(pUserData);
	char aOffer[128];
	char aAgreed[128];
	KogHello::FormatMask(pThis->Offer(), aOffer, sizeof(aOffer));
	KogHello::FormatMask(pThis->m_Negotiated, aAgreed, sizeof(aAgreed));
	char aBuf[512];
	str_format(aBuf, sizeof(aBuf), "kog_hello=%d, this client offers: %s; hello %s on this connection; agreed with the server: %s", g_Config.m_KogHello, aOffer, pThis->m_Sent ? (pThis->m_Answered ? "sent and answered" : "sent, no answer") : "not sent", aAgreed);
	pThis->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "kog", aBuf);
}

void CKogHello::ConKogShareIdReset(IConsole::IResult *pResult, void *pUserData)
{
	CKogHello *pThis = static_cast<CKogHello *>(pUserData);
	pThis->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "kog",
		pThis->ResetShareId() ? "The install ID was replaced. Servers that knew the old one will see a new install." : "The install ID could not be replaced (the file could not be written).");
}

void CKogHello::ConKogShareInfoShow(IConsole::IResult *pResult, void *pUserData)
{
	CKogHello *pThis = static_cast<CKogHello *>(pUserData);
	IConsole *pConsole = pThis->Console();
	if(!pThis->m_HaveShareId)
	{
		pConsole->Print(IConsole::OUTPUT_LEVEL_STANDARD, "kog", "There is no install ID (the file could not be read or written).");
		return;
	}
	const SMessage Message = pThis->BuildInstallInfo();
	char aHex[ID_BYTES * 2 + 1];
	IdToHex(Message.m_Id, aHex);
	char aBuf[256];
	str_format(aBuf, sizeof(aBuf), "Sharing is %s. Servers that ask would get this install ID: %s", g_Config.m_KogShareInstallId ? "on" : "off", aHex);
	pConsole->Print(IConsole::OUTPUT_LEVEL_STANDARD, "kog", aBuf);
	str_format(aBuf, sizeof(aBuf), "and these buckets: os=%d cpu=%d gpu=%d resolution=%d ui_scale=%d utc_hours=%d locale=%s build=%s",
		(int)Message.m_Env.m_Os, (int)Message.m_Env.m_Cpu, (int)Message.m_Env.m_Gpu, (int)Message.m_Env.m_Resolution,
		(int)Message.m_Env.m_UiScale, Message.m_Env.m_UtcOffsetHours, Message.m_Env.m_aLocale, Message.m_Env.m_aBuild);
	pConsole->Print(IConsole::OUTPUT_LEVEL_STANDARD, "kog", aBuf);
}

void CKogHello::OnInit()
{
	m_HaveShareId = LoadOrCreateId(Storage(), &m_ShareId);
}

bool CKogHello::ResetShareId()
{
	SInstallId Fresh = m_ShareId;
	if(!ResetId(Storage(), &Fresh))
		return false;
	m_ShareId = Fresh;
	m_HaveShareId = true;
	m_InfoSent = false;
	return true;
}

SMessage CKogHello::BuildInstallInfo() const
{
	SMessage Message;
	Message.m_Parts = PARTS_ALL;
	Message.m_Id = m_ShareId;
	SEnv &Env = Message.m_Env;
	Env.m_Os = CurrentOs();
	Env.m_Cpu = CurrentCpu();
	Env.m_Gpu = GpuClass(Graphics()->GetVendorString(), Graphics()->GetRendererString());
	Env.m_Resolution = ResolutionBucket(Graphics()->ScreenWidth(), Graphics()->ScreenHeight());
	Env.m_UiScale = UiScaleBucket(Graphics()->ScreenHiDPIScale());
	Env.m_UtcOffsetHours = UtcOffsetBucket(LocalUtcOffsetSeconds(std::time(nullptr)));
	LocaleTag(g_Config.m_ClLanguagefile, Env.m_aLocale, sizeof(Env.m_aLocale));
	str_copy(Env.m_aBuild, KOG_CLIENT_VERSION);
	// The allow-list: only settings that say nothing about the person. Adding one changes the hash for everybody.
	const SSetting aSettings[] = {
		{"gfx_fullscreen", g_Config.m_GfxFullscreen},
		{"gfx_vsync", g_Config.m_GfxVsync},
		{"gfx_fsaa_samples", g_Config.m_GfxFsaaSamples},
		{"snd_enable", g_Config.m_SndEnable},
		{"cl_predict", g_Config.m_ClPredict},
		{"cl_antiping", g_Config.m_ClAntiPing},
	};
	SettingsHash(aSettings, std::size(aSettings), Env.m_aSettingsHash);
	return Message;
}

void CKogHello::OnShareAnswered(bool Share)
{
	g_Config.m_KogShareInstallId = Share ? 1 : 0;
	EvaluateInstallInfo();
}

void CKogHello::EvaluateInstallInfo()
{
	if(!m_HaveShareId || m_InfoSent || !Has(EKogCap::INSTALL_INFO))
		return;
	switch(DecideShare(true, true, g_Config.m_KogShareInstallId != 0, g_Config.m_KogShareAsked != 0))
	{
	case EShare::NONE:
		break;
	case EShare::ASK:
		// Ask once, in the menu, and only when the player is in the game; a dismissed question stays "off".
		if(Client()->State() == IClient::STATE_ONLINE)
		{
			g_Config.m_KogShareAsked = 1;
			GameClient()->m_Menus.KogAskShare();
		}
		break;
	case EShare::SEND:
		SendInstallInfo();
		break;
	}
}

void CKogHello::SendInstallInfo()
{
	uint8_t aPayload[CPacker::PACKER_BUFFER_SIZE];
	size_t Len = 0;
	if(!Encode(BuildInstallInfo(), aPayload, sizeof(aPayload), &Len))
		return;
	CMsgPacker Msg(NETMSG_KOG_INSTALL_INFO, true);
	Msg.AddRaw(aPayload, (int)Len);
	Client()->SendMsgActive(&Msg, MSGFLAG_VITAL);
	m_InfoSent = true;
}

void CKogHello::OnConsoleInit()
{
	Console()->Register("kog_version", "", CFGFLAG_CLIENT, ConKogVersion, this, "Print the version of this client and what it is based on");
	Console()->Register("kog_caps", "", CFGFLAG_CLIENT, ConKogCaps, this, "Print which KoG features this client offers and which ones the server agreed to");
	Console()->Register("kog_share_id_reset", "", CFGFLAG_CLIENT, ConKogShareIdReset, this, "Replace the random install ID; servers see a new install afterwards");
	Console()->Register("kog_share_info_show", "", CFGFLAG_CLIENT, ConKogShareInfoShow, this, "Print exactly what is shared with KoG servers when sharing is on");
}

void CKogHello::OnStateChange(int NewState, int OldState)
{
	if(NewState == IClient::STATE_OFFLINE || NewState == IClient::STATE_CONNECTING)
	{
		m_Offered = 0;
		m_Negotiated = 0;
		m_Sent = false;
		m_Answered = false;
		m_InfoSent = false;
		m_HaveKeyId = false;
		mem_zero(m_aKeyId, sizeof(m_aKeyId));
		mem_zero(m_aHelloHash, sizeof(m_aHelloHash));
	}
	else if(NewState == IClient::STATE_ONLINE)
	{
		EvaluateInstallInfo();
	}
}

uint32_t CKogHello::Offer() const
{
	uint32_t Offer = 0;
	if(g_Config.m_ClKogLogin && g_Config.m_ClKogAutoLogin && GameClient()->m_KogLogin.HasDeviceKey())
	{
		Offer |= KogHello::Bit(EKogCap::CLIENT_LOGIN);
		Offer |= KogHello::Bit(EKogCap::CLIENT_ATTEST);
	}
	Offer |= KogHello::Bit(EKogCap::NOTICES);
	// "can": the player is asked before anything is sent
	if(m_HaveShareId)
		Offer |= KogHello::Bit(EKogCap::INSTALL_INFO);
	if(g_Config.m_KogInstallProof)
		Offer |= KogHello::Bit(EKogCap::INSTALL_PROOF);
	if(g_Config.m_ClKogPuzzle)
		Offer |= KogHello::Bit(EKogCap::PUZZLE);
	if(KogHello::MayAnnounceKeyId(g_Config.m_ClKogClientPass != 0, GameClient()->m_KogClientPass.Holds(), GameClient()->m_KogLogin.KeyUsable()) && KogHello::Has(Offer, EKogCap::CLIENT_ATTEST))
		Offer |= KogHello::Bit(EKogCap::CLIENT_PASS);
	return Offer;
}

bool CKogHello::LoadKeyId()
{
	if(m_HaveKeyId)
		return true;
	uint8_t aSeed[KogLogin::SEED_SIZE];
	if(!GameClient()->m_KogLogin.LoadSeed(aSeed))
		return false;
	uint8_t aPublicKey[KogLogin::PUBLIC_KEY_SIZE];
	KogLogin::PublicKeyFromSeed(aSeed, aPublicKey);
	KogLogin::Wipe(aSeed, sizeof(aSeed));
	KogAttest::KeyId(aPublicKey, m_aKeyId);
	m_HaveKeyId = true;
	return true;
}

bool CKogHello::MakeHello(CAbstractPacker *pPacker)
{
	m_Offered = 0;
	m_Negotiated = 0;
	m_Sent = false;
	m_Answered = false;

	KogHello::SHelloDecision Decision;
	Decision.m_SwitchOn = g_Config.m_KogHello != 0;
	Decision.m_ServerIsKog = CKogLogin::ServerIsKog(ServerBrowser(), Client()->ServerAddress());
	Decision.m_MainConnection = true;
	Decision.m_Sixup = Client()->IsSixup();
	Decision.m_Offer = Offer();
	if(!KogHello::MaySendHello(Decision))
		return false;

	if(KogHello::Has(Decision.m_Offer, EKogCap::CLIENT_PASS) && !LoadKeyId())
		Decision.m_Offer &= ~KogHello::Bit(EKogCap::CLIENT_PASS);
	const bool Announce = KogHello::Has(Decision.m_Offer, EKogCap::CLIENT_PASS);
	KogHello::PackClientHello(pPacker, Decision.m_Offer, KOG_CLIENT_VERSION, KOG_CLIENT_CHANNEL, Announce ? &m_aKeyId : nullptr);
	m_Offered = Decision.m_Offer;
	m_Sent = true;
	KogAttest::HelloHash(pPacker->Data(), pPacker->Size(), m_aHelloHash);
	return true;
}

bool CKogHello::HelloHash(uint8_t (&aHash)[KogAttest::HASH_SIZE]) const
{
	if(!m_Sent)
		return false;
	mem_copy(aHash, m_aHelloHash, sizeof(aHash));
	return true;
}

void CKogHello::OnServerHello(CUnpacker *pUnpacker)
{
	if(!m_Sent || m_Answered)
		return;
	m_Answered = true;
	KogHello::SServerHello Hello;
	if(!KogHello::UnpackServerHello(pUnpacker, &Hello))
		return;
	m_Negotiated = KogHello::Agreed(m_Offered, Hello.m_Mask);
	EvaluateInstallInfo();
}
