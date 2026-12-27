#include "kog_journey.h"

#if defined(KOG_JOURNEY)

#include <base/log.h>
#include <base/str.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/client/components/menus.h>
#include <game/client/gameclient.h>

#include <algorithm>

namespace
{
NETADDR gs_DeclaredKog{};
}

bool KogJourney::IsDeclaredKog(const NETADDR &Address)
{
	return gs_DeclaredKog.type != NETTYPE_INVALID && net_addr_comp(&gs_DeclaredKog, &Address) == 0;
}

void CKogJourney::ConKogServer(IConsole::IResult *pResult, void *pUserData)
{
	if(net_addr_from_str(&gs_DeclaredKog, pResult->GetString(0)) != 0)
		log_error("journey", "bad address '%s'", pResult->GetString(0));
}

void CKogJourney::ConPage(IConsole::IResult *pResult, void *pUserData)
{
	CKogJourney *pThis = static_cast<CKogJourney *>(pUserData);
	CMenus &Menus = pThis->GameClient()->m_Menus;
	const char *pPage = pResult->GetString(0);
	Menus.m_Popup = CMenus::POPUP_NONE;
	Menus.SetActive(true);
	if(str_comp(pPage, "start") == 0)
		Menus.SetShowStart(true);
	else if(str_comp(pPage, "browser") == 0)
	{
		Menus.SetShowStart(false);
		Menus.SetMenuPage(CMenus::PAGE_INTERNET);
	}
	else if(str_comp(pPage, "demos") == 0)
	{
		Menus.SetShowStart(false);
		Menus.SetMenuPage(CMenus::PAGE_DEMOS);
	}
	else if(str_comp(pPage, "settings") == 0 || str_comp(pPage, "settings-kog") == 0)
	{
		g_Config.m_UiSettingsPage = str_comp(pPage, "settings") == 0 ? 1 : 10;
		Menus.SetShowStart(false);
		Menus.SetMenuPage(CMenus::PAGE_SETTINGS);
	}
	else if(str_comp(pPage, "game") == 0)
		Menus.SetActive(false);
	else
	{
		log_error("journey", "unknown page '%s'", pPage);
		return;
	}
	log_info("journey", "page %s", pPage);
}

void CKogJourney::ConShot(IConsole::IResult *pResult, void *pUserData)
{
	CKogJourney *pThis = static_cast<CKogJourney *>(pUserData);
	pThis->Storage()->CreateFolder("journey", IStorage::TYPE_SAVE);
	str_copy(pThis->m_aShot, pResult->GetString(0));
	pThis->m_ShotWanted = pResult->NumArguments() > 1 ? std::max(pResult->GetInteger(1), 1) : 1;
	pThis->m_ShotFrames = pThis->m_ShotWanted;
}

void CKogJourney::OnRender()
{
	if(m_aShot[0] == '\0')
		return;
	const vec2 Pos = GameClient()->m_LocalCharacterPos;
	const bool Still = GameClient()->m_Snap.m_pLocalCharacter == nullptr || Pos == m_LastPos;
	m_LastPos = Pos;
	m_ShotFrames = Still ? m_ShotFrames - 1 : m_ShotWanted;
	if(m_ShotFrames > 0)
		return;
	char aName[IO_MAX_PATH_LENGTH];
	str_format(aName, sizeof(aName), "journey/%s.png", m_aShot);
	m_aShot[0] = '\0';
	Graphics()->TakeCustomScreenshot(aName);
}

void CKogJourney::OnConsoleInit()
{
	Console()->Register("journey_page", "s[start|browser|demos|settings|settings-kog|game]", CFGFLAG_CLIENT, ConPage, this, "Open a menu page (journey test)");
	Console()->Register("journey_kog_server", "s[address]", CFGFLAG_CLIENT, ConKogServer, this, "Treat this server as a KoG server for the hello (journey test)");
	Console()->Register("journey_shot", "s[name]?i[frames]", CFGFLAG_CLIENT, ConShot, this, "Save a picture as journey/<name>.png once the local tee has not moved for the given number of frames (journey test)");
}

#endif
