#include "kog_network.h"

#include <base/log.h>
#include <base/secure.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/serverbrowser.h>
#include <engine/shared/localization.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/kog_style.h>
#include <game/client/kog_theme.h>
#include <game/client/ui.h>
#include <game/localization.h>

using namespace KogNetwork;

int64_t CKogNetwork::NowMs() const
{
	return time_get() * 1000 / time_freq();
}

float CKogNetwork::Unit()
{
	return (float)secure_rand_below(1000) / 1000.0f;
}

void CKogNetwork::OnInit()
{
	m_StartedMs = NowMs();
	m_State.Start(m_StartedMs);
	Publish();
}

void CKogNetwork::Publish()
{
	const SView &View = m_State.View();
	const SReasonInfo *pInfo = View.m_Reason != EReason::UnknownValue ? ReasonInfo(View.m_Reason) : nullptr;
	char aBuf[96];
	if(pInfo != nullptr && (View.m_Kind == EKind::DEGRADED || View.m_Kind == EKind::RECONNECTING || View.m_Kind == EKind::OFFLINE))
		str_format(aBuf, sizeof(aBuf), "%s (%s)", KindName(View.m_Kind), pInfo->m_pReference);
	else
		str_copy(aBuf, KindName(View.m_Kind));
	SetSummary(aBuf);
}

void CKogNetwork::OnRender()
{
	if(m_Frozen)
		return;
	uint32_t Serial = 0;
	bool Ok = false;
	int Reason = 0;
	if(!ServerBrowser()->KogMasterOutcome(&Serial, &Ok, &Reason) || Serial == m_MasterSerial)
		return;
	m_MasterSerial = Serial;
	if(Ok)
		ServiceOk(EService::SERVER_LIST);
	else
		ServiceFailed(EService::SERVER_LIST, (EReason)Reason);
}

void CKogNetwork::ServiceOk(EService Service)
{
	m_State.OnSuccess(Service, NowMs());
	Publish();
}

void CKogNetwork::ServiceFailed(EService Service, EReason Reason, int64_t RetryAfterMs)
{
	m_State.OnFailure(Service, Reason, RetryAfterMs, Unit(), NowMs());
	Publish();
}

void CKogNetwork::SetPauseNotice(EPauseLevel Level, EPauseText Text)
{
	m_State.SetPause(Level, Text, NowMs());
	Publish();
}

#if defined(KOG_UI_CAPTURE)
void CKogNetwork::Freeze(EKind Kind)
{
	m_Frozen = true;
	const int64_t Now = NowMs();
	m_State.Start(Now);
	switch(Kind)
	{
	case EKind::CONNECTING: break;
	case EKind::CONNECTED:
		m_State.OnSuccess(EService::SERVER_LIST, Now);
		break;
	case EKind::DEGRADED:
		m_State.OnSuccess(EService::SERVER_LIST, Now);
		m_State.OnFailure(EService::NEWS, EReason::NetTimeout, 0, 0.5f, Now);
		m_State.OnFailure(EService::LOGIN, EReason::LoginUnreachable, 0, 0.5f, Now);
		break;
	case EKind::RECONNECTING:
		m_State.OnFailure(EService::SERVER_LIST, EReason::NetDnsFailed, 0, 0.5f, Now);
		m_State.OnFailure(EService::SERVER_LIST, EReason::NetDnsFailed, 0, 0.5f, Now);
		break;
	case EKind::OFFLINE:
		for(int i = 0; i < OFFLINE_AFTER; i++)
			m_State.OnFailure(EService::SERVER_LIST, EReason::NetDnsFailed, 0, 0.5f, Now);
		break;
	case EKind::PAUSED:
		m_State.OnSuccess(EService::SERVER_LIST, Now);
		m_State.SetPause(EPauseLevel::L2_PERSONAL_DATA, EPauseText::PRECAUTION, Now);
		break;
	}
	Publish();
}
#endif

namespace
{
	const char *ServicePhrase(EService Service)
	{
		switch(Service)
		{
		case EService::SERVER_LIST: return Localizable("The KoG server list");
		case EService::LOGIN: return Localizable("Login and friends");
		case EService::NEWS: return Localizable("News");
		case EService::EVENTS: return Localizable("Events");
		case EService::UPDATES: return Localizable("Update checks");
		case EService::COUNT: break;
		}
		return "";
	}

	const char *StateSentence(EPauseText Text)
	{
		switch(Text)
		{
		case EPauseText::UNKNOWN_YET: return Localizable("We are looking into it.");
		case EPauseText::PRECAUTION: return Localizable("We are taking precautions.");
		case EPauseText::NO_EVIDENCE_OF_ACCESS: return Localizable("We have no evidence that data was accessed.");
		case EPauseText::DATA_MAY_BE_AFFECTED: return Localizable("Some data may be affected. We will contact you.");
		}
		return "";
	}
}

void CKogNetwork::BuildTooltip()
{
	const SView &View = m_State.View();
	char *pBuf = m_aTooltip;
	const size_t Size = sizeof(m_aTooltip);
	pBuf[0] = '\0';
	const auto Add = [&](const char *pText) {
		str_append(pBuf, pText, Size);
	};

	switch(View.m_Kind)
	{
	case EKind::CONNECTING:
		Add(Localize("Connecting to the KoG network."));
		break;
	case EKind::CONNECTED:
		Add(Localize("Connected to the KoG network."));
		break;
	case EKind::DEGRADED:
		Add(Localize("Some KoG services are not answering."));
		break;
	case EKind::RECONNECTING:
	{
		char aLine[96];
		// a translation is never used as the format
		str_format(aLine, sizeof(aLine), "%s (%s %d)", Localize("The KoG network is not answering. Trying again."), Localize("attempt"), View.m_Attempt);
		Add(aLine);
		break;
	}
	case EKind::OFFLINE:
		Add(Localize("The KoG network cannot be reached. We keep trying."));
		break;
	case EKind::PAUSED:
		Add(Localize("Some or all KoG services are paused while we fix a problem."));
		Add("\n");
		Add(Localize(StateSentence(View.m_PauseText)));
		break;
	}

	if(View.m_Kind != EKind::CONNECTED && View.m_Kind != EKind::CONNECTING && View.m_Kind != EKind::PAUSED)
	{
		const SReasonInfo *pInfo = View.m_Reason != EReason::UnknownValue ? ReasonInfo(View.m_Reason) : nullptr;
		if(pInfo != nullptr)
		{
			Add("\n");
			Add(pInfo->m_pSentence);
			Add(" (");
			Add(pInfo->m_pReference);
			Add(")");
		}
	}

	bool Any = false;
	for(int i = 0; i < NUM_SERVICES; i++)
	{
		if(m_State.Usable((EService)i))
			continue;
		Add(Any ? "\n" : Localize("\nUnavailable:\n"));
		Add("- ");
		Add(Localize(ServicePhrase((EService)i)));
		Any = true;
	}
	if(View.m_Kind != EKind::CONNECTED && View.m_Kind != EKind::CONNECTING)
	{
		Add("\n");
		Add(Localize("You can still join servers."));
	}
}

void CKogNetwork::DoIndicator(const CUIRect &Rect)
{
	const SView &View = m_State.View();
	const KogStyle::SPalette &Pal = KogTheme::Palette();

	// the shape says the state without colour: a filled dot, turning arrows, a triangle, a cross, a pause sign
	const char *pIcon = FontIcon::CIRCLE;
	ColorRGBA Color = Pal.m_Ok;
	const char *pText = Localize("Connected");
	char aReconnecting[48];
	switch(View.m_Kind)
	{
	case EKind::CONNECTING:
		pIcon = FontIcon::ARROWS_ROTATE;
		Color = Pal.m_Muted;
		pText = Localize("Connecting");
		break;
	case EKind::CONNECTED: break;
	case EKind::DEGRADED:
		pIcon = FontIcon::TRIANGLE_EXCLAMATION;
		Color = Pal.m_Warn;
		pText = Localize("Some services down");
		break;
	case EKind::RECONNECTING:
		pIcon = FontIcon::ARROWS_ROTATE;
		Color = Pal.m_Warn;
		str_format(aReconnecting, sizeof(aReconnecting), "%s (%d)", Localize("Reconnecting"), View.m_Attempt);
		pText = aReconnecting;
		break;
	case EKind::OFFLINE:
		pIcon = FontIcon::XMARK;
		Color = Pal.m_Err;
		pText = Localize("Offline");
		break;
	case EKind::PAUSED:
		pIcon = FontIcon::PAUSE;
		Color = Pal.m_Warn;
		pText = Localize("Paused");
		break;
	}

	CUIRect Icon, Label;
	Rect.VSplitLeft(Rect.h, &Icon, &Label);
	Label.VSplitLeft(KogStyle::Space::XS, nullptr, &Label);
	TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
	{
		const KogTheme::CTextColor IconColor(TextRender(), Color);
		Ui()->DoLabel(&Icon, pIcon, Rect.h * 0.7f, TEXTALIGN_MC);
	}
	TextRender()->SetRenderFlags(0);
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);

	SLabelProperties Props;
	Props.m_MaxWidth = Label.w;
	Props.m_EllipsisAtEnd = true;
	{
		const KogTheme::CTextColor TextColor(TextRender(), Pal.m_Muted);
		Ui()->DoLabel(&Label, pText, Rect.h * 0.78f, TEXTALIGN_ML, Props);
	}

	static char s_IndicatorId;
	BuildTooltip();
	GameClient()->m_Tooltips.DoToolTip(&s_IndicatorId, &Rect, m_aTooltip, 300.0f);
}
