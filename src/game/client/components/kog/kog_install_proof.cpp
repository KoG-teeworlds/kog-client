#include "kog_install_proof.h"

#include <base/str.h>

#include <engine/client.h>
#include <engine/shared/config.h>
#include <engine/shared/kog_install_key.h>
#include <engine/shared/kog_login.h>
#include <engine/storage.h>

#include <game/client/gameclient.h>

void CKogInstallProof::KeyPath(char *pBuf, size_t Size) const
{
	Storage()->GetCompletePath(IStorage::TYPE_SAVE, KogInstallKey::FILENAME, pBuf, Size);
}

void CKogInstallProof::ConKogInstallProofReset(IConsole::IResult *pResult, void *pUserData)
{
	CKogInstallProof *pThis = static_cast<CKogInstallProof *>(pUserData);
	char aPath[IO_MAX_PATH_LENGTH];
	pThis->KeyPath(aPath, sizeof(aPath));
	pThis->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "kog",
		KogInstallKey::Remove(aPath) ? "The install key was deleted. A new one is made if you answer a proof again; servers see a new install." : "The install key could not be deleted.");
}

void CKogInstallProof::OnConsoleInit()
{
	Console()->Register("kog_install_proof_reset", "", CFGFLAG_CLIENT, ConKogInstallProofReset, this, "Delete the install key; servers see a new install afterwards");
}

void CKogInstallProof::OnStateChange(int NewState, int OldState)
{
	if(NewState == IClient::STATE_OFFLINE || NewState == IClient::STATE_CONNECTING)
	{
		m_Join.Reset();
	}
}

void CKogInstallProof::OnChallenge(CUnpacker *pUnpacker)
{
	// the switch is checked first: with it off nothing of the message is read and no key is made
	if(!g_Config.m_KogInstallProof)
		return;
	KogInstallProof::SChallenge Challenge;
	if(!KogInstallProof::UnpackChallenge(pUnpacker, &Challenge))
		return;
	char aAddress[64];
	if(!KogLogin::CanonicalAddress(Client()->ServerAddress(), aAddress, sizeof(aAddress)))
		return;

	KogInstallProof::SDecision Decision;
	Decision.m_SwitchOn = g_Config.m_KogInstallProof != 0;
	Decision.m_ServerIsKog = CKogLogin::ServerIsKog(ServerBrowser(), Client()->ServerAddress());
	Decision.m_Sixup = Client()->IsSixup();
	Decision.m_CapabilityNegotiated = GameClient()->m_KogHello.Has(EKogCap::INSTALL_PROOF);
	if(m_Join.Decide(Decision, Challenge) != KogInstallProof::EDecision::ANSWER)
		return;
	// counted before the key is read: whatever happens next is not tried again on this connection
	m_Join.Commit();

	char aPath[IO_MAX_PATH_LENGTH];
	KeyPath(aPath, sizeof(aPath));
	uint8_t aSeed[KogInstallKey::SEED_SIZE];
	if(KogInstallKey::LoadOrCreate(aPath, aSeed) == KogInstallKey::EResult::FAILED)
		return;
	uint8_t aPublicKey[KogInstallProof::KEY_SIZE];
	uint8_t aSignature[KogInstallProof::SIGNATURE_SIZE];
	const bool Signed = KogInstallProof::Sign(aSeed, aAddress, Challenge, aPublicKey, aSignature);
	KogLogin::Wipe(aSeed, sizeof(aSeed));
	if(Signed)
		Client()->KogSendInstallProof(aPublicKey, aSignature);
}
