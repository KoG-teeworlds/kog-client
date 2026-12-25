#ifndef GAME_CLIENT_COMPONENTS_KOG_KOG_INSTALL_PROOF_H
#define GAME_CLIENT_COMPONENTS_KOG_KOG_INSTALL_PROOF_H

#include <engine/console.h>
#include <engine/shared/kog_install_proof.h>

#include <game/client/component.h>

// Answers the install proof challenge of a KoG server with the install key, only if the player turned kog_install_proof on
// and the server agreed to install_proof, see docs/INSTALL-PROOF.md
class CKogInstallProof : public CComponent
{
	static void ConKogInstallProofReset(IConsole::IResult *pResult, void *pUserData);

	KogInstallProof::CJoin m_Join;

	void KeyPath(char *pBuf, size_t Size) const;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnStateChange(int NewState, int OldState) override;

	// The message kog-install-proof-challenge of the main connection
	void OnChallenge(class CUnpacker *pUnpacker);
};

#endif
