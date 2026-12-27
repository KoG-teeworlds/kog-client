#ifndef GAME_CLIENT_COMPONENTS_KOG_KOG_CLIENT_PASS_H
#define GAME_CLIENT_COMPONENTS_KOG_KOG_CLIENT_PASS_H

#include <engine/http.h>

#include <game/client/component.h>

#include <memory>

// Learns whether this install key holds a client pass (docs/CLIENT-PASS.md). One signed question to the account server on the first frame
// and after the key changes or the setting is turned on, only while cl_kog_client_pass is on and the key can sign. It never repeats on a timer. The answer
// is a hint for the hello: the game server still asks for the key proof.
class CKogClientPass : public CComponent
{
	std::shared_ptr<IHttpRequest> m_pRequest;
	int64_t m_ExpiresAt = 0;
	bool m_Wanted = false; // the setting as seen at the last frame

	void Ask();
	void Finish();
	void Clear();
	bool BaseHost(char *pHost, size_t HostSize, char *pBase, size_t BaseSize) const;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnShutdown() override { Clear(); }
	void OnRender() override;

	// The key was made, unlocked, replaced or removed: forget the answer and ask again if it is wanted
	void OnKeyChanged();
	// An active pass is known and has not ended yet
	bool Holds() const;
};

#endif
