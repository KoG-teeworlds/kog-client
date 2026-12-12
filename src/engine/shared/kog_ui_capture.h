#ifndef ENGINE_SHARED_KOG_UI_CAPTURE_H
#define ENGINE_SHARED_KOG_UI_CAPTURE_H

#include <cstring>
#include <string_view>

// Only for the CI job that takes pictures of the menus (docs/UI-DESIGN.md section 8, -DKOG_UI_CAPTURE=ON): the text renderer
// tells this tap about every text it is asked to lay out, so that a capture scene can prove that a secret never reaches
// the screen in streamer mode. In a normal build the macro is empty and nothing of this exists.
#if defined(KOG_UI_CAPTURE)
namespace KogUiCapture
{
	struct STap
	{
		char m_aNeedle[64] = "";
		bool m_Seen = false;
		// The last texts laid out, for the report of a scene whose check failed (what was on the screen instead)
		static constexpr int NUM_SAMPLES = 24;
		int m_Count = 0;
		char m_aaSamples[NUM_SAMPLES][48] = {};
	};

	inline STap &Tap()
	{
		static STap s_Tap;
		return s_Tap;
	}

	inline void NoteText(const char *pText, int Length)
	{
		STap &Tap = KogUiCapture::Tap();
		if(Tap.m_aNeedle[0] == '\0' || pText == nullptr)
			return;
		const std::string_view Text = Length < 0 ? std::string_view(pText) : std::string_view(pText, (size_t)Length);
		char *pSample = Tap.m_aaSamples[Tap.m_Count++ % STap::NUM_SAMPLES];
		const size_t Copied = Text.size() < sizeof(Tap.m_aaSamples[0]) - 1 ? Text.size() : sizeof(Tap.m_aaSamples[0]) - 1;
		std::memcpy(pSample, Text.data(), Copied);
		pSample[Copied] = '\0';
		if(Tap.m_Seen)
			return;
		if(Text.find(Tap.m_aNeedle) != std::string_view::npos)
			Tap.m_Seen = true;
	}
}
#define KOG_UI_CAPTURE_NOTE_TEXT(pText, Length) KogUiCapture::NoteText((pText), (Length))
#else
#define KOG_UI_CAPTURE_NOTE_TEXT(pText, Length) ((void)0)
#endif

#endif
