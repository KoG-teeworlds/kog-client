#ifndef GAME_CLIENT_KOG_THEME_H
#define GAME_CLIENT_KOG_THEME_H

#include "kog_draw.h"
#include "kog_style.h"
#include "kog_themes.h"

#include <base/time.h>

#include <cstring>

#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/ui_rect.h>
#include <game/kog_channel.h>

// What the shared UI code asks: is the KoG look on, and which colours does it use. Classic returns exactly the
// values the code used before, so a file that asks stays identical to upstream when the theme is Classic.
namespace KogTheme
{
	inline KogStyle::ETheme Current() { return KogStyle::ThemeFromSetting(g_Config.m_ClKogTheme); }

	inline bool On() { return Current() != KogStyle::ETheme::CLASSIC; }
	inline bool IsLight() { return Current() == KogStyle::ETheme::LIGHT; }

	inline bool IsGlass() { return Current() == KogStyle::ETheme::GLASS; }

	// The v2 look (docs/UI-DESIGN.md): cl_kog_ui_v2, auto is on for canary and dev builds. Off is the look of before, exactly.
	inline bool V2()
	{
		return On() && KogThemes::ResolveUiV2(g_Config.m_ClKogUiV2, KOG_THIS_CHANNEL->m_Channel != EKogChannel::STABLE);
	}

	// The palette of the v2 look, kept up to date by Refresh() once per frame
	inline KogStyle::SPalette &ActivePalette()
	{
		static KogStyle::SPalette s_Palette = KogThemes::Compose(KogStyle::ETheme::GLASS, -1);
		return s_Palette;
	}

	// Called once per frame (CGameClient::OnRender): follows a change of theme, of season or of the day without a restart
	inline int &Generation()
	{
		static int s_Generation = 0;
		return s_Generation;
	}

	inline void Refresh()
	{
		if(!V2())
			return;
		const KogStyle::SPalette Next = KogThemes::Compose(Current(), KogThemes::SeasonFromSetting(g_Config.m_ClKogThemeSeason, KogThemes::MonthDayFromUnix(time_timestamp())));
		if(std::memcmp(&Next, &ActivePalette(), sizeof(Next)) != 0)
		{
			ActivePalette() = Next;
			Generation()++;
		}
	}

	// Changes when anything that decides the colours changes (theme, v2 switch, season, day): cached widgets rebuild on it
	inline int StateKey() { return g_Config.m_ClKogTheme + 8 * (V2() ? 1 : 0) + 16 * Generation(); }

	inline const KogStyle::SPalette &Palette()
	{
		if(V2())
			return ActivePalette();
		return IsLight() ? KogStyle::LIGHT : (IsGlass() ? KogStyle::GLASS : KogStyle::DARK);
	}

	// The neutral layer of the look: white over dark panels, black over light ones
	// A layer of the look is white a hair below 1.0, so that the menu fill below (which turns the translucent pure white of upstream
	// code into a layer) never takes a layer of ours for upstream's white and dims it twice
	inline constexpr float LAYER_WHITE = 0.996f;
	inline ColorRGBA Layer(float Alpha) { return IsLight() ? ColorRGBA(0.0f, 0.0f, 0.0f, Alpha) : ColorRGBA(LAYER_WHITE, LAYER_WHITE, LAYER_WHITE, Alpha); }

	// True while the menus draw (CMenuTextScope lives): only then are the rectangles of upstream code restyled
	inline bool &InMenus()
	{
		static bool s_InMenus = false;
		return s_InMenus;
	}

	// A rectangle of upstream code in the menus: translucent pure white (cards, headers, rows) becomes a quiet layer of the theme
	inline ColorRGBA MenuFill(const ColorRGBA &Classic)
	{
		if(!InMenus() || !On() || Classic.r != 1.0f || Classic.g != 1.0f || Classic.b != 1.0f || Classic.a >= 0.95f)
			return Classic;
		return Layer(Classic.a * 0.45f);
	}

	// A neutral layer in a place that was white in the classic look (rails, hover, headers)
	inline ColorRGBA Neutral(float Alpha) { return On() ? Layer(Alpha) : ColorRGBA(1.0f, 1.0f, 1.0f, Alpha); }

	// Colours of text in the menus. Classic and dark keep the engine default (white with a dark outline).
	inline ColorRGBA TextColor() { return IsLight() ? Palette().m_Fg : ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f); }
	inline ColorRGBA TextOutlineColor() { return IsLight() ? ColorRGBA(1.0f, 1.0f, 1.0f, 0.35f) : ColorRGBA(0.0f, 0.0f, 0.0f, 0.3f); }

	// Fill of a selected or filled control: neutral white in Classic, the brand colour in the KoG look
	inline ColorRGBA Fill(float ClassicAlpha, float BrandAlpha)
	{
		return On() ? Palette().m_Brand.WithAlpha(BrandAlpha) : ColorRGBA(1.0f, 1.0f, 1.0f, ClassicAlpha);
	}

	// A button, input or box fill. Classic: unchanged. KoG: the neutral white fills become quiet layers (a state is a
	// change of alpha), colours that carry a meaning (green, red) are kept.
	inline ColorRGBA Control(const ColorRGBA &Classic)
	{
		if(!On())
			return Classic;
		const KogStyle::SPalette &P = Palette();
		// a meaningful colour keeps its meaning with the colour of the palette, dark enough that the text on it stays readable
		const auto Tinted = [&](const ColorRGBA &Base) {
			const float Mix = IsLight() ? 1.0f : 0.45f;
			return ColorRGBA(Base.r * Mix, Base.g * Mix, Base.b * Mix, std::min(1.0f, Classic.a * 1.4f + 0.15f));
		};
		switch(KogStyle::Classify(Classic))
		{
		case KogStyle::ESemantic::GOOD: return Tinted(P.m_Ok);
		case KogStyle::ESemantic::BAD: return Tinted(P.m_Err);
		case KogStyle::ESemantic::WARN: return Tinted(P.m_Warn);
		case KogStyle::ESemantic::OTHER: return Tinted(P.m_Brand);
		case KogStyle::ESemantic::NEUTRAL: break;
		}
		if(Classic.r < 0.1f) // black layers (disabled, shadows) stay
			return Classic;
		return Layer(Classic.a * 0.22f * (IsLight() ? 1.0f : Classic.r));
	}

	// Text colours of the server browser: a search hit, the game type, the ping. The KoG look takes them from the palette so that
	// no list shows a hue of its own (blue, purple, a green to red scale); the ping keeps three steps that differ in lightness.
	inline ColorRGBA Highlight(const ColorRGBA &Classic) { return On() ? Palette().m_BrandSoft : Classic; }
	inline ColorRGBA GametypeText(const ColorRGBA &Classic) { return On() ? Palette().m_Muted : Classic; }
	inline ColorRGBA PingText(const ColorRGBA &Classic, int Latency)
	{
		if(!On())
			return Classic;
		return Latency <= 60 ? Palette().m_Ok : (Latency <= 150 ? Palette().m_Warn : Palette().m_Err);
	}

	// A button, input or box: the control fill with the corners of the glass look, a lighter top and a rim light
	inline void DrawControl(const CUIRect &Rect, const ColorRGBA &Classic, int Corners, float ClassicRounding)
	{
		if(!On())
		{
			Rect.Draw(Classic, Corners, ClassicRounding);
			return;
		}
		const ColorRGBA Fill = Control(Classic);
		const float Radius = std::min(std::max(ClassicRounding, KogStyle::Radius::Control), std::min(Rect.w, Rect.h) / 2.0f);
		const ColorRGBA Top = KogDraw::Lightened(Fill, IsLight() ? 0.0f : 0.10f);
		Rect.Draw4(Top, Top, Fill, Fill, Corners, Radius);
		if((Corners & IGraphics::CORNER_T) == IGraphics::CORNER_T && Rect.w > 2.0f * Radius)
		{
			const CUIRect Rim = {Rect.x + Radius, Rect.y, Rect.w - 2.0f * Radius, 1.0f};
			Rim.Draw(Layer(IsLight() ? 0.10f : 0.12f), IGraphics::CORNER_NONE, 0.0f);
		}
	}

	// The ring of the item that has the keyboard focus (a text field being edited): two units in the brand colour, inside the rectangle
	inline void DrawFocusRing(const CUIRect &Rect)
	{
		if(!On())
			return;
		const float W = KogStyle::Size::Focus;
		const ColorRGBA Ring = Palette().m_Brand;
		const CUIRect aEdges[4] = {
			{Rect.x, Rect.y, Rect.w, W},
			{Rect.x, Rect.y + Rect.h - W, Rect.w, W},
			{Rect.x, Rect.y + W, W, Rect.h - 2.0f * W},
			{Rect.x + Rect.w - W, Rect.y + W, W, Rect.h - 2.0f * W}};
		for(const CUIRect &Edge : aEdges)
			Edge.Draw(Ring, IGraphics::CORNER_NONE, 0.0f);
	}

	// The box of a popup (connecting, messages, quit): classic colour and radius, or one glass panel with a shadow
	inline void DrawPopupBox(const CUIRect &Rect, const ColorRGBA &Classic, float ClassicRadius)
	{
		if(!On())
		{
			Rect.Draw(Classic, IGraphics::CORNER_ALL, ClassicRadius);
			return;
		}
		KogDraw::Panel(Rect, {Palette().m_Panel2.WithAlpha(0.94f), &KogStyle::Elevation::FLOATING, KogStyle::Radius::Panel, IGraphics::CORNER_ALL, KogStyle::Elevation::GLASS_TOP_LIGHTEN});
	}

	// Header cells of lists (column titles): a quiet layer, the sorted column in the brand colour
	inline ColorRGBA GridHeader(const ColorRGBA &Classic, int Checked)
	{
		if(!On())
			return Classic;
		return Checked == 2 ? Palette().m_Brand.WithAlpha(0.55f) : Layer(0.16f);
	}

	// Handle of a scrollbar or slider: the legacy grey 0.8 to 1.0 becomes the muted text colour so it stays visible
	inline ColorRGBA Handle(const ColorRGBA &Classic)
	{
		return On() ? Palette().m_Muted.WithAlpha(Classic.r * 0.85f) : Classic;
	}

	// Box of a check box
	inline ColorRGBA CheckBox(bool Checked, float HoverMul)
	{
		if(!On())
			return ColorRGBA(1.0f, 1.0f, 1.0f, 0.25f * HoverMul);
		return Checked ? Palette().m_Brand.WithAlpha(std::min(1.0f, 0.55f * HoverMul + 0.2f)) : Layer(0.12f * HoverMul);
	}
	// The view of a menu page: the classic flat rectangle, or a glass panel with a shadow
	inline void DrawView(const CUIRect &Rect, const ColorRGBA &Classic, int Corners, float ClassicRadius)
	{
		if(!On())
		{
			Rect.Draw(Classic, Corners, ClassicRadius);
			return;
		}
		KogDraw::Panel(Rect, {Classic, &KogStyle::Elevation::RAISED, KogStyle::Radius::Panel, Corners, KogStyle::Elevation::GLASS_TOP_LIGHTEN});
	}

	// While it lives, the menus draw their text with the colours of the theme; the destructor puts the defaults back
	// so the game view, the HUD and the console keep their white text.
	class CMenuTextScope
	{
		ITextRender *m_pTextRender;
		ColorRGBA m_PreviousColor;
		ColorRGBA m_PreviousOutline;
		bool m_PreviousInMenus = false;

		void Set(ColorRGBA Color, ColorRGBA Outline)
		{
			m_pTextRender->SetDefaultTextColors(Color, Outline);
			m_pTextRender->TextColor(Color);
			m_pTextRender->TextOutlineColor(Outline);
		}

	public:
		explicit CMenuTextScope(ITextRender *pTextRender) :
			m_pTextRender(pTextRender),
			m_PreviousColor(pTextRender->DefaultTextColor()),
			m_PreviousOutline(pTextRender->DefaultTextOutlineColor())
		{
			m_PreviousInMenus = InMenus();
			InMenus() = true;
			Set(TextColor(), TextOutlineColor());
		}
		~CMenuTextScope()
		{
			InMenus() = m_PreviousInMenus;
			Set(m_PreviousColor, m_PreviousOutline);
		}
		CMenuTextScope(const CMenuTextScope &) = delete;
		CMenuTextScope &operator=(const CMenuTextScope &) = delete;
	};
	// Text with a colour of its own in the menus. A colour in SLabelProperties is multiplied with the default text colour, which
	// is dark in the light theme, so a bright colour cannot be reached that way. This sets the default for its lifetime instead.
	class CTextColor
	{
		ITextRender *m_pTextRender;
		ColorRGBA m_Color;
		ColorRGBA m_Outline;

	public:
		CTextColor(ITextRender *pTextRender, ColorRGBA Color) :
			m_pTextRender(pTextRender),
			m_Color(pTextRender->DefaultTextColor()),
			m_Outline(pTextRender->DefaultTextOutlineColor())
		{
			const float Luminance = 0.2126f * Color.r + 0.7152f * Color.g + 0.0722f * Color.b;
			Set(Color, Luminance > 0.5f ? ColorRGBA(0.0f, 0.0f, 0.0f, 0.3f * Color.a) : ColorRGBA(1.0f, 1.0f, 1.0f, 0.35f * Color.a));
		}
		~CTextColor() { Set(m_Color, m_Outline); }
		CTextColor(const CTextColor &) = delete;
		CTextColor &operator=(const CTextColor &) = delete;

	private:
		void Set(ColorRGBA Color, ColorRGBA Outline)
		{
			m_pTextRender->SetDefaultTextColors(Color, Outline);
			m_pTextRender->TextColor(Color);
			m_pTextRender->TextOutlineColor(Outline);
		}
	};
}

#endif
