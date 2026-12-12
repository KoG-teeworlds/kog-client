#ifndef GAME_CLIENT_COMPONENTS_KOG_KOG_PUZZLE_H
#define GAME_CLIENT_COMPONENTS_KOG_KOG_PUZZLE_H

#include <engine/shared/kog_puzzle.h>

#include <game/client/component.h>

#include <atomic>

// Solves the small puzzle that a KoG server may send while it is under pressure (kog-puzzle@kog.tw, docs/protocol/connect-puzzle.md
// of the server). One hash loop on one thread, never more than difficulty 24 and five seconds, then the answer is sent from
// the main thread. Only after the capability puzzle was agreed.
class CKogPuzzle : public CComponent
{
	KogPuzzle::SChallenge m_Challenge;
	KogPuzzle::SSenderBytes m_Sender;
	uint64_t m_Counter = 0;
	void *m_pThread = nullptr;
	bool m_Started = false;
	bool m_Sent = false;
	// the worker stops when this is set, and sets m_Done when it ends
	std::atomic<bool> m_Cancel{false};
	std::atomic<bool> m_Done{false};
	std::atomic<bool> m_Solved{false};
	int64_t m_StartedAt = 0;

	static void Work(void *pUser);
	void Stop();

public:
	~CKogPuzzle() override { Stop(); }
	int Sizeof() const override { return sizeof(*this); }
	void OnStateChange(int NewState, int OldState) override;
	void OnUpdate() override;

	// The message kog-puzzle of the main connection
	void OnChallenge(class CUnpacker *pUnpacker);

	// How long the work took and whether the answer went out, for the console and the tests
	bool Sent() const { return m_Sent; }
};

#endif
