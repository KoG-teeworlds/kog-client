#include <game/client/kog_themes.h>

#include <gtest/gtest.h>

using namespace KogThemes;
using KogStyle::ContrastRatio;
using KogStyle::ETheme;
using KogStyle::Over;

static const ColorRGBA WHITE(1.0f, 1.0f, 1.0f);
static const ColorRGBA BLACK(0.0f, 0.0f, 0.0f);

TEST(KogThemes, EveryLegacyNumberMapsToATheme)
{
	EXPECT_EQ(IndexOfSetting(0), -1); // classic: nothing applied
	EXPECT_EQ(IndexOfSetting(1), IndexOfId("base"));
	EXPECT_EQ(IndexOfSetting(2), IndexOfId("light"));
	EXPECT_EQ(IndexOfSetting(3), IndexOfId("glass"));
	EXPECT_EQ(IndexOfSetting(4), IndexOfId("high-contrast"));
	EXPECT_EQ(IndexOfSetting(5), -1);
	EXPECT_EQ(IndexOfSetting(-1), -1);
	EXPECT_EQ(KogThemeData::THEMES[KogThemeData::DEFAULT].m_pId[0], 'g'); // glass
}

TEST(KogThemes, EveryThemeKeepsItsTextReadableOnItsSurfaces)
{
	for(const KogThemeData::STheme &T : KogThemeData::THEMES)
	{
		const KogStyle::SPalette P = FromData(T);
		const bool High = T.m_Kind == KogThemeData::EKind::HIGH_CONTRAST;
		const float Text = High ? 7.0f : 4.5f;
		// the worst thing behind a translucent panel: white behind a dark one, black behind a light one
		const ColorRGBA Backing = T.m_Kind == KogThemeData::EKind::LIGHT ? BLACK : WHITE;
		for(const ColorRGBA &Surface : {P.m_Bg, Over(P.m_Panel, Backing), Over(P.m_Panel2, Backing)})
			EXPECT_GE(ContrastRatio(P.m_Fg, Surface), Text) << T.m_pId;
		// secondary text is judged on the page and on a panel over the menu backdrop (a white map behind a panel is the worst case for text of full strength only)
		for(const ColorRGBA &Surface : {P.m_Bg, Over(P.m_Panel, P.m_Backdrop), Over(P.m_Panel2, P.m_Backdrop)})
			EXPECT_GE(ContrastRatio(P.m_Muted, Surface), Text) << T.m_pId;
		for(const ColorRGBA &Surface : {P.m_Bg, Over(P.m_Panel, P.m_Bg), Over(P.m_Panel2, P.m_Bg)})
		{
			EXPECT_GE(ContrastRatio(P.m_Faint, Surface), Text) << T.m_pId;
			EXPECT_GE(ContrastRatio(P.m_Accent, Surface), 3.0f) << T.m_pId; // the focus ring
			EXPECT_GE(ContrastRatio(P.m_Control, Surface), 3.0f) << T.m_pId;
		}
		EXPECT_GE(ContrastRatio(P.m_OnBrand, P.m_Brand), Text) << T.m_pId;
	}
}

TEST(KogThemes, SeasonWindowsFollowTheData)
{
	EXPECT_EQ(SeasonAt(615), -1);
	EXPECT_EQ(SeasonAt(1024), IndexOfId("halloween"));
	EXPECT_EQ(SeasonAt(1031), IndexOfId("halloween"));
	EXPECT_EQ(SeasonAt(1101), -1);
	EXPECT_EQ(SeasonAt(1119), IndexOfId("birthday"));
	EXPECT_EQ(SeasonAt(1212), IndexOfId("christmas"));
	EXPECT_EQ(SeasonAt(1230), IndexOfId("christmas"));
	EXPECT_EQ(SeasonAt(1231), IndexOfId("newyear"));
	EXPECT_EQ(SeasonAt(101), IndexOfId("newyear")); // the window runs over the new year
	EXPECT_EQ(SeasonAt(102), -1);
}

TEST(KogThemes, DateFromUnixTime)
{
	EXPECT_EQ(MonthDayFromUnix(0), 101);
	EXPECT_EQ(MonthDayFromUnix(1796947200), 1211); // 2026-12-11 00:00 UTC
	EXPECT_EQ(MonthDayFromUnix(1796947200 + 86400), 1212);
	EXPECT_EQ(MonthDayFromUnix(1782864000 - 1), 630); // 2026-06-30 23:59:59
	EXPECT_EQ(MonthDayFromUnix(1782864000), 701);
	EXPECT_EQ(MonthDayFromUnix(951782400), 229); // 2000-02-29 (a leap day)
}

TEST(KogThemes, SeasonSetting)
{
	EXPECT_EQ(SeasonFromSetting("auto", 1215), IndexOfId("christmas"));
	EXPECT_EQ(SeasonFromSetting("auto", 615), -1);
	EXPECT_EQ(SeasonFromSetting("off", 1215), -1);
	EXPECT_EQ(SeasonFromSetting("pin:halloween", 615), IndexOfId("halloween"));
	EXPECT_EQ(SeasonFromSetting("pin:base", 615), -1); // not a season
	EXPECT_EQ(SeasonFromSetting("pin:nope", 615), -1);
	EXPECT_EQ(SeasonFromSetting("", 1215), -1);
	EXPECT_EQ(SeasonFromSetting("christmas", 1215), -1);
}

TEST(KogThemes, UiV2SwitchFollowsTheChannelOnlyWhenAuto)
{
	EXPECT_TRUE(ResolveUiV2(-1, true));
	EXPECT_FALSE(ResolveUiV2(-1, false));
	EXPECT_FALSE(ResolveUiV2(0, true));
	EXPECT_TRUE(ResolveUiV2(1, false));
}

TEST(KogThemes, SeasonOverDarkTakesSurfacesOverGlassOnlyAccents)
{
	const int Christmas = IndexOfId("christmas");
	const KogStyle::SPalette Plain = Compose(ETheme::DARK, -1);
	const KogStyle::SPalette Dark = Compose(ETheme::DARK, Christmas);
	EXPECT_NE(Dark.m_Bg.r, Plain.m_Bg.r);
	EXPECT_EQ(Dark.m_Fg.r, Plain.m_Fg.r); // text stays the website's
	const KogStyle::SPalette Glass = Compose(ETheme::GLASS, -1);
	const KogStyle::SPalette GlassSeason = Compose(ETheme::GLASS, Christmas);
	EXPECT_EQ(GlassSeason.m_Bg.r, Glass.m_Bg.r);
	EXPECT_NE(GlassSeason.m_Brand.g, Glass.m_Brand.g);
	// light and high contrast ignore a season
	const KogStyle::SPalette Light = Compose(ETheme::LIGHT, -1);
	EXPECT_EQ(Compose(ETheme::LIGHT, Christmas).m_Brand.r, Light.m_Brand.r);
	EXPECT_EQ(Compose(ETheme::HIGH_CONTRAST, Christmas).m_Bg.r, 0.0f);
	// classic has no palette
	EXPECT_EQ(Compose(ETheme::CLASSIC, Christmas).m_Fg.a, 0.0f);
}

TEST(KogThemes, EveryComposedPaletteStaysReadable)
{
	for(const ETheme Theme : {ETheme::DARK, ETheme::GLASS})
	{
		for(int Season = 0; Season < KogThemeData::NUM_THEMES; Season++)
		{
			if(KogThemeData::THEMES[Season].m_SeasonFrom == 0)
				continue;
			const KogStyle::SPalette P = Compose(Theme, Season);
			EXPECT_GE(ContrastRatio(P.m_Fg, Over(P.m_Panel, WHITE)), 4.5f) << KogThemeData::THEMES[Season].m_pId;
			EXPECT_GE(ContrastRatio(P.m_BrandSoft, P.m_Bg), 4.5f) << KogThemeData::THEMES[Season].m_pId;
			EXPECT_GE(ContrastRatio(P.m_OnBrand, P.m_Brand), 4.5f) << KogThemeData::THEMES[Season].m_pId;
			EXPECT_GE(ContrastRatio(P.m_Accent, P.m_Bg), 3.0f) << KogThemeData::THEMES[Season].m_pId;
		}
	}
}

TEST(KogThemes, EaseInOutIsBoundedAndSymmetric)
{
	EXPECT_FLOAT_EQ(KogStyle::EaseInOutCubic(0.0f), 0.0f);
	EXPECT_FLOAT_EQ(KogStyle::EaseInOutCubic(1.0f), 1.0f);
	EXPECT_NEAR(KogStyle::EaseInOutCubic(0.5f), 0.5f, 1e-6f);
	EXPECT_FLOAT_EQ(KogStyle::EaseInOutCubic(-3.0f), 0.0f);
	EXPECT_FLOAT_EQ(KogStyle::EaseInOutCubic(7.0f), 1.0f);
}
