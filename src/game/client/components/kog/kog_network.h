#ifndef GAME_CLIENT_COMPONENTS_KOG_KOG_NETWORK_H
#define GAME_CLIENT_COMPONENTS_KOG_KOG_NETWORK_H

#include <engine/shared/kog_network.h>

#include <game/client/component.h>
#include <game/client/ui_rect.h>

// The state of the KoG Global Network as the player sees it (docs/NETWORK-STATE.md): reads the results of the requests the client
// makes anyway (the signed server list now, login, news and the calendar later) and feeds the model of engine/shared/kog_network.h.
// It sends nothing and polls nothing. Joining a game server never asks it.
class CKogNetwork : public CComponent
{
	KogNetwork::CState m_State;
	uint32_t m_MasterSerial = 0;
	bool m_Frozen = false; // the picture job sets the state by hand
	int64_t m_StartedMs = 0;
	char m_aTooltip[768] = "";

	int64_t NowMs() const;
	void Publish(); // after every change: the line for crash reports and version info
	void BuildTooltip();
	static float Unit();

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnRender() override;

	const KogNetwork::CState &State() const { return m_State; }
	// For the answers of other services (login now, news and the calendar later)
	void ServiceOk(KogNetwork::EService Service);
	void ServiceFailed(KogNetwork::EService Service, EReason Reason, int64_t RetryAfterMs = 0);
	// The notice of the client policy (service_status): the level and one of the four reviewed state sentences
	void SetPauseNotice(KogNetwork::EPauseLevel Level, KogNetwork::EPauseText Text);

	// The indicator: a shape and a short text in the theme colours, fixed in size, with the details in a tooltip. Rect is the whole
	// area it may use; it draws nothing outside it and its size never depends on the state.
	void DoIndicator(const CUIRect &Rect);

#if defined(KOG_UI_CAPTURE)
	// The picture job: put the state into one of the shown kinds with a fake transport and stop reading the real answers
	void Freeze(KogNetwork::EKind Kind);
#endif
};

#endif
