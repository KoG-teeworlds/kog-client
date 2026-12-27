#ifndef GAME_CLIENT_COMPONENTS_KOG_KOG_HELLO_H
#define GAME_CLIENT_COMPONENTS_KOG_KOG_HELLO_H

#include <engine/console.h>
#include <engine/shared/kog_attest.h>
#include <engine/shared/kog_hello.h>
#include <engine/shared/kog_install_info.h>

#include <game/client/component.h>

// Says hello to KoG servers and keeps what both sides agreed to use, see docs/KOG-HELLO.md
class CKogHello : public CComponent
{
	static void ConKogVersion(IConsole::IResult *pResult, void *pUserData);
	static void ConKogCaps(IConsole::IResult *pResult, void *pUserData);
	static void ConKogShareIdReset(IConsole::IResult *pResult, void *pUserData);
	static void ConKogShareInfoShow(IConsole::IResult *pResult, void *pUserData);

	uint32_t m_Offered = 0;
	uint32_t m_Negotiated = 0;
	bool m_Sent = false;
	bool m_Answered = false;
	uint8_t m_aHelloHash[KogAttest::HASH_SIZE] = {};

	KogInstallInfo::SInstallId m_ShareId;
	bool m_HaveShareId = false;
	bool m_InfoSent = false;

	bool m_HoldsPass = false;
	bool m_HaveKeyId = false;
	uint8_t m_aKeyId[KogHello::KEY_ID_SIZE] = {};
	bool LoadKeyId();

	KogInstallInfo::SMessage BuildInstallInfo() const;
	void EvaluateInstallInfo();
	void SendInstallInfo();

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnConsoleInit() override;
	void OnStateChange(int NewState, int OldState) override;

	// What this client can do right now: the features that are on in the settings and have what they need
	uint32_t Offer() const;
	// Called when the connection to a server starts (after the version report). Fills the hello and returns true if
	// it is to be sent; false: send nothing, the connection stays a stock one.
	bool MakeHello(class CAbstractPacker *pPacker);
	// The answer of the server. Ignored unless a hello was sent on this connection, and only the first.
	void OnServerHello(class CUnpacker *pUnpacker);

	// The capabilities that both sides have for this connection. 0 until the server has answered.
	uint32_t Negotiated() const { return m_Negotiated; }
	// SHA-256 of the fields of the hello sent on this connection, the attestation signs it. False: no hello was sent.
	bool HelloHash(uint8_t (&aHash)[KogAttest::HASH_SIZE]) const;
	bool Has(EKogCap Cap) const { return KogHello::Has(m_Negotiated, Cap); }

	// Whether the account holds a client pass. Nothing sets it yet: until the client learns it (kog-client#151) the key
	// id is never announced.
	void SetHoldsPass(bool HoldsPass) { m_HoldsPass = HoldsPass; }

	// The player answered the one-time question about sharing the install ID.
	void OnShareAnswered(bool Share);
	// Replaces the install ID (always allowed); the server sees a new install afterwards.
	bool ResetShareId();
};

#endif
