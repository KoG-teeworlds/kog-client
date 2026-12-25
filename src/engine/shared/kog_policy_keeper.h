#ifndef ENGINE_SHARED_KOG_POLICY_KEEPER_H
#define ENGINE_SHARED_KOG_POLICY_KEEPER_H

#include <engine/shared/kog_policy_doc.h>

#include <cstdint>
#include <string>
#include <vector>

// What the client keeps of the signed policy, apart from how it is fetched: the held record, the highest seq ever taken in, when to ask
// and which address to try next. No network, no file, no clock: the caller passes the time and what was read, and writes what the keeper
// hands back. So the fetch (CKogPolicyFetch) is thin and this is what the tests drive.
//
// Nothing here ever blocks the client: an answer that fails, does not verify or is older than what is held leaves the record as it was.
class CKogPolicyKeeper
{
public:
	static constexpr int64_t MAX_SEQ = int64_t(1) << 53;

	struct SRoot
	{
		uint8_t m_aKey[KogPolicyDoc::KEY_SIZE] = {};
	};

	struct SConfig
	{
		std::vector<SRoot> m_vRoots; // the pinned roots of the channel; none: nothing is taken in
		std::string m_Channel; // the channel of this client: a record of another channel is refused
		int m_NumUrls = 2; // the first address, then the mirror, only after a failure
		int64_t m_MinSecondsBetweenFetches = 60;
		// The most that a record may rise above the highest one held in one step, 0: no limit. A jump that large is more likely a
		// mistake or an attack than a release: it would lock out every later record, the emergency lockdown too. It applies only when
		// a seq is held: on a first install the signature is the trust anchor and the first record sets the seq (up to MAX_SEQ).
		int64_t m_MaxSeqJump = 1000;
	};

	enum class EOutcome
	{
		KEEP, // nothing new: not modified, or a record that is the same or older than the held one
		TAKEN, // a new record was taken in: write CacheText() and SeqText()
		TRY_NEXT, // failed; ask the next address
		GIVE_UP, // failed and there is no next address
	};

	explicit CKogPolicyKeeper(const SConfig &Config) :
		m_Config(Config) {}

	// What was written before. A cache that does not verify is dropped, the seq file alone keeps the rollback guard.
	void LoadSeq(const char *pText);
	void LoadCache(const char *pText, size_t Length);

	// The first fetch of a run: Now plus a delay that the caller drew at random
	void ScheduleFirstFetch(int64_t Now, int64_t DelaySeconds) { m_FirstFetchAt = Now + DelaySeconds; }
	// True once when the first fetch is due. Only that, and a hint: there is no timer.
	bool TakeFirstFetchDue(int64_t Now);
	// A server or the master list names the newest seq it knows. True when that is a reason to fetch (higher than the highest held)
	bool WantsFetchFor(int64_t Seq) const;
	// Starts a fetch if the last one was not too recent. Resets the address to the first.
	bool Begin(int64_t Now);
	int Attempt() const { return m_Attempt; }

	// Status 0: no answer (network, timeout, too big). The body is what was read, whatever the status.
	EOutcome OnResponse(int Status, const char *pBody, size_t Length, int64_t Now);

	bool HasRecord() const { return m_HaveRecord; }
	const KogPolicyDoc::SRecord &Record() const { return m_Record; }
	int64_t HighestSeq() const { return m_HighestSeq; }
	// The record it came with, the time it was taken in and when the document was last modified
	int64_t TakenAt() const { return m_TakenAt; }
	std::string SeqText() const;
	// The first line is the time it was taken in, the rest is the document as served
	const std::string &CacheText() const { return m_CacheText; }
	bool TakeChanged();

private:
	enum class ETaken
	{
		NO,
		YES,
		STALE,
	};
	ETaken Accept(const char *pBody, size_t Length, int64_t Now, bool FromCache);

	SConfig m_Config;
	int m_Attempt = 0;
	int64_t m_FirstFetchAt = 0;
	int64_t m_LastStart = 0;
	int64_t m_HighestSeq = -1;
	int64_t m_TakenAt = 0;
	bool m_HaveRecord = false;
	bool m_Changed = false;
	KogPolicyDoc::SRecord m_Record;
	std::string m_CacheText;
};

#endif
