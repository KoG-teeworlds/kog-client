#ifndef GAME_CLIENT_KOG_THEMES_H
#define GAME_CLIENT_KOG_THEMES_H

#include "kog_style.h"
#include "kog_theme_data.h"

#include <cstdint>

// The palettes of the v2 look, made from the shared theme data (kog_theme_data.h, generated from themes/themes.json of the protocol
// repository, see docs/UI-DESIGN.md section 10). Pure functions, no configuration is read here, so they can be tested.
namespace KogThemes
{
	constexpr bool SameText(const char *pA, const char *pB)
	{
		while(*pA != '\0' && *pA == *pB)
		{
			pA++;
			pB++;
		}
		return *pA == *pB;
	}

	// The index of a theme id in KogThemeData::THEMES, or -1
	constexpr int IndexOfId(const char *pId)
	{
		for(int i = 0; i < KogThemeData::NUM_THEMES; i++)
		{
			if(SameText(KogThemeData::THEMES[i].m_pId, pId))
				return i;
		}
		return -1;
	}

	constexpr KogStyle::SPalette FromData(const KogThemeData::STheme &T)
	{
		KogStyle::SPalette P{};
		P.m_Bg = ColorRGBA(T.m_Bg);
		P.m_Backdrop = ColorRGBA(T.m_Backdrop);
		P.m_Panel = ColorRGBA(T.m_Surface).WithAlpha(T.m_PanelAlpha);
		P.m_Panel2 = ColorRGBA(T.m_Surface2).WithAlpha(T.m_Panel2Alpha);
		P.m_Line = ColorRGBA(T.m_Line);
		P.m_Fg = ColorRGBA(T.m_Fg);
		P.m_Muted = ColorRGBA(T.m_Muted);
		P.m_Brand = ColorRGBA(T.m_Brand);
		P.m_BrandSoft = ColorRGBA(T.m_BrandSoft);
		P.m_OnBrand = ColorRGBA(T.m_OnBrand);
		P.m_Ok = ColorRGBA(T.m_Ok);
		P.m_Warn = ColorRGBA(T.m_Warn);
		P.m_Err = ColorRGBA(T.m_Danger);
		P.m_Panel3 = ColorRGBA(T.m_Surface3).WithAlpha(T.m_Panel2Alpha < 1.0f ? 0.94f : 1.0f);
		P.m_Faint = ColorRGBA(T.m_Faint);
		P.m_Accent = ColorRGBA(T.m_Accent);
		P.m_Info = ColorRGBA(T.m_Info);
		P.m_Control = ColorRGBA(T.m_Control);
		return P;
	}

	// The theme of the setting cl_kog_theme (0 to 4): an index into the data, or -1 for classic and for anything unknown
	constexpr int IndexOfSetting(int Setting)
	{
		return Setting >= 0 && Setting < (int)(sizeof(KogThemeData::LEGACY) / sizeof(KogThemeData::LEGACY[0])) ? KogThemeData::LEGACY[Setting] : -1;
	}

	// Month and day of a Unix time (UTC), as month * 100 + day
	constexpr int MonthDayFromUnix(int64_t Seconds)
	{
		const int64_t Days = (Seconds >= 0 ? Seconds : Seconds - 86399) / 86400;
		const int64_t Z = Days + 719468;
		const int64_t Era = (Z >= 0 ? Z : Z - 146096) / 146097;
		const int64_t DayOfEra = Z - Era * 146097;
		const int64_t YearOfEra = (DayOfEra - DayOfEra / 1460 + DayOfEra / 36524 - DayOfEra / 146096) / 365;
		const int64_t DayOfYear = DayOfEra - (365 * YearOfEra + YearOfEra / 4 - YearOfEra / 100);
		const int64_t MonthIndex = (5 * DayOfYear + 2) / 153;
		const int Day = (int)(DayOfYear - (153 * MonthIndex + 2) / 5 + 1);
		const int Month = (int)(MonthIndex < 10 ? MonthIndex + 3 : MonthIndex - 9);
		return Month * 100 + Day;
	}

	// Whether a day is inside a window (inclusive); a window may run over the new year
	constexpr bool InWindow(int From, int To, int MonthDay)
	{
		return From <= To ? (MonthDay >= From && MonthDay <= To) : (MonthDay >= From || MonthDay <= To);
	}

	// The season whose window holds the day, the first in the data, or -1
	constexpr int SeasonAt(int MonthDay)
	{
		for(int i = 0; i < KogThemeData::NUM_THEMES; i++)
		{
			const KogThemeData::STheme &T = KogThemeData::THEMES[i];
			if(T.m_SeasonFrom != 0 && InWindow(T.m_SeasonFrom, T.m_SeasonTo, MonthDay))
				return i;
		}
		return -1;
	}

	// cl_kog_theme_season: "auto" follows the dates, "off" none, "pin:<id>" always that season. Anything else is "off".
	constexpr int SeasonFromSetting(const char *pSetting, int MonthDay)
	{
		if(SameText(pSetting, "auto"))
			return SeasonAt(MonthDay);
		if(pSetting[0] == 'p' && pSetting[1] == 'i' && pSetting[2] == 'n' && pSetting[3] == ':')
		{
			const int Index = IndexOfId(pSetting + 4);
			return Index >= 0 && KogThemeData::THEMES[Index].m_SeasonFrom != 0 ? Index : -1;
		}
		return -1;
	}

	// cl_kog_ui_v2: -1 follows the channel (on for canary and dev builds), 0 off, 1 on
	constexpr bool ResolveUiV2(int Setting, bool PrereleaseChannel)
	{
		return Setting < 0 ? PrereleaseChannel : Setting != 0;
	}

	// The palette of a chosen theme with a season on top. A season takes over the surfaces and the accent colours of the dark theme
	// (as on the website); on glass it only takes the brand and accent colours, so the glass keeps its look; light and high contrast
	// ignore it. Season is an index into the data or -1.
	constexpr KogStyle::SPalette Compose(KogStyle::ETheme Theme, int Season)
	{
		const int Base = IndexOfSetting((int)Theme);
		if(Base < 0)
			return KogStyle::SPalette{};
		KogStyle::SPalette P = FromData(KogThemeData::THEMES[Base]);
		if(Season < 0 || (Theme != KogStyle::ETheme::DARK && Theme != KogStyle::ETheme::GLASS))
			return P;
		const KogThemeData::STheme &S = KogThemeData::THEMES[Season];
		if(Theme == KogStyle::ETheme::DARK)
			return FromData(S);
		P.m_Brand = ColorRGBA(S.m_Brand);
		P.m_BrandSoft = ColorRGBA(S.m_BrandSoft);
		P.m_Accent = ColorRGBA(S.m_Accent);
		P.m_OnBrand = ColorRGBA(S.m_OnBrand);
		return P;
	}
}

#endif
