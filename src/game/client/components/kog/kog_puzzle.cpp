#include "kog_puzzle.h"

#include <base/thread.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/shared/config.h>
#include <engine/shared/packer.h>

#include <game/client/gameclient.h>

namespace {
// the client gives up on a puzzle after this long, whatever the server asked
constexpr int64_t MAX_SECONDS = 5;
// the worker looks at the stop flag this often
constexpr uint64_t BATCH = 1 << 14;
}

void CKogPuzzle::Work(void *pUser)
{
	CKogPuzzle *pThis = static_cast<CKogPuzzle *>(pUser);
	const int64_t Deadline = pThis->m_StartedAt + MAX_SECONDS * time_freq();
	for(uint64_t First = 0; !pThis->m_Cancel.load() && time_get() <= Deadline; First += BATCH)
	{
		for(uint64_t Counter = First; Counter < First + BATCH; Counter++)
		{
			if(KogPuzzle::Work(pThis->m_Sender.View(), pThis->m_Challenge, Counter))
			{
				pThis->m_Counter = Counter;
				pThis->m_Solved.store(true);
				pThis->m_Done.store(true);
				return;
			}
		}
	}
	pThis->m_Done.store(true);
}

void CKogPuzzle::Stop()
{
	if(m_pThread != nullptr)
	{
		m_Cancel.store(true);
		thread_wait(m_pThread);
		m_pThread = nullptr;
	}
}

void CKogPuzzle::OnStateChange(int NewState, int OldState)
{
	if(NewState == IClient::STATE_OFFLINE || NewState == IClient::STATE_CONNECTING)
	{
		Stop();
		m_Started = false;
		m_Sent = false;
		m_Cancel.store(false);
		m_Done.store(false);
		m_Solved.store(false);
	}
}

void CKogPuzzle::OnChallenge(CUnpacker *pUnpacker)
{
	// one challenge per connection, only if it was agreed and the switch is on
	if(m_Started || !g_Config.m_ClKogPuzzle || !GameClient()->m_KogHello.Has(EKogCap::PUZZLE))
		return;
	m_Started = true;
	const unsigned char *pData = pUnpacker->GetRaw(KogPuzzle::CHALLENGE_WIRE_SIZE);
	if(pUnpacker->Error() || pData == nullptr || !KogPuzzle::UnpackChallenge(pData, KogPuzzle::CHALLENGE_WIRE_SIZE, &m_Challenge, &m_Sender))
		return;
	// a server that asks for more than this is not obeyed, and a difficulty of 0 is nothing to do
	if(m_Challenge.m_Difficulty == 0 || m_Challenge.m_Difficulty > KogPuzzle::MAX_DIFFICULTY_CLIENT)
		return;
	m_StartedAt = time_get();
	m_pThread = thread_init(Work, this, "kog puzzle");
}

void CKogPuzzle::OnUpdate()
{
	// the worker ends by itself; this only picks up its result once, no waiting
	if(m_pThread == nullptr || !m_Done.load())
		return;
	Stop();
	if(m_Solved.load() && !m_Sent)
	{
		unsigned char aWire[KogPuzzle::SOLUTION_WIRE_SIZE];
		KogPuzzle::PackSolution(m_Challenge, m_Sender.View(), m_Counter, aWire);
		Client()->KogSendPuzzleSolution(aWire, sizeof(aWire));
		m_Sent = true;
	}
}
