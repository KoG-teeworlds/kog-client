#ifndef GAME_CLIENT_COMPONENTS_KOG_KOG_UI_CAPTURE_H
#define GAME_CLIENT_COMPONENTS_KOG_KOG_UI_CAPTURE_H

#if defined(KOG_UI_CAPTURE)

#include <game/client/component.h>

// Takes a picture of every key screen of the menus and quits, for the CI job that shows the result of a UI change
// (docs/UI-DESIGN.md section 8). Compiled in only with -DKOG_UI_CAPTURE=ON, which the shipped client never has.
// Controlled by the environment of that build: KOG_UI_CAPTURE_PREFIX names the files (theme and size), without it the component does nothing.
class CKogUiCapture : public CComponent
{
	enum class EPhase
	{
		APPLY,
		WAIT,
		SHOT,
		SETTLE,
		FINISH,
	};

	bool m_Active = false;
	char m_aPrefix[64] = "";
	int m_Scene = 0;
	int m_Frames = 0;
	EPhase m_Phase = EPhase::APPLY;
	int m_Failures = 0;
	char m_aReport[8192] = "";

	void Note(const char *pWhat, const char *pScene, bool Ok);
	void ReportSamples(const char *pScene);
	void WriteReport();

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnRender() override;
};

#endif

#endif
