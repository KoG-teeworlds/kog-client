#include "kog_ui_capture.h"

#if defined(KOG_UI_CAPTURE)

#include <base/io.h>
#include <base/log.h>
#include <base/str.h>
#include <base/types.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/kog_ui_capture.h>
#include <engine/storage.h>

#include <game/client/components/menus.h>
#include <game/client/gameclient.h>

#include <cstdlib>
#include <iterator>

namespace
{
	enum class EScreen
	{
		START,
		BROWSER,
		DEMOS,
		SETTINGS,
		QUIT_POPUP,
	};

	// What a scene proves besides being drawn without a crash
	enum class ECheck
	{
		NONE,
		SECRET_SHOWN, // control: with streamer mode off the secret is on the screen, so the tap works
		SECRET_HIDDEN, // streamer mode on: the secret must not reach the text renderer
	};

	struct SScene
	{
		const char *m_pName;
		EScreen m_Screen;
		int m_SettingsPage;
		bool m_Streamer;
		ECheck m_Check;
		int m_Network = (int)KogNetwork::EKind::CONNECTED; // the state of the KoG network shown (a fake transport)
	};

	constexpr const char *SECRET = "KOGSECRET";

	// Settings pages: 0 language, 1 general, 2 player, 3 tee, 4 appearance, 5 controls, 6 graphics, 7 sound, 8 DDNet (the KoG account), 9 assets, 10 KoG client
	constexpr SScene SCENES[] = {
		{"start", EScreen::START, 0, false, ECheck::NONE},
		{"browser", EScreen::BROWSER, 0, false, ECheck::NONE},
		{"demos", EScreen::DEMOS, 0, false, ECheck::NONE},
		{"settings-general", EScreen::SETTINGS, 1, false, ECheck::NONE},
		{"settings-player", EScreen::SETTINGS, 2, false, ECheck::NONE},
		{"settings-controls", EScreen::SETTINGS, 5, false, ECheck::NONE},
		{"settings-graphics", EScreen::SETTINGS, 6, false, ECheck::NONE},
		{"settings-sound", EScreen::SETTINGS, 7, false, ECheck::NONE},
		{"settings-account", EScreen::SETTINGS, 8, false, ECheck::SECRET_SHOWN},
		{"settings-account-streamer", EScreen::SETTINGS, 8, true, ECheck::SECRET_HIDDEN},
		{"settings-kog", EScreen::SETTINGS, 10, false, ECheck::NONE},
		{"settings-about", EScreen::SETTINGS, 13, false, ECheck::NONE}, // credits: the version, its base and the copy button
		{"quit", EScreen::QUIT_POPUP, 0, false, ECheck::NONE},
		{"network-connecting", EScreen::START, 0, false, ECheck::NONE, (int)KogNetwork::EKind::CONNECTING},
		{"network-degraded", EScreen::START, 0, false, ECheck::NONE, (int)KogNetwork::EKind::DEGRADED},
		{"network-reconnecting", EScreen::START, 0, false, ECheck::NONE, (int)KogNetwork::EKind::RECONNECTING},
		{"network-offline", EScreen::START, 0, false, ECheck::NONE, (int)KogNetwork::EKind::OFFLINE},
		{"network-paused", EScreen::START, 0, false, ECheck::NONE, (int)KogNetwork::EKind::PAUSED},
	};
	constexpr int WAIT_FRAMES = 12; // the menu has laid out and the transitions are over (reduced motion is on)
	constexpr int SETTLE_FRAMES = 6; // the picture is written by a job of the engine
	constexpr int FINISH_FRAMES = 90;
}

void CKogUiCapture::OnInit()
{
	const char *pPrefix = std::getenv("KOG_UI_CAPTURE_PREFIX");
	if(pPrefix == nullptr || pPrefix[0] == '\0')
		return;
	str_copy(m_aPrefix, pPrefix);
	m_Active = true;
	Storage()->CreateFolder("ui-capture", IStorage::TYPE_SAVE);
	g_Config.m_ClKogReduceMotion = 1;
	g_Config.m_ClKogLogin = 1;
	str_copy(g_Config.m_ClKogAccountName, "KOGSECRET-account");
	str_copy(g_Config.m_ClKogDeviceName, "KOGSECRET-device");
	str_copy(KogUiCapture::Tap().m_aNeedle, SECRET);
}

void CKogUiCapture::Note(const char *pWhat, const char *pScene, bool Ok)
{
	char aLine[160];
	str_format(aLine, sizeof(aLine), "%s %s: %s\n", pWhat, pScene, Ok ? "ok" : "FAILED");
	str_append(m_aReport, aLine, sizeof(m_aReport));
	if(!Ok)
		m_Failures++;
}

void CKogUiCapture::ReportSamples(const char *pScene)
{
	const KogUiCapture::STap &Tap = KogUiCapture::Tap();
	char aLine[160];
	str_format(aLine, sizeof(aLine), "%s: %d texts laid out, the last ones:", pScene, Tap.m_Count);
	str_append(m_aReport, aLine, sizeof(m_aReport));
	const int First = Tap.m_Count > KogUiCapture::STap::NUM_SAMPLES ? Tap.m_Count - KogUiCapture::STap::NUM_SAMPLES : 0;
	for(int i = First; i < Tap.m_Count; i++)
	{
		str_append(m_aReport, " [", sizeof(m_aReport));
		str_append(m_aReport, Tap.m_aaSamples[i % KogUiCapture::STap::NUM_SAMPLES], sizeof(m_aReport));
		str_append(m_aReport, "]", sizeof(m_aReport));
	}
	str_append(m_aReport, "\n", sizeof(m_aReport));
}

void CKogUiCapture::WriteReport()
{
	char aPath[IO_MAX_PATH_LENGTH];
	str_format(aPath, sizeof(aPath), "ui-capture/%s-report.txt", m_aPrefix);
	IOHANDLE File = Storage()->OpenFile(aPath, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return;
	io_write(File, m_aReport, str_length(m_aReport));
	io_close(File);
}

void CKogUiCapture::OnRender()
{
	if(!m_Active)
		return;

	if(m_Scene >= (int)std::size(SCENES))
	{
		if(m_Phase != EPhase::FINISH)
		{
			m_Phase = EPhase::FINISH;
			m_Frames = 0;
			WriteReport();
			log_info("kog_ui_capture", "%d scenes, %d failures", (int)std::size(SCENES), m_Failures);
		}
		if(++m_Frames >= FINISH_FRAMES)
			Client()->Quit();
		return;
	}

	const SScene &Scene = SCENES[m_Scene];
	CMenus &Menus = GameClient()->m_Menus;
	switch(m_Phase)
	{
	case EPhase::APPLY:
		g_Config.m_ClShowWelcome = 0;
		GameClient()->m_KogNetwork.Freeze((KogNetwork::EKind)Scene.m_Network);
		Menus.m_Popup = CMenus::POPUP_NONE; // the language and welcome popups of a first launch cover every scene
		g_Config.m_ClKogStreamerMode = Scene.m_Streamer ? 1 : 0;
		g_Config.m_ClKogLogin = 1;
		g_Config.m_UiSettingsPage = Scene.m_SettingsPage;
		switch(Scene.m_Screen)
		{
		case EScreen::START: Menus.SetShowStart(true); break;
		case EScreen::BROWSER:
			Menus.SetShowStart(false);
			Menus.SetMenuPage(CMenus::PAGE_INTERNET);
			break;
		case EScreen::DEMOS:
			Menus.SetShowStart(false);
			Menus.SetMenuPage(CMenus::PAGE_DEMOS);
			break;
		case EScreen::SETTINGS:
			Menus.SetShowStart(false);
			Menus.SetMenuPage(CMenus::PAGE_SETTINGS);
			break;
		case EScreen::QUIT_POPUP:
			Menus.SetShowStart(true);
			Menus.ShowQuitPopup();
			break;
		}
		KogUiCapture::Tap().m_Seen = false;
		KogUiCapture::Tap().m_Count = 0;
		m_Frames = 0;
		m_Phase = EPhase::WAIT;
		break;
	case EPhase::WAIT:
		if(++m_Frames >= WAIT_FRAMES)
			m_Phase = EPhase::SHOT;
		break;
	case EPhase::SHOT:
	{
		char aName[IO_MAX_PATH_LENGTH];
		str_format(aName, sizeof(aName), "ui-capture/%s-%s.png", m_aPrefix, Scene.m_pName);
		Graphics()->TakeCustomScreenshot(aName);
		if(Scene.m_Check != ECheck::NONE)
			ReportSamples(Scene.m_pName);
		if(Scene.m_Check == ECheck::SECRET_SHOWN)
			Note("control, the secret is on the screen with streamer mode off:", Scene.m_pName, KogUiCapture::Tap().m_Seen);
		else if(Scene.m_Check == ECheck::SECRET_HIDDEN)
			Note("streamer mode, no secret reaches the text renderer:", Scene.m_pName, !KogUiCapture::Tap().m_Seen);
		m_Frames = 0;
		m_Phase = EPhase::SETTLE;
		break;
	}
	case EPhase::SETTLE:
		if(++m_Frames >= SETTLE_FRAMES)
		{
			m_Scene++;
			m_Phase = EPhase::APPLY;
		}
		break;
	case EPhase::FINISH:
		break;
	}
}

#endif
