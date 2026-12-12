#ifndef ENGINE_CLIENT_KOG_POLICY_FETCH_H
#define ENGINE_CLIENT_KOG_POLICY_FETCH_H

#include <engine/shared/kog_policy_keeper.h>

#include <cstdint>
#include <memory>
#include <string>

class IConsole;
class IHttp;
class IHttpRequest;
class IStorage;

// Fetches the signed client policy of this channel (protocol docs/CLIENT-POLICY.md) and keeps the last record that verified. It has its
// own code and shares nothing with the updater, so a flaw in the updater cannot keep a lock from being read. Nothing here ever blocks the
// client: a fetch or a verification that fails only means that the record stays as it was. What is kept and decided is CKogPolicyKeeper
// (tested without a network); this class only asks, writes the files and reads them back.
//
// One fetch at start (after a small random delay, so that clients do not all come at once) and one when a server or the master list
// says that a higher record exists (NoteSeq); no timer. The answer is read with If-Modified-Since, at most 8 KiB, no redirects.
class CKogPolicyFetch
{
public:
	void Init(IStorage *pStorage, IHttp *pHttp);
	void Shutdown();
	// Call every frame: starts the delayed first fetch, and takes in a finished one
	void Update();
	// A server or the master list names the seq of the newest record it knows. A higher number than the held one asks for a fetch.
	void NoteSeq(int64_t Seq);

	// cl_kog_policy is on and the channel has a pinned root
	bool Enabled() const;
	int64_t Seq() const { return m_pKeeper != nullptr && m_pKeeper->HasRecord() ? m_pKeeper->Record().m_Policy.m_Seq : -1; }
	// The notice of an infrastructure incident, or none
	KogPolicyDoc::SNotice Notice() const;
	// What the policy says about this build
	KogPolicy::EDecision Decision() const;
	// The lockdown says that the updater must not run
	bool UpdaterDisabled() const;
	const CKogPolicyKeeper *Keeper() const { return m_pKeeper.get(); }
	// What is held, in plain lines for the console command kog_policy (read only: it changes nothing and asks for nothing)
	void PrintStatus(IConsole *pConsole) const;
	// True once after a new record was taken in
	bool TakeChanged() { return m_pKeeper != nullptr && m_pKeeper->TakeChanged(); }

private:
	void StartFetch();
	void StartAttempt();
	void WriteFiles();

	IStorage *m_pStorage = nullptr;
	IHttp *m_pHttp = nullptr;
	std::shared_ptr<IHttpRequest> m_pRequest;
	std::string m_aUrls[2];
	std::unique_ptr<CKogPolicyKeeper> m_pKeeper;
	int64_t m_LastModified = 0; // the Last-Modified of the held document, for If-Modified-Since
	enum class ESource
	{
		NONE,
		CACHE,
		PRIMARY,
		MIRROR,
	};
	ESource m_Source = ESource::NONE;
};

#endif
