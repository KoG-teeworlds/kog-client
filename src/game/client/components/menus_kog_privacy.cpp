#include "menus.h"

#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/localization.h>

static constexpr float KOG_LINE_SIZE = 20.0f;
static constexpr float KOG_MARGIN = 5.0f;

void CMenus::PopupKogShareYes()
{
	GameClient()->m_KogHello.OnShareAnswered(true);
}

void CMenus::KogAskShare()
{
	PopupConfirm(Localize("Help KoG staff recognize your install?"),
		Localize("KoG servers can ask this client for a random install ID and a few coarse facts about this computer: "
			 "operating system, CPU type, graphics vendor, screen size class, display scale class, time zone, language and client version.\n\n"
			 "The ID is random, is not made from your hardware and is stored only in your client folder. "
			 "Staff use it to tell apart rule breakers who return under new names. "
			 "Chat, files, folder names, your player name and network details are never part of it.\n\n"
			 "You can turn this off or replace the ID at any time in the KoG Client settings. If you close this window, nothing is shared."),
		Localize("Share"), Localize("Do not share"), &CMenus::PopupKogShareYes, POPUP_NONE, &CMenus::DefaultButtonCallback, POPUP_NONE);
	SetActive(true);
}

void CMenus::RenderKogPrivacy(CUIRect *pView)
{
	CUIRect Label, Row;
	pView->HSplitTop(KOG_LINE_SIZE, &Label, pView);
	Ui()->DoLabel(&Label, Localize("KoG privacy"), KOG_LINE_SIZE, TEXTALIGN_ML);
	pView->HSplitTop(KOG_MARGIN, nullptr, pView);

	pView->HSplitTop(KOG_LINE_SIZE, &Row, pView);
	if(DoButton_CheckBox(&g_Config.m_KogShareInstallId, Localize("Share a random install ID and coarse system facts with KoG servers"), g_Config.m_KogShareInstallId, &Row))
	{
		g_Config.m_KogShareAsked = 1;
		if(g_Config.m_KogShareInstallId)
			g_Config.m_KogShareInstallId = 0;
		else
			GameClient()->m_KogHello.OnShareAnswered(true);
	}
	pView->HSplitTop(KOG_MARGIN, nullptr, pView);

	pView->HSplitTop(KOG_LINE_SIZE, &Row, pView);
	static CButtonContainer s_ResetButton;
	if(DoButtonLineSize_Menu(&s_ResetButton, Localize("Replace install ID (you will look like a new install)"), 0, &Row, KOG_LINE_SIZE, false, nullptr, IGraphics::CORNER_ALL, 5.0f, 0.0f, ColorRGBA(0.0f, 0.0f, 0.0f, 0.25f)))
		GameClient()->m_KogHello.ResetShareId();
	pView->HSplitTop(KOG_MARGIN, nullptr, pView);
}
