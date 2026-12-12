#ifndef ENGINE_CLIENT_KOG_POLICY_FETCH_H
#define ENGINE_CLIENT_KOG_POLICY_FETCH_H

#include <engine/shared/kog_policy_doc.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class IHttp;
class IHttpRequest;
class IStorage;

// Fetches the signed client policy of this channel (protocol docs/CLIENT-POLICY.md) and keeps the last record that verified. It has its
// own code and shares nothing with the updater, so a flaw in the updater cannot keep a lock from being read. Nothing here ever blocks the
// client: a fetch or a verification that fails only means that the record stays as it was.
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
	int64_t Seq() const { return m_HaveRecord ? m_Record.m_Policy.m_Seq : -1; }
	// The notice of an infrastructure incident, or none
	KogPolicyDoc::SNotice Notice() const;
	// What the policy says about this build
	KogPolicy::EDecision Decision() const;
	// The lockdown says that the updater must not run
	bool UpdaterDisabled() const;
	const KogPolicy::SPolicy *Policy() const { return m_HaveRecord ? &m_Record.m_Policy : nullptr; }
	// True once after a new record was taken in
	bool TakeChanged();

private:
	enum
	{
		MAX_URLS = 2,
	};
	void StartFetch();
	void StartAttempt();
	// 0: nothing to say (not modified); 1: a new record; -1: refused
	int Accept(const char *pBody, size_t Length, int64_t Now, bool FromCache);
	void LoadCache();
	void SaveCache(const char *pBody, size_t Length, int64_t Now);
	void SaveSeq();
	std::vector<std::vector<uint8_t>> RootKeys() const;

	IStorage *m_pStorage = nullptr;
	IHttp *m_pHttp = nullptr;
	std::shared_ptr<IHttpRequest> m_pRequest;
	std::string m_aUrls[MAX_URLS];
	int m_Attempt = 0;
	int64_t m_FirstFetchAt = 0; // unix seconds, 0: not scheduled
	int64_t m_LastStart = 0;
	int64_t m_LastModified = 0; // the Last-Modified of the held document, for If-Modified-Since
	int64_t m_HighestSeq = -1; // the highest seq ever taken in: a lower one is a rollback, even if the cache is lost
	bool m_HaveRecord = false;
	KogPolicyDoc::SRecord m_Record;
	bool m_Changed = false;
};

#endif
