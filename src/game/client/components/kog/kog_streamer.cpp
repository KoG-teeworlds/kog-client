#include "kog_streamer.h"

#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/kog_streamer.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/kog_style.h>
#include <game/client/ui.h>
#include <game/localization.h>

void CKogStreamer::OnConsoleInit()
{
	Console()->Register("kog_streamer_panic", "", CFGFLAG_CLIENT, ConKogStreamerPanic, this, "Streamer panic: blank the screen and clear the console and the chat. Run it again to bring the screen back. Bind it to a key, for example: bind f10 kog_streamer_panic");
}

void CKogStreamer::ConKogStreamerPanic(IConsole::IResult *pResult, void *pUserData)
{
	static_cast<CKogStreamer *>(pUserData)->Panic();
}

void CKogStreamer::Panic()
{
	m_Blank = !m_Blank;
	if(m_Blank)
	{
		GameClient()->m_GameConsole.ClearAll();
		GameClient()->m_Chat.ClearLines();
	}
}

void CKogStreamer::OnRender()
{
	if(!m_Blank && !KogStreamer::On())
		return;

	Ui()->MapScreen();
	const CUIRect *pScreen = Ui()->Screen();
	Graphics()->TextureClear();
	if(m_Blank)
	{
		pScreen->Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f), IGraphics::CORNER_NONE, 0.0f);
		return;
	}

	const char *pText = Localize("Streamer mode");
	const float Size = KogStyle::Font::Caption;
	const float Width = TextRender()->TextWidth(Size, pText);
	CUIRect Label(pScreen->w - Width - 10.0f, pScreen->h - Size - 6.0f, Width, Size);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.5f);
	Ui()->DoLabel(&Label, pText, Size, TEXTALIGN_ML);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
}
