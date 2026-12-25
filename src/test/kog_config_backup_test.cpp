#include "test.h"

#include <base/fs.h>
#include <base/io.h>
#include <base/log.h>
#include <base/str.h>

#include <engine/shared/kog_config_backup.h>
#include <engine/storage.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace
{
	class CKogConfigBackupTest : public ::testing::Test
	{
	protected:
		CTestInfo m_Info;
		char m_aSave[IO_MAX_PATH_LENGTH] = "";
		std::vector<std::string> m_vCreated;
		std::unique_ptr<IStorage> m_pStorage;

		void SetUp() override
		{
			m_Info.Filename(m_aSave, sizeof(m_aSave), ".save");
			ASSERT_EQ(fs_makedir(m_aSave), 0) << m_aSave;
			m_vCreated.emplace_back(m_aSave);
			char aTestPath[IO_MAX_PATH_LENGTH];
			str_copy(aTestPath, ::testing::internal::GetArgvs().front().c_str());
			const char *apArgs[] = {aTestPath};
			m_pStorage = CreateTempStorage(m_aSave, static_cast<int>(std::size(apArgs)), apArgs);
			ASSERT_NE(m_pStorage, nullptr);
		}

		void TearDown() override
		{
			for(auto It = m_vCreated.rbegin(); It != m_vCreated.rend(); ++It)
			{
				const bool IsDir = fs_is_dir(It->c_str()) != 0;
				if((IsDir || fs_is_file(It->c_str()) != 0) && (IsDir ? fs_removedir(It->c_str()) : fs_remove(It->c_str())) != 0)
					log_error("test", "could not remove '%s'", It->c_str());
			}
		}

		std::string Path(const char *pName) const { return std::string(m_aSave) + "/" + pName; }

		void Write(const char *pName, const char *pText)
		{
			const std::string FullPath = Path(pName);
			IOHANDLE File = io_open(FullPath.c_str(), IOFLAG_WRITE);
			ASSERT_NE(File, nullptr) << FullPath;
			io_write(File, pText, static_cast<unsigned>(str_length(pText)));
			io_close(File);
			m_vCreated.push_back(FullPath);
		}

		bool Has(const char *pName) const { return fs_is_file(Path(pName).c_str()) != 0; }

		std::string Read(const char *pName)
		{
			char *pText = m_pStorage->ReadFileStr(pName, IStorage::TYPE_SAVE);
			std::string Text = pText ? pText : "<missing>";
			free(pText);
			return Text;
		}
	};

	const char *const ALL_FILES[] = {"settings_ddnet.cfg", "settings_tclient.cfg", "tclient_profiles.cfg", "tclient_chatbinds.cfg", "tclient_warlist.cfg"};
} // namespace

TEST(KogConfigBackupFiles, TheListIsTheConfigDomains)
{
	const std::vector<std::string> vAll = KogConfigBackup::Files(true);
	ASSERT_EQ(vAll.size(), std::size(ALL_FILES));
	for(const char *pFile : ALL_FILES)
		EXPECT_NE(std::find(vAll.begin(), vAll.end(), pFile), vAll.end()) << pFile;
}

TEST(KogConfigBackupFiles, WithoutTheSwitchOnlyTheFilesWithVariablesRemain)
{
	const std::vector<std::string> vOld = KogConfigBackup::Files(false);
	ASSERT_EQ(vOld.size(), 2u);
	EXPECT_EQ(vOld[0], "settings_ddnet.cfg");
	EXPECT_EQ(vOld[1], "settings_tclient.cfg");
}

TEST_F(CKogConfigBackupTest, EveryFileIsCopiedWhole)
{
	for(const char *pFile : ALL_FILES)
		Write(pFile, (std::string("content of ") + pFile).c_str());
	const KogConfigBackup::SOutcome Outcome = KogConfigBackup::Run(m_pStorage.get(), "canary.68", true);
	EXPECT_EQ(Outcome.m_Written, 5);
	EXPECT_EQ(Outcome.m_Failed, 0);
	for(const char *pFile : ALL_FILES)
	{
		const std::string Backup = std::string(pFile) + ".kog-canary.68.bak";
		EXPECT_EQ(Read(Backup.c_str()), std::string("content of ") + pFile);
		m_vCreated.push_back(Path(Backup.c_str()));
		EXPECT_FALSE(Has((Backup + ".tmp").c_str()));
	}
}

TEST_F(CKogConfigBackupTest, WithoutTheSwitchOnlyTwoFilesAreCopied)
{
	for(const char *pFile : ALL_FILES)
		Write(pFile, "x");
	const KogConfigBackup::SOutcome Outcome = KogConfigBackup::Run(m_pStorage.get(), "canary.68", false);
	m_vCreated.push_back(Path("settings_ddnet.cfg.kog-canary.68.bak"));
	m_vCreated.push_back(Path("settings_tclient.cfg.kog-canary.68.bak"));
	EXPECT_EQ(Outcome.m_Written, 2);
	EXPECT_TRUE(Has("settings_ddnet.cfg.kog-canary.68.bak"));
	EXPECT_FALSE(Has("tclient_profiles.cfg.kog-canary.68.bak"));
	EXPECT_FALSE(Has("tclient_warlist.cfg.kog-canary.68.bak"));
}

TEST_F(CKogConfigBackupTest, AMissingFileIsNotAFailure)
{
	Write("settings_ddnet.cfg", "x");
	const KogConfigBackup::SOutcome Outcome = KogConfigBackup::Run(m_pStorage.get(), "canary.68", true);
	m_vCreated.push_back(Path("settings_ddnet.cfg.kog-canary.68.bak"));
	EXPECT_EQ(Outcome.m_Written, 1);
	EXPECT_EQ(Outcome.m_Failed, 0);
}

TEST_F(CKogConfigBackupTest, AFailedWriteIsCountedAndLeavesNothingBehind)
{
	Write("settings_ddnet.cfg", "x");
	// a folder where the temporary file should go: opening it for writing fails
	ASSERT_EQ(fs_makedir(Path("settings_ddnet.cfg.kog-canary.68.bak.tmp").c_str()), 0);
	m_vCreated.push_back(Path("settings_ddnet.cfg.kog-canary.68.bak.tmp"));
	const KogConfigBackup::SOutcome Outcome = KogConfigBackup::Run(m_pStorage.get(), "canary.68", true);
	EXPECT_EQ(Outcome.m_Written, 0);
	EXPECT_EQ(Outcome.m_Failed, 1);
	EXPECT_FALSE(Has("settings_ddnet.cfg.kog-canary.68.bak"));
}

TEST_F(CKogConfigBackupTest, AnExistingCopyIsLeftAlone)
{
	Write("settings_ddnet.cfg", "new");
	Write("settings_ddnet.cfg.kog-canary.68.bak", "old");
	const KogConfigBackup::SOutcome Outcome = KogConfigBackup::Run(m_pStorage.get(), "canary.68", true);
	EXPECT_EQ(Outcome.m_Written, 0);
	EXPECT_EQ(Read("settings_ddnet.cfg.kog-canary.68.bak"), "old");
}

TEST_F(CKogConfigBackupTest, OnlyTheNewestCopiesStay)
{
	Write("settings_ddnet.cfg", "x");
	const char *const aOld[] = {"canary.60", "canary.61", "canary.62", "canary.63"};
	for(const char *pVersion : aOld)
		Write((std::string("settings_ddnet.cfg.kog-") + pVersion + ".bak").c_str(), "old");
	Write("settings_tclient.cfg.kog-canary.1.bak", "other file");
	Write("unrelated.bak", "not ours");
	const KogConfigBackup::SOutcome Outcome = KogConfigBackup::Run(m_pStorage.get(), "canary.64", true);
	m_vCreated.push_back(Path("settings_ddnet.cfg.kog-canary.64.bak"));
	EXPECT_EQ(Outcome.m_Pruned, 2);
	EXPECT_TRUE(Has("settings_ddnet.cfg.kog-canary.64.bak"));
	EXPECT_TRUE(Has("settings_ddnet.cfg.kog-canary.63.bak"));
	EXPECT_TRUE(Has("settings_ddnet.cfg.kog-canary.62.bak"));
	EXPECT_FALSE(Has("settings_ddnet.cfg.kog-canary.61.bak"));
	EXPECT_FALSE(Has("settings_ddnet.cfg.kog-canary.60.bak"));
	EXPECT_TRUE(Has("settings_tclient.cfg.kog-canary.1.bak"));
	EXPECT_TRUE(Has("unrelated.bak"));
}

TEST_F(CKogConfigBackupTest, AFailedWriteCostsNoOlderCopy)
{
	Write("settings_ddnet.cfg", "x");
	for(const char *pVersion : {"canary.1", "canary.2", "canary.3"})
		Write((std::string("settings_ddnet.cfg.kog-") + pVersion + ".bak").c_str(), "old");
	ASSERT_EQ(fs_makedir(Path("settings_ddnet.cfg.kog-canary.4.bak.tmp").c_str()), 0);
	m_vCreated.push_back(Path("settings_ddnet.cfg.kog-canary.4.bak.tmp"));
	const KogConfigBackup::SOutcome Outcome = KogConfigBackup::Run(m_pStorage.get(), "canary.4", true);
	EXPECT_EQ(Outcome.m_Failed, 1);
	EXPECT_EQ(Outcome.m_Pruned, 0);
	EXPECT_TRUE(Has("settings_ddnet.cfg.kog-canary.1.bak"));
	EXPECT_TRUE(Has("settings_ddnet.cfg.kog-canary.2.bak"));
	EXPECT_TRUE(Has("settings_ddnet.cfg.kog-canary.3.bak"));
}

TEST_F(CKogConfigBackupTest, WithoutTheSwitchNothingIsRemoved)
{
	Write("settings_ddnet.cfg", "x");
	for(const char *pVersion : {"canary.1", "canary.2", "canary.3", "canary.4"})
		Write((std::string("settings_ddnet.cfg.kog-") + pVersion + ".bak").c_str(), "old");
	const KogConfigBackup::SOutcome Outcome = KogConfigBackup::Run(m_pStorage.get(), "canary.5", false);
	m_vCreated.push_back(Path("settings_ddnet.cfg.kog-canary.5.bak"));
	EXPECT_EQ(Outcome.m_Pruned, 0);
	EXPECT_TRUE(Has("settings_ddnet.cfg.kog-canary.1.bak"));
}
