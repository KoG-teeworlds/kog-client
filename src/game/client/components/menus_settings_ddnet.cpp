/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "menus.h"

#include <base/dbg.h>
#include <base/fs.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/kog_keyfile.h>
#include <engine/shared/kog_login.h>
#include <engine/shared/kog_streamer.h>
#include <engine/shared/kog_update.h>
#include <engine/storage.h>
#include <engine/textrender.h>
#include <engine/updater.h>

#include <game/client/components/background.h>
#include <game/client/components/mapimages.h>
#include <game/client/components/tooltips.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/client/ui_scrollregion.h>
#include <game/kog_version.h>
#include <game/localization.h>

#include <algorithm>

// One line of 12 unit text that gets smaller only down to 10, then ends in "..." and shows the whole text as a tooltip
void CMenus::DoKogFittedLine(const void *pTipId, const CUIRect &Rect, const char *pText)
{
	SLabelProperties Props;
	Props.m_MaxWidth = Rect.w;
	Props.m_EllipsisAtEnd = true;
	Props.m_MinimumFontSize = 10.0f;
	if(Ui()->DoLabel(&Rect, pText, 12.0f, TEXTALIGN_ML, Props).m_Truncated)
		GameClient()->m_Tooltips.DoToolTip(pTipId, &Rect, pText, Rect.w);
}

void CMenus::RenderKogDevices(CUIRect View)
{
	CKogLogin &Login = GameClient()->m_KogLogin;
	CUIRect Text, Manage;
	View.VSplitRight(200.0f, &Text, &Manage);
	Text.VSplitRight(10.0f, &Text, nullptr);

	char aBuf[256];
	bool Problem = false;
	if(KogStreamer::On())
		str_copy(aBuf, Localize("Streamer mode is on: the key and the devices are hidden."));
	else if(Login.KeyLocked())
		str_copy(aBuf, Localize("Install key: locked. Unlock it to use it on KoG servers."));
	else if(Login.KeyDamaged())
		str_copy(aBuf, Localize("Install key: the key file cannot be read."));
	else if(!Login.HasDeviceKey())
		str_copy(aBuf, Localize("Install key: none. Logging in registers one for this device."));
	else if(Login.JoinState() == CKogLogin::EJoinState::REFUSED)
	{
		str_format(aBuf, sizeof(aBuf), "%s %s %s", Localize("Install key"), Login.Fingerprint(), Localize("was not accepted by this server. It may have been removed or revoked: see your devices."));
		Problem = true;
	}
	else
	{
		CKogAttest &Attest = GameClient()->m_KogAttest;
		const char *pServer = Localize("not asked on this server");
		if(Attest.HadChallenge() && Attest.LastDecision() == KogAttest::EDecision::ANSWER)
			pServer = Localize("answered on this server");
		str_format(aBuf, sizeof(aBuf), "%s %s: %s.", Localize("Install key"), Login.Fingerprint(), pServer);
	}
	if(Problem)
		TextRender()->TextColor(1.0f, 0.4f, 0.4f, 1.0f);
	static char s_DevicesTipId;
	DoKogFittedLine(&s_DevicesTipId, Text, aBuf);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);

	static CButtonContainer s_ButtonDevices;
	if(DoButton_Menu(&s_ButtonDevices, Localize("Your devices on kog.tw"), 0, &Manage))
	{
		char aUrl[300];
		if(Login.AccountPageUrl(aUrl, sizeof(aUrl)))
			Client()->ViewLink(aUrl);
	}
}

void CMenus::RenderKogAccount(CUIRect View)
{
	CKogLogin &Login = GameClient()->m_KogLogin;
	CUIRect Title, Status, Controls, Devices, Options, Button;
	View.HSplitTop(20.0f, &Title, &View);
	View.HSplitTop(20.0f, &Status, &View);
	View.HSplitTop(20.0f, &Controls, &Options);
	Options.HSplitTop(22.0f, &Devices, &Options);
	Ui()->DoLabel(&Title, Localize("KoG account"), 16.0f, TEXTALIGN_ML);

	if(!g_Config.m_ClKogLogin)
	{
		Ui()->DoLabel(&Status, Localize("Log in with KoG is switched off (cl_kog_login 0). The /login code still works."), 12.0f, TEXTALIGN_ML);
		return;
	}

	char aBuf[256];
	const bool Hide = KogStreamer::On();
	if(Login.Message()[0] != '\0' && (Login.Busy() || Login.MessageIsError() || Login.Step() == CKogLogin::EStep::DONE))
	{
		str_copy(aBuf, Hide && Login.Step() == CKogLogin::EStep::DONE ? Localize("Logged in.") : Login.Message());
		if(Login.MessageIsError())
			TextRender()->TextColor(1.0f, 0.4f, 0.4f, 1.0f);
	}
	else if(Login.KeyLocked())
		str_copy(aBuf, Localize("Not logged in: the device key is locked. Enter the passphrase."));
	else if(Login.KeyDamaged())
		str_copy(aBuf, Localize("Not logged in: the device key file cannot be read. Log out on this device to remove it."));
	else if(Login.JoinState() == CKogLogin::EJoinState::LOGGED_IN && Hide)
		str_copy(aBuf, Localize("Logged in on this server."));
	else if(Login.JoinState() == CKogLogin::EJoinState::LOGGED_IN)
		str_format(aBuf, sizeof(aBuf), "%s %s.", Localize("Logged in on this server as"), Login.JoinAccountName());
	else if(Login.JoinState() == CKogLogin::EJoinState::REFUSED)
	{
		str_copy(aBuf, Localize("This server did not accept the login of this device."));
		TextRender()->TextColor(1.0f, 0.4f, 0.4f, 1.0f);
	}
	else if(Login.HasDeviceKey() && !Hide && g_Config.m_ClKogAccountName[0] != '\0')
		str_format(aBuf, sizeof(aBuf), "%s %s.", Localize("Logged in as"), g_Config.m_ClKogAccountName);
	else if(Login.HasDeviceKey())
		str_copy(aBuf, Localize("Logged in."));
	else
		str_copy(aBuf, Localize("Not logged in."));
	if(GameClient()->m_KogTrust.LastVerdict() == CKogTrust::EVerdict::OK && Login.JoinState() != CKogLogin::EJoinState::NONE)
	{
		str_append(aBuf, " ", sizeof(aBuf));
		str_append(aBuf, Localize("(KoG certificate of the server: valid)"), sizeof(aBuf));
	}
	static char s_StatusTipId;
	DoKogFittedLine(&s_StatusTipId, Status, aBuf);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);

	CUIRect LoginButton, LogoutButton, CancelButton, NameLabel, NameBox;
	Controls.VSplitLeft(180.0f, &LoginButton, &Controls);
	Controls.VSplitLeft(10.0f, nullptr, &Controls);
	Controls.VSplitLeft(180.0f, &LogoutButton, &Controls);
	Controls.VSplitLeft(10.0f, nullptr, &CancelButton);
	CancelButton.VSplitLeft(100.0f, &CancelButton, nullptr);

	static CButtonContainer s_ButtonLogin;
	if(DoButton_Menu(&s_ButtonLogin, Localize("Log in with KoG"), 0, &LoginButton) && !Login.Busy())
		Login.StartLogin();
	static CButtonContainer s_ButtonLogout;
	if(DoButton_Menu(&s_ButtonLogout, Localize("Log out on this device"), 0, &LogoutButton) && !Login.Busy())
		Login.StartLogout();
	if(Login.Busy())
	{
		static CButtonContainer s_ButtonCancel;
		if(DoButton_Menu(&s_ButtonCancel, Localize("Cancel"), 0, &CancelButton))
			Login.Cancel();
	}

	RenderKogDevices(Devices);

	Options.HSplitTop(2.0f, nullptr, &Options);
	Options.HSplitTop(20.0f, &Button, &Options);
	Button.VSplitMid(&Button, &NameLabel, 10.0f);
	if(DoButton_CheckBox(&g_Config.m_ClKogAutoLogin, Localize("Log in automatically on KoG servers"), g_Config.m_ClKogAutoLogin, &Button))
		g_Config.m_ClKogAutoLogin ^= 1;
	NameLabel.VSplitLeft(110.0f, &NameLabel, &NameBox);
	if(!Hide)
	{
		Ui()->DoLabel(&NameLabel, Localize("Device name:"), 12.0f, TEXTALIGN_ML);
		static CLineInput s_DeviceName(g_Config.m_ClKogDeviceName, sizeof(g_Config.m_ClKogDeviceName));
		char aDefault[161];
		KogLogin::DefaultDeviceName(aDefault, sizeof(aDefault));
		s_DeviceName.SetEmptyText(aDefault);
		Ui()->DoEditBox(&s_DeviceName, &NameBox, 12.0f);
	}
	Options.HSplitTop(2.0f, nullptr, &Options);
	Options.HSplitTop(20.0f, &Button, &Options);
	if(DoButton_CheckBox(&g_Config.m_ClKogStreamerMode, Localize("Streamer mode (hide passwords, keys and names)"), Hide, &Button))
	{
		g_Config.m_ClKogStreamerMode = Hide ? 0 : 1;
		g_Config.m_ClStreamerMode = 0; // the DDNet setting does a part of the same, it must not keep the mode on
	}

	Options.HSplitTop(8.0f, nullptr, &Options);
	RenderKogPrivacy(&Options);

	if(!Login.HasDeviceKey())
		return;
	// The passphrase is typed here and nowhere else, so it does not end up in the config, the console history or a log
	static CLineInputBuffered<KogKeyFile::MAX_PASSPHRASE + 1> s_Current, s_New;
	s_Current.SetHidden(true);
	s_New.SetHidden(true);
	const auto ClearInput = [](CLineInputBuffered<KogKeyFile::MAX_PASSPHRASE + 1> &Input) {
		KogLogin::Wipe(const_cast<char *>(Input.GetString()), KogKeyFile::MAX_PASSPHRASE + 1);
		Input.Clear();
	};

	CUIRect Row, Label, Box, Action, Action2;
	Options.HSplitTop(2.0f, nullptr, &Options);
	Options.HSplitTop(20.0f, &Row, &Options);
	Row.VSplitLeft(110.0f, &Label, &Row);
	Row.VSplitLeft(250.0f, &Box, &Row);
	Row.VSplitLeft(10.0f, nullptr, &Row);
	Row.VSplitLeft(150.0f, &Action, &Row);
	Row.VSplitLeft(10.0f, nullptr, &Action2);
	Ui()->DoLabel(&Label, Login.KeyHasPassphrase() ? Localize("Passphrase:") : Localize("New passphrase:"), 12.0f, TEXTALIGN_ML);
	CLineInputBuffered<KogKeyFile::MAX_PASSPHRASE + 1> &Main = Login.KeyHasPassphrase() ? s_Current : s_New;
	Ui()->DoEditBox(&Main, &Box, 12.0f);
	if(Login.KeyLocked())
	{
		static CButtonContainer s_ButtonUnlock;
		if(DoButton_Menu(&s_ButtonUnlock, Localize("Unlock"), 0, &Action) && !Login.Busy())
		{
			Login.Unlock(s_Current.GetString());
			ClearInput(s_Current);
		}
	}
	else if(!Login.KeyHasPassphrase())
	{
		static CButtonContainer s_ButtonLock;
		if(DoButton_Menu(&s_ButtonLock, Localize("Lock the key"), 0, &Action))
		{
			Login.SetPassphrase(s_New.GetString(), nullptr);
			ClearInput(s_New);
		}
	}
	else
	{
		static CButtonContainer s_ButtonRemove;
		if(DoButton_Menu(&s_ButtonRemove, Localize("Remove passphrase"), 0, &Action))
		{
			Login.RemovePassphrase(s_Current.GetString());
			ClearInput(s_Current);
		}
		Options.HSplitTop(2.0f, nullptr, &Options);
		Options.HSplitTop(20.0f, &Row, &Options);
		Row.VSplitLeft(110.0f, &Label, &Row);
		Row.VSplitLeft(250.0f, &Box, &Row);
		Row.VSplitLeft(10.0f, nullptr, &Row);
		Row.VSplitLeft(150.0f, &Action, nullptr);
		Ui()->DoLabel(&Label, Localize("New passphrase:"), 12.0f, TEXTALIGN_ML);
		Ui()->DoEditBox(&s_New, &Box, 12.0f);
		static CButtonContainer s_ButtonChange;
		if(DoButton_Menu(&s_ButtonChange, Localize("Change passphrase"), 0, &Action))
		{
			Login.SetPassphrase(s_New.GetString(), s_Current.GetString());
			ClearInput(s_Current);
			ClearInput(s_New);
		}
	}
}

#if defined(CONF_AUTOUPDATE)
static const char *CheckResultText(KogUpdate::ECheckResult Result)
{
	switch(Result)
	{
	case KogUpdate::ECheckResult::NOT_CONFIGURED: return Localize("updates are not set up in this build");
	case KogUpdate::ECheckResult::NOT_FULLY_SIGNED: return Localize("update info is not fully signed");
	case KogUpdate::ECheckResult::BAD_SIGNATURE: return Localize("update info has a bad signature");
	case KogUpdate::ECheckResult::BAD_MANIFEST: return Localize("update info is damaged");
	case KogUpdate::ECheckResult::MANIFEST_EXPIRED: return Localize("update info has expired, check your clock");
	case KogUpdate::ECheckResult::MANIFEST_NOT_YET_VALID: return Localize("update info is from the future, check your clock");
	case KogUpdate::ECheckResult::MANIFEST_ROLLBACK: return Localize("update info is older than one already seen");
	case KogUpdate::ECheckResult::MANIFEST_WRONG_CHANNEL: return Localize("update info is for another channel");
	case KogUpdate::ECheckResult::MANIFEST_BAD_VERSION: return Localize("the versions could not be compared");
	case KogUpdate::ECheckResult::UP_TO_DATE: return Localize("up to date");
	case KogUpdate::ECheckResult::UPDATE_AVAILABLE: return Localize("update available");
	case KogUpdate::ECheckResult::OTHER_CHANNEL: return Localize("a version of another channel is available");
	case KogUpdate::ECheckResult::NO_CONNECTION: return Localize("no connection");
	case KogUpdate::ECheckResult::INSTALLED: return Localize("installed, restart to use it");
	default: return Localize("unknown");
	}
}
#endif

void CMenus::RenderSettingsDDNet(CUIRect MainView)
{
	CUIRect Button, Left, Right, LeftLeft, Label;

#if defined(CONF_AUTOUPDATE)
	CUIRect UpdaterRect;
	MainView.HSplitBottom(62.0f, &MainView, &UpdaterRect);
	MainView.HSplitBottom(5.0f, &MainView, nullptr);
#endif

	CUIRect AccountRect;
	MainView.HSplitBottom(148.0f, &MainView, &AccountRect);
	MainView.HSplitBottom(5.0f, &MainView, nullptr);

	// demo
	CUIRect Demo;
	MainView.HSplitTop(110.0f, &Demo, &MainView);
	Demo.HSplitTop(30.0f, &Label, &Demo);
	Ui()->DoLabel(&Label, Localize("Demo"), 20.0f, TEXTALIGN_ML);
	Label.VSplitMid(nullptr, &Label, 20.0f);
	Ui()->DoLabel(&Label, Localize("Ghost"), 20.0f, TEXTALIGN_ML);

	Demo.HSplitTop(5.0f, nullptr, &Demo);
	Demo.VSplitMid(&Left, &Right, 20.0f);

	Left.HSplitTop(20.0f, &Button, &Left);
	if(DoButton_CheckBox(&g_Config.m_ClAutoRaceRecord, Localize("Save the best demo of each race"), g_Config.m_ClAutoRaceRecord, &Button))
	{
		g_Config.m_ClAutoRaceRecord ^= 1;
	}

	Left.HSplitTop(20.0f, &Button, &Left);
	if(DoButton_CheckBox(&g_Config.m_ClReplays, Localize("Enable replays"), g_Config.m_ClReplays, &Button))
	{
		g_Config.m_ClReplays ^= 1;
		if(Client()->State() == IClient::STATE_ONLINE)
		{
			Client()->DemoRecorder_UpdateReplayRecorder();
		}
	}

	Left.HSplitTop(20.0f, &Button, &Left);
	if(g_Config.m_ClReplays)
		Ui()->DoScrollbarOption(&g_Config.m_ClReplayLength, &g_Config.m_ClReplayLength, &Button, Localize("Default length"), 10, 600, &CUi::ms_LinearScrollbarScale, CUi::SCROLLBAR_OPTION_NOCLAMPVALUE);

	Right.HSplitTop(20.0f, &Button, &Right);
	if(DoButton_CheckBox(&g_Config.m_ClRaceGhost, Localize("Enable ghost"), g_Config.m_ClRaceGhost, &Button))
	{
		g_Config.m_ClRaceGhost ^= 1;
	}
	GameClient()->m_Tooltips.DoToolTip(&g_Config.m_ClRaceGhost, &Button, Localize("When you cross the start line, show a ghost tee replicating the movements of your best time"));

	if(g_Config.m_ClRaceGhost)
	{
		Right.HSplitTop(20.0f, &Button, &Right);
		Button.VSplitMid(&LeftLeft, &Button);
		if(DoButton_CheckBox(&g_Config.m_ClRaceShowGhost, Localize("Show ghost"), g_Config.m_ClRaceShowGhost, &LeftLeft))
		{
			g_Config.m_ClRaceShowGhost ^= 1;
		}
		Ui()->DoScrollbarOption(&g_Config.m_ClRaceGhostAlpha, &g_Config.m_ClRaceGhostAlpha, &Button, Localize("Opacity"), 0, 100, &CUi::ms_LinearScrollbarScale, 0u, "%");

		Right.HSplitTop(20.0f, &Button, &Right);
		if(DoButton_CheckBox(&g_Config.m_ClRaceSaveGhost, Localize("Save ghost"), g_Config.m_ClRaceSaveGhost, &Button))
		{
			g_Config.m_ClRaceSaveGhost ^= 1;
		}

		if(g_Config.m_ClRaceSaveGhost)
		{
			Right.HSplitTop(20.0f, &Button, &Right);
			if(DoButton_CheckBox(&g_Config.m_ClRaceGhostSaveBest, Localize("Only save improvements"), g_Config.m_ClRaceGhostSaveBest, &Button))
			{
				g_Config.m_ClRaceGhostSaveBest ^= 1;
			}
		}
	}

	// gameplay
	CUIRect Gameplay;
	MainView.HSplitTop(190.0f, &Gameplay, &MainView);
	Gameplay.HSplitTop(30.0f, &Label, &Gameplay);
	Ui()->DoLabel(&Label, Localize("Gameplay"), 20.0f, TEXTALIGN_ML);
	Gameplay.HSplitTop(5.0f, nullptr, &Gameplay);
	Gameplay.VSplitMid(&Left, &Right, 20.0f);

	Left.HSplitTop(20.0f, &Button, &Left);
	Ui()->DoScrollbarOption(&g_Config.m_ClOverlayEntities, &g_Config.m_ClOverlayEntities, &Button, Localize("Overlay entities"), 0, 100);

	Left.HSplitTop(20.0f, &Button, &Left);
	Button.VSplitMid(&LeftLeft, &Button);

	if(DoButton_CheckBox(&g_Config.m_ClTextEntities, Localize("Show text entities"), g_Config.m_ClTextEntities, &LeftLeft))
		g_Config.m_ClTextEntities ^= 1;

	if(g_Config.m_ClTextEntities)
	{
		if(Ui()->DoScrollbarOption(&g_Config.m_ClTextEntitiesSize, &g_Config.m_ClTextEntitiesSize, &Button, Localize("Size"), 20, 100, &CUi::ms_LinearScrollbarScale, CUi::SCROLLBAR_OPTION_DELAYUPDATE))
			GameClient()->m_MapImages.SetTextureScale(g_Config.m_ClTextEntitiesSize);
	}

	Left.HSplitTop(20.0f, &Button, &Left);
	Button.VSplitMid(&LeftLeft, &Button);

	if(DoButton_CheckBox(&g_Config.m_ClShowOthers, Localize("Show others"), g_Config.m_ClShowOthers == SHOW_OTHERS_ON, &LeftLeft))
		g_Config.m_ClShowOthers = g_Config.m_ClShowOthers != SHOW_OTHERS_ON ? SHOW_OTHERS_ON : SHOW_OTHERS_OFF;

	Ui()->DoScrollbarOption(&g_Config.m_ClShowOthersAlpha, &g_Config.m_ClShowOthersAlpha, &Button, Localize("Opacity"), 0, 100, &CUi::ms_LinearScrollbarScale, 0u, "%");

	GameClient()->m_Tooltips.DoToolTip(&g_Config.m_ClShowOthersAlpha, &Button, Localize("Adjust the opacity of entities belonging to other teams, such as tees and name plates"));

	Left.HSplitTop(20.0f, &Button, &Left);
	static int s_ShowOwnTeamId = 0;
	if(DoButton_CheckBox(&s_ShowOwnTeamId, Localize("Show others (own team only)"), g_Config.m_ClShowOthers == SHOW_OTHERS_ONLY_TEAM, &Button))
	{
		g_Config.m_ClShowOthers = g_Config.m_ClShowOthers != SHOW_OTHERS_ONLY_TEAM ? SHOW_OTHERS_ONLY_TEAM : SHOW_OTHERS_OFF;
	}

	Left.HSplitTop(20.0f, &Button, &Left);
	if(DoButton_CheckBox(&g_Config.m_ClShowQuads, Localize("Show background quads"), g_Config.m_ClShowQuads, &Button))
	{
		g_Config.m_ClShowQuads ^= 1;
	}
	GameClient()->m_Tooltips.DoToolTip(&g_Config.m_ClShowQuads, &Button, Localize("Quads are used for background decoration"));

	Left.HSplitTop(20.0f, &Button, &Left);
	if(Ui()->DoScrollbarOption(&g_Config.m_ClDefaultZoom, &g_Config.m_ClDefaultZoom, &Button, Localize("Default zoom"), 0, 20))
		GameClient()->m_Camera.SetZoom(CCamera::ZoomStepsToValue(g_Config.m_ClDefaultZoom - 10), g_Config.m_ClSmoothZoomTime, true);

	Right.HSplitTop(20.0f, &Button, &Right);
	Ui()->DoScrollbarOption(&g_Config.m_ClPredictionMargin, &g_Config.m_ClPredictionMargin, &Button, Localize("Prediction margin"), 1, 300);

	Right.HSplitTop(20.0f, &Button, &Right);
	if(DoButton_CheckBox(&g_Config.m_ClPredictEvents, Localize("Predict events (experimental)"), g_Config.m_ClPredictEvents, &Button))
	{
		g_Config.m_ClPredictEvents ^= 1;
	}

	Right.HSplitTop(20.0f, &Button, &Right);
	if(DoButton_CheckBox(&g_Config.m_ClAntiPing, Localize("AntiPing"), g_Config.m_ClAntiPing, &Button))
	{
		g_Config.m_ClAntiPing ^= 1;
	}
	GameClient()->m_Tooltips.DoToolTip(&g_Config.m_ClAntiPing, &Button, Localize("Tries to predict other entities to give a feel of low latency"));

	if(g_Config.m_ClAntiPing)
	{
		// AntiPing: players
		{
			// Base state
			{
				int Pressed = std::min(g_Config.m_ClAntiPingPlayers, 2);
				const int Prev = Pressed;
				DoLine_RadioMenu(Right, Localize("AntiPing: predict other players"),
					m_vButtonContainersAntiPingPlayers,
					{Localize("Off", "AntiPing: predict other players"), Localize("All", "AntiPing: predict other players"), Localize("Interact", "AntiPing: predict other players")},
					{0, 1, 2},
					Pressed);
				if(Pressed != Prev)
					g_Config.m_ClAntiPingPlayers = Pressed;
			}

			// Interaction state
			if(g_Config.m_ClAntiPingPlayers >= 2)
			{
				bool PrevChecked = g_Config.m_ClAntiPingPlayers == 3;
				Right.HSplitTop(20.0f, &Button, &Right);
				if(DoButton_CheckBox(&g_Config.m_ClAntiPingPlayers, Localize("Always predict frozen players"), PrevChecked, &Button))
				{
					g_Config.m_ClAntiPingPlayers = PrevChecked ? 2 : 3;
				}
			}
		}

		Right.HSplitTop(20.0f, &Button, &Right);
		if(DoButton_CheckBox(&g_Config.m_ClAntiPingWeapons, Localize("AntiPing: predict weapons"), g_Config.m_ClAntiPingWeapons, &Button))
		{
			g_Config.m_ClAntiPingWeapons ^= 1;
		}

		Right.HSplitTop(20.0f, &Button, &Right);
		if(DoButton_CheckBox(&g_Config.m_ClAntiPingGrenade, Localize("AntiPing: predict grenade paths"), g_Config.m_ClAntiPingGrenade, &Button))
		{
			g_Config.m_ClAntiPingGrenade ^= 1;
		}
	}

	CUIRect Background, Miscellaneous;
	MainView.VSplitMid(&Background, &Miscellaneous, 20.0f);

	// background
	Background.HSplitTop(30.0f, &Label, &Background);
	Background.HSplitTop(5.0f, nullptr, &Background);
	Ui()->DoLabel(&Label, Localize("Background"), 20.0f, TEXTALIGN_ML);

	ColorRGBA GreyDefault(0.5f, 0.5f, 0.5f, 1);

	static CButtonContainer s_ResetId1;
	DoLine_ColorPicker(&s_ResetId1, 25.0f, 13.0f, 5.0f, &Background, Localize("Regular background color"), &g_Config.m_ClBackgroundColor, GreyDefault, false);

	static CButtonContainer s_ResetId2;
	DoLine_ColorPicker(&s_ResetId2, 25.0f, 13.0f, 5.0f, &Background, Localize("Entities background color"), &g_Config.m_ClBackgroundEntitiesColor, GreyDefault, false);

	CUIRect EditBox, ReloadButton;
	Background.HSplitTop(20.0f, &Label, &Background);
	Background.HSplitTop(2.0f, nullptr, &Background);
	Label.VSplitLeft(100.0f, &Label, &EditBox);
	EditBox.VSplitRight(60.0f, &EditBox, &Button);
	Button.VSplitMid(&ReloadButton, &Button, 5.0f);
	EditBox.VSplitRight(5.0f, &EditBox, nullptr);

	Ui()->DoLabel(&Label, Localize("Map"), 14.0f, TEXTALIGN_ML);

	static CLineInput s_BackgroundEntitiesInput(g_Config.m_ClBackgroundEntities, sizeof(g_Config.m_ClBackgroundEntities));
	Ui()->DoEditBox(&s_BackgroundEntitiesInput, &EditBox, 14.0f);

	static CButtonContainer s_BackgroundEntitiesMapPicker, s_BackgroundEntitiesReload;

	if(Ui()->DoButton_FontIcon(&s_BackgroundEntitiesReload, FontIcon::ARROW_ROTATE_RIGHT, 0, &ReloadButton, BUTTONFLAG_LEFT))
	{
		GameClient()->m_Background.LoadBackground();
	}

	if(Ui()->DoButton_FontIcon(&s_BackgroundEntitiesMapPicker, FontIcon::FOLDER, 0, &Button, BUTTONFLAG_LEFT))
	{
		static SPopupMenuId s_PopupMapPickerId;
		static CPopupMapPickerContext s_PopupMapPickerContext;
		s_PopupMapPickerContext.m_pMenus = this;
		s_PopupMapPickerContext.MapListPopulate();
		Ui()->DoPopupMenu(&s_PopupMapPickerId, Ui()->MouseX(), Ui()->MouseY(), 300.0f, 250.0f, &s_PopupMapPickerContext, PopupMapPicker);
	}

	Background.HSplitTop(20.0f, &Button, &Background);
	const bool UseCurrentMap = str_comp(g_Config.m_ClBackgroundEntities, CURRENT_MAP) == 0;
	static int s_UseCurrentMapId = 0;
	if(DoButton_CheckBox(&s_UseCurrentMapId, Localize("Use current map as background"), UseCurrentMap, &Button))
	{
		if(UseCurrentMap)
			g_Config.m_ClBackgroundEntities[0] = '\0';
		else
			str_copy(g_Config.m_ClBackgroundEntities, CURRENT_MAP);
		GameClient()->m_Background.LoadBackground();
	}

	Background.HSplitTop(20.0f, &Button, &Background);
	if(DoButton_CheckBox(&g_Config.m_ClBackgroundShowTilesLayers, Localize("Show tiles layers from BG map"), g_Config.m_ClBackgroundShowTilesLayers, &Button))
		g_Config.m_ClBackgroundShowTilesLayers ^= 1;

	// miscellaneous
	Miscellaneous.HSplitTop(30.0f, &Label, &Miscellaneous);
	Miscellaneous.HSplitTop(5.0f, nullptr, &Miscellaneous);

	Ui()->DoLabel(&Label, Localize("Miscellaneous"), 20.0f, TEXTALIGN_ML);

	static CButtonContainer s_ButtonTimeout;
	Miscellaneous.HSplitTop(20.0f, &Button, &Miscellaneous);
	if(DoButton_Menu(&s_ButtonTimeout, Localize("New random timeout code"), 0, &Button))
	{
		Client()->GenerateTimeoutSeed();
	}

	Miscellaneous.HSplitTop(5.0f, nullptr, &Miscellaneous);
	Miscellaneous.HSplitTop(20.0f, &Label, &Miscellaneous);
	Miscellaneous.HSplitTop(2.0f, nullptr, &Miscellaneous);
	Ui()->DoLabel(&Label, Localize("Run on join"), 14.0f, TEXTALIGN_ML);
	Miscellaneous.HSplitTop(20.0f, &Button, &Miscellaneous);
	static CLineInput s_RunOnJoinInput(g_Config.m_ClRunOnJoin, sizeof(g_Config.m_ClRunOnJoin));
	s_RunOnJoinInput.SetEmptyText(Localize("Chat command (e.g. showall 1)"));
	s_RunOnJoinInput.SetHidden(KogStreamer::On());
	Ui()->DoEditBox(&s_RunOnJoinInput, &Button, 14.0f);

#if defined(CONF_FAMILY_WINDOWS)
	static CButtonContainer s_ButtonUnregisterShell;
	Miscellaneous.HSplitTop(10.0f, nullptr, &Miscellaneous);
	Miscellaneous.HSplitTop(20.0f, &Button, &Miscellaneous);
	if(DoButton_Menu(&s_ButtonUnregisterShell, Localize("Unregister protocol and file extensions"), 0, &Button))
	{
		Client()->ShellUnregister();
	}
#endif

	// Updater
	RenderKogAccount(AccountRect);

#if defined(CONF_AUTOUPDATE)
	{
		CUIRect Status, Controls, Notice;
		UpdaterRect.HSplitTop(20.0f, &Status, &UpdaterRect);
		UpdaterRect.HSplitTop(20.0f, &Controls, &Notice);
		const bool NeedUpdate = GameClient()->m_TClient.NeedUpdate();
		const IUpdater::EUpdaterState State = Updater()->GetCurrentState();
		IUpdater::SUpdateInfo Info;
		const bool HasInfo = Updater()->GetUpdateInfo(&Info);

		char aBuf[256];
		char aKey[64];
		Updater()->LastCheckResult(aKey, sizeof(aKey));
		const char *pResult = CheckResultText(KogUpdate::ParseCheckResult(aKey));
		const int64_t LastCheck = Updater()->LastCheckTime();
		if(LastCheck == 0)
		{
			str_format(aBuf, sizeof(aBuf), Localize("%s %s, %s channel. Not checked yet."), KOG_CLIENT_NAME, KOG_CLIENT_VERSION, Updater()->Channel());
		}
		else
		{
			const int64_t Minutes = std::max<int64_t>(0, (time_timestamp() - LastCheck) / 60);
			if(Minutes < 1)
				str_format(aBuf, sizeof(aBuf), Localize("%s %s, %s channel. Checked just now: %s"), KOG_CLIENT_NAME, KOG_CLIENT_VERSION, Updater()->Channel(), pResult);
			else if(Minutes < 120)
				str_format(aBuf, sizeof(aBuf), Localize("%s %s, %s channel. Checked %d min ago: %s"), KOG_CLIENT_NAME, KOG_CLIENT_VERSION, Updater()->Channel(), (int)Minutes, pResult);
			else
				str_format(aBuf, sizeof(aBuf), Localize("%s %s, %s channel. Checked %d h ago: %s"), KOG_CLIENT_NAME, KOG_CLIENT_VERSION, Updater()->Channel(), (int)(Minutes / 60), pResult);
		}
		Ui()->DoLabel(&Status, aBuf, 12.0f, TEXTALIGN_ML);

		CUIRect ChannelLabel, ChannelBox, Action;
		Controls.VSplitLeft(110.0f, &ChannelLabel, &Controls);
		Controls.VSplitLeft(100.0f, &ChannelBox, &Controls);
		Controls.VSplitLeft(10.0f, nullptr, &Action);
		Ui()->DoLabel(&ChannelLabel, Localize("Update channel:"), 14.0f, TEXTALIGN_ML);
		static const char *s_apChannels[] = {"stable", "canary", "dev"};
		int Selected = 0;
		for(int i = 0; i < 3; i++)
		{
			if(str_comp(Updater()->Channel(), s_apChannels[i]) == 0)
				Selected = i;
		}
		static CUi::SDropDownState s_ChannelDropDown;
		static CScrollRegion s_ChannelDropDownScrollRegion;
		s_ChannelDropDown.m_SelectionPopupContext.m_pScrollRegion = &s_ChannelDropDownScrollRegion;
		const int NewSelected = Ui()->DoDropDown(&ChannelBox, Selected, s_apChannels, 3, s_ChannelDropDown);
		if(NewSelected != Selected)
		{
			str_copy(g_Config.m_KogUpdateChannel, s_apChannels[NewSelected]);
			GameClient()->m_TClient.FetchTClientInfo();
		}

		if(HasInfo && State <= IUpdater::CLEAN && (NeedUpdate || Info.m_NeedsConfirmation))
		{
			str_format(aBuf, sizeof(aBuf), Info.m_NeedsConfirmation ? Localize("%s %s is on that channel (older):") : Localize("%s %s is available:"), KOG_CLIENT_NAME, Info.m_aVersion);
			CUIRect Text, UpdateButton;
			Action.VSplitLeft(TextRender()->TextWidth(14.0f, aBuf, -1, -1.0f) + 10.0f, &Text, &UpdateButton);
			Ui()->DoLabel(&Text, aBuf, 14.0f, TEXTALIGN_ML);
			UpdateButton.VSplitLeft(170.0f, &UpdateButton, nullptr);
			static CButtonContainer s_ButtonUpdate;
			if(DoButton_Menu(&s_ButtonUpdate, Info.m_NeedsConfirmation ? Localize("Switch and downgrade") : Localize("Update now"), 0, &UpdateButton))
				ShowUpdateDialog();
		}
		else if(State >= IUpdater::GETTING_MANIFEST && State < IUpdater::NEED_RESTART)
		{
			Ui()->DoLabel(&Action, Localize("Updating…"), 14.0f, TEXTALIGN_ML);
		}
		else if(State == IUpdater::NEED_RESTART)
		{
			Ui()->DoLabel(&Action, Localize("KoG Client updated!"), 14.0f, TEXTALIGN_ML);
			m_NeedRestartUpdate = true;
		}
		else
		{
			CUIRect CheckButton;
			Action.VSplitLeft(100.0f, &CheckButton, nullptr);
			static CButtonContainer s_ButtonCheck;
			if(DoButton_Menu(&s_ButtonCheck, Localize("Check now"), 0, &CheckButton))
				GameClient()->m_TClient.FetchTClientInfo();
		}

		if(str_comp(Updater()->Channel(), "stable") != 0)
		{
			TextRender()->TextColor(1.0f, 0.4f, 0.4f, 1.0f);
			Ui()->DoLabel(&Notice, Localize("Unstable build, best effort. It may corrupt your config, you may need to reinstall stable."), 12.0f, TEXTALIGN_ML);
		}
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	}
#endif
}

CUi::EPopupMenuFunctionResult CMenus::PopupMapPicker(void *pContext, CUIRect View, bool Active)
{
	CPopupMapPickerContext *pPopupContext = static_cast<CPopupMapPickerContext *>(pContext);
	CMenus *pMenus = pPopupContext->m_pMenus;

	static CListBox s_ListBox;
	s_ListBox.SetActive(Active);
	s_ListBox.DoStart(20.0f, pPopupContext->m_vMaps.size(), 1, 3, -1, &View, false);

	int MapIndex = 0;
	for(auto &Map : pPopupContext->m_vMaps)
	{
		MapIndex++;
		const CListboxItem Item = s_ListBox.DoNextItem(&Map, MapIndex == pPopupContext->m_Selection);
		if(!Item.m_Visible)
			continue;

		CUIRect Label, Icon;
		Item.m_Rect.VSplitLeft(20.0f, &Icon, &Label);

		char aLabelText[IO_MAX_PATH_LENGTH];
		str_copy(aLabelText, Map.m_aFilename);
		if(Map.m_IsDirectory)
			str_append(aLabelText, "/");

		const char *pIconType;
		if(!Map.m_IsDirectory)
		{
			pIconType = FontIcon::MAP;
		}
		else
		{
			if(!str_comp(Map.m_aFilename, ".."))
				pIconType = FontIcon::FOLDER_TREE;
			else
				pIconType = FontIcon::FOLDER;
		}

		pMenus->TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		pMenus->TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING);
		pMenus->Ui()->DoLabel(&Icon, pIconType, 12.0f, TEXTALIGN_ML);
		pMenus->TextRender()->SetRenderFlags(0);
		pMenus->TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);

		pMenus->Ui()->DoLabel(&Label, aLabelText, 10.0f, TEXTALIGN_ML);
	}

	const int NewSelected = s_ListBox.DoEnd();
	pPopupContext->m_Selection = NewSelected >= 0 ? NewSelected : -1;
	if(s_ListBox.WasItemSelected() || s_ListBox.WasItemActivated())
	{
		const CMapListItem &SelectedItem = pPopupContext->m_vMaps[pPopupContext->m_Selection];

		if(SelectedItem.m_IsDirectory)
		{
			if(!str_comp(SelectedItem.m_aFilename, ".."))
			{
				dbg_assert(fs_parent_dir(pPopupContext->m_aCurrentMapFolder) == 0, "Parent folder item selected but there is no parent folder");
			}
			else
			{
				str_append(pPopupContext->m_aCurrentMapFolder, "/");
				str_append(pPopupContext->m_aCurrentMapFolder, SelectedItem.m_aFilename);
			}
			pPopupContext->MapListPopulate();
		}
		else
		{
			str_format(g_Config.m_ClBackgroundEntities, sizeof(g_Config.m_ClBackgroundEntities), "%s/%s", pPopupContext->m_aCurrentMapFolder, SelectedItem.m_aFilename);
			pMenus->GameClient()->m_Background.LoadBackground();
			return CUi::POPUP_CLOSE_CURRENT;
		}
	}

	return CUi::POPUP_KEEP_OPEN;
}

void CMenus::CPopupMapPickerContext::MapListPopulate()
{
	m_vMaps.clear();
	char aTemp[IO_MAX_PATH_LENGTH];
	str_format(aTemp, sizeof(aTemp), "maps/%s", m_aCurrentMapFolder);
	m_pMenus->Storage()->ListDirectoryInfo(IStorage::TYPE_ALL, aTemp, MapListFetchCallback, this);
	std::stable_sort(m_vMaps.begin(), m_vMaps.end(), CompareFilenameAscending);
	m_Selection = -1;
}

int CMenus::CPopupMapPickerContext::MapListFetchCallback(const CFsFileInfo *pInfo, int IsDir, int StorageType, void *pUser)
{
	CPopupMapPickerContext *pRealUser = (CPopupMapPickerContext *)pUser;
	if((!IsDir && !str_endswith(pInfo->m_pName, ".map")) || !str_comp(pInfo->m_pName, ".") || (!str_comp(pInfo->m_pName, "..") && (!str_comp(pRealUser->m_aCurrentMapFolder, ""))))
		return 0;

	CMapListItem Item;
	str_copy(Item.m_aFilename, pInfo->m_pName);
	Item.m_IsDirectory = IsDir;

	pRealUser->m_vMaps.emplace_back(Item);

	return 0;
}
