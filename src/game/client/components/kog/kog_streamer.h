#ifndef GAME_CLIENT_COMPONENTS_KOG_KOG_STREAMER_H
#define GAME_CLIENT_COMPONENTS_KOG_KOG_STREAMER_H

#include <engine/console.h>

#include <game/client/component.h>

// Streamer mode: the panic command and the indicator. What is hidden is in engine/shared/kog_streamer.h, see docs/LOGIN.md.
class CKogStreamer : public CComponent
{
	static void ConKogStreamerPanic(IConsole::IResult *pResult, void *pUserData);

	bool m_Blank = false;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnRender() override;

	// Blanks the screen and clears the console, its history and the chat until it is called again
	void Panic();
};

#endif
