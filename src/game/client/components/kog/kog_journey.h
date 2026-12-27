#ifndef GAME_CLIENT_COMPONENTS_KOG_KOG_JOURNEY_H
#define GAME_CLIENT_COMPONENTS_KOG_KOG_JOURNEY_H

#if defined(KOG_JOURNEY)

#include <base/net.h>
#include <base/vmath.h>

#include <engine/console.h>

#include <game/client/component.h>

namespace KogJourney
{
// The server that the journey test declares to be a KoG server, as the server browser would (journey_kog_server)
bool IsDeclaredKog(const NETADDR &Address);
}

// Console commands for the journey test (test/journey, docs/JOURNEY-TEST.md): open a menu page and take a picture under a fixed name,
// after the given number of frames in which the local tee did not move.
// Compiled in only with -DKOG_JOURNEY=ON, which the shipped client never has.
class CKogJourney : public CComponent
{
	static void ConPage(IConsole::IResult *pResult, void *pUserData);
	static void ConShot(IConsole::IResult *pResult, void *pUserData);
	static void ConKogServer(IConsole::IResult *pResult, void *pUserData);

	char m_aShot[64] = "";
	int m_ShotFrames = 0;
	int m_ShotWanted = 0;
	vec2 m_LastPos = vec2(0.0f, 0.0f);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnRender() override;
};

#endif

#endif
