#include "test.h"

#include <base/fs.h>
#include <base/io.h>
#include <base/log.h>
#include <base/str.h>

#include <engine/shared/kog_ddnet_import.h>
#include <engine/storage.h>

#include <gtest/gtest.h>

#include <cstdlib>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
	// A folder of this client and a DDNet folder next to each other, removed again after each test.
	class CKogDdnetFilesTest : public ::testing::Test
	{
	protected:
		CTestInfo m_Info;
		char m_aSave[IO_MAX_PATH_LENGTH] = "";
		char m_aDDNet[IO_MAX_PATH_LENGTH] = "";
		std::vector<std::string> m_vCreated;

		void SetUp() override
		{
			m_Info.Filename(m_aSave, sizeof(m_aSave), ".save");
			m_Info.Filename(m_aDDNet, sizeof(m_aDDNet), ".ddnet");
			MakeDir(m_aSave);
			MakeDir(m_aDDNet);
		}

		// TearDown, not a destructor: in a destructor clang-tidy 15 of CI reports bugprone-exception-escape for this loop
		void TearDown() override
		{
			// a file written twice is in the list twice: only what is still there is removed
			for(auto It = m_vCreated.rbegin(); It != m_vCreated.rend(); ++It)
			{
				const bool IsDir = fs_is_dir(It->c_str()) != 0;
				if((IsDir || fs_is_file(It->c_str()) != 0) && (IsDir ? fs_removedir(It->c_str()) : fs_remove(It->c_str())) != 0)
					log_error("test", "could not remove '%s'", It->c_str());
			}
		}

		void MakeDir(const char *pPath)
		{
			ASSERT_EQ(fs_makedir(pPath), 0) << pPath;
			m_vCreated.emplace_back(pPath);
		}

		std::string Path(const char *pFolder, const char *pName) const { return std::string(pFolder) + "/" + pName; }

		void Write(const char *pFolder, const char *pName, const char *pText)
		{
			const std::string FullPath = Path(pFolder, pName);
			IOHANDLE File = io_open(FullPath.c_str(), IOFLAG_WRITE);
			ASSERT_NE(File, nullptr) << FullPath;
			io_write(File, pText, static_cast<unsigned>(str_length(pText)));
			io_close(File);
			m_vCreated.push_back(FullPath);
		}

		std::unique_ptr<IStorage> Storage()
		{
			char aTestPath[IO_MAX_PATH_LENGTH];
			str_copy(aTestPath, ::testing::internal::GetArgvs().front().c_str());
			const char *apArgs[] = {aTestPath};
			return CreateTempStorageWithDDNetPath(m_aSave, m_aDDNet, static_cast<int>(std::size(apArgs)), apArgs);
		}
	};

	std::string ReadText(IStorage *pStorage, const char *pName, int Type)
	{
		char *pText = pStorage->ReadFileStr(pName, Type);
		std::string Text = pText ? pText : "<missing>";
		free(pText);
		return Text;
	}

	int ListedType(IStorage *pStorage, const char *pFolder, const char *pName)
	{
		std::pair<const char *, int> Wanted = {pName, -1};
		pStorage->ListDirectory(
			IStorage::TYPE_ALL, pFolder, [](const char *pEntry, int, int Type, void *pUser) {
				auto *pWanted = static_cast<std::pair<const char *, int> *>(pUser);
				if(str_comp(pEntry, pWanted->first) == 0)
					pWanted->second = Type;
				return 0;
			},
			&Wanted);
		return Wanted.second;
	}
} // namespace

TEST_F(CKogDdnetFilesTest, TheDDNetFolderIsSearchedLast)
{
	MakeDir(Path(m_aDDNet, "skins").c_str());
	Write(m_aDDNet, "skins/ddnet_only.png", "ddnet skin");
	Write(m_aDDNet, "settings_ddnet.cfg", "player_name ddnet");
	Write(m_aSave, "settings_ddnet.cfg", "player_name kog");
	auto pStorage = Storage();
	ASSERT_NE(pStorage, nullptr);

	const int DDNet = pStorage->DDNetPath();
	EXPECT_EQ(DDNet, pStorage->NumPaths() - 1);
	EXPECT_EQ(ReadText(pStorage.get(), "settings_ddnet.cfg", IStorage::TYPE_ALL), "player_name kog");
	EXPECT_EQ(ReadText(pStorage.get(), "skins/ddnet_only.png", IStorage::TYPE_ALL), "ddnet skin");
	EXPECT_EQ(ListedType(pStorage.get(), "skins", "ddnet_only.png"), DDNet);
}

TEST_F(CKogDdnetFilesTest, NothingInTheDDNetFolderChanges)
{
	MakeDir(Path(m_aDDNet, "demos").c_str());
	Write(m_aDDNet, "demos/run.demo", "demo");
	auto pStorage = Storage();
	ASSERT_NE(pStorage, nullptr);
	const int DDNet = pStorage->DDNetPath();

	EXPECT_FALSE(pStorage->RemoveFile("demos/run.demo", DDNet));
	EXPECT_FALSE(pStorage->RenameFile("demos/run.demo", "demos/renamed.demo", DDNet));
	EXPECT_FALSE(pStorage->RemoveFolder("demos", DDNet));
	EXPECT_FALSE(pStorage->CreateFolder("made", DDNet));
	EXPECT_NE(fs_is_file(Path(m_aDDNet, "demos/run.demo").c_str()), 0);
	EXPECT_EQ(fs_is_file(Path(m_aDDNet, "demos/renamed.demo").c_str()), 0);
	EXPECT_EQ(fs_is_dir(Path(m_aDDNet, "made").c_str()), 0);

	IOHANDLE File = pStorage->OpenFile("written.txt", IOFLAG_WRITE, IStorage::TYPE_SAVE);
	ASSERT_NE(File, nullptr);
	io_close(File);
	m_vCreated.push_back(Path(m_aSave, "written.txt"));
	EXPECT_NE(fs_is_file(Path(m_aSave, "written.txt").c_str()), 0);
	EXPECT_EQ(fs_is_file(Path(m_aDDNet, "written.txt").c_str()), 0);
}

TEST_F(CKogDdnetFilesTest, TheSwitchTakesTheFolderOutAndBack)
{
	Write(m_aDDNet, "ddnet_only.txt", "x");
	auto pStorage = Storage();
	ASSERT_NE(pStorage, nullptr);
	const int Paths = pStorage->NumPaths();
	const int DDNet = pStorage->DDNetPath();
	EXPECT_TRUE(pStorage->FileExists("ddnet_only.txt", IStorage::TYPE_ALL));

	pStorage->UseDDNetPath(false);
	EXPECT_EQ(pStorage->DDNetPath(), -1);
	EXPECT_EQ(pStorage->NumPaths(), Paths - 1);
	EXPECT_FALSE(pStorage->FileExists("ddnet_only.txt", IStorage::TYPE_ALL));
	pStorage->UseDDNetPath(false);
	EXPECT_EQ(pStorage->NumPaths(), Paths - 1);

	// a stable build starts without the folder and puts it back once the settings say so: last, with the same type
	pStorage->UseDDNetPath(true);
	EXPECT_EQ(pStorage->DDNetPath(), DDNet);
	EXPECT_EQ(pStorage->NumPaths(), Paths);
	EXPECT_TRUE(pStorage->FileExists("ddnet_only.txt", IStorage::TYPE_ALL));
	pStorage->UseDDNetPath(true);
	EXPECT_EQ(pStorage->NumPaths(), Paths);
}

TEST_F(CKogDdnetFilesTest, ImportRunsTheDDNetFilesAndKeepsCopies)
{
	Write(m_aSave, "settings_ddnet.cfg", "player_name kog");
	Write(m_aSave, "tclient_profiles.cfg", "add_profile kog\n");
	Write(m_aSave, "tclient_chatbinds.cfg", "\n");
	Write(m_aSave, "tclient_warlist.cfg", "update_war_group 0 \"enemy\"\n");
	Write(m_aDDNet, "settings_ddnet.cfg", "player_name ddnet");
	Write(m_aDDNet, "settings_tclient.cfg", "tc_setting 1");
	Write(m_aDDNet, "tclient_profiles.cfg", "add_profile kog\r\nadd_profile ddnet\r\nadd_profile ddnet\r\n");
	Write(m_aDDNet, "tclient_chatbinds.cfg", "add_chatbind ddnet");
	Write(m_aDDNet, "tclient_warlist.cfg", "update_war_group 0 \"enemy\"\n\nadd_war_entry 0 \"someone\"\n");
	for(const char *pName : {"settings_ddnet.cfg", "tclient_profiles.cfg", "tclient_chatbinds.cfg", "tclient_warlist.cfg"})
		m_vCreated.push_back(Path(m_aSave, (std::string(pName) + KogDdnetImport::BACKUP_SUFFIX).c_str()));
	auto pStorage = Storage();
	ASSERT_NE(pStorage, nullptr);
	const int DDNet = pStorage->DDNetPath();

	std::vector<std::string> vRun;
	int Saves = 0;
	const auto ExecuteFile = [&](const char *pFilename, int StorageType) {
		EXPECT_EQ(StorageType, DDNet);
		vRun.push_back(std::string(pFilename) + "=" + ReadText(pStorage.get(), pFilename, StorageType));
		return true;
	};
	const auto ExecuteLine = [&](const char *pLine) { vRun.emplace_back(pLine); };
	const auto Save = [&]() {
		Saves++;
		return true;
	};

	EXPECT_EQ(KogDdnetImport::Run(pStorage.get(), ExecuteFile, ExecuteLine, Save), 5);
	const std::vector<std::string> vExpected = {
		"settings_ddnet.cfg=player_name ddnet",
		"settings_tclient.cfg=tc_setting 1",
		"add_profile ddnet", // the profile this client has is not added again, nor the one DDNet lists twice
		"add_chatbind ddnet",
		"add_war_entry 0 \"someone\"", // the default group both have stays once, the entry of DDNet is not lost
	};
	EXPECT_EQ(vRun, vExpected);
	EXPECT_EQ(Saves, 1);
	EXPECT_EQ(ReadText(pStorage.get(), "settings_ddnet.cfg.before-ddnet-import", IStorage::TYPE_SAVE), "player_name kog");
	EXPECT_EQ(ReadText(pStorage.get(), "tclient_warlist.cfg.before-ddnet-import", IStorage::TYPE_SAVE), "update_war_group 0 \"enemy\"\n");
	EXPECT_FALSE(pStorage->FileExists("settings_tclient.cfg.before-ddnet-import", IStorage::TYPE_SAVE)) << "nothing to keep";

	// a second import keeps the first copy, so the settings from before any import are not lost
	Write(m_aSave, "settings_ddnet.cfg", "player_name changed");
	vRun.clear();
	EXPECT_EQ(KogDdnetImport::Run(pStorage.get(), ExecuteFile, ExecuteLine, Save), 5);
	EXPECT_EQ(ReadText(pStorage.get(), "settings_ddnet.cfg.before-ddnet-import", IStorage::TYPE_SAVE), "player_name kog");
}

TEST_F(CKogDdnetFilesTest, ImportSkipsAListWithNothingNew)
{
	Write(m_aSave, "tclient_warlist.cfg", "update_war_group 0 \"enemy\"\n");
	Write(m_aDDNet, "tclient_warlist.cfg", "update_war_group 0 \"enemy\"\r\n");
	auto pStorage = Storage();
	ASSERT_NE(pStorage, nullptr);
	int Calls = 0;
	EXPECT_EQ(KogDdnetImport::Run(
			  pStorage.get(), [&](const char *, int) { return ++Calls > 0; }, [&](const char *) { ++Calls; }, [&]() { return ++Calls > 0; }),
		0);
	EXPECT_EQ(Calls, 0);
	EXPECT_FALSE(pStorage->FileExists("tclient_warlist.cfg.before-ddnet-import", IStorage::TYPE_SAVE));
}

TEST(KogDdnetFiles, ImportWithoutADDNetFolderDoesNothing)
{
	CTestInfo Info;
	Info.m_DeleteTestStorageFilesOnSuccess = true;
	auto pStorage = Info.CreateTestStorage();
	ASSERT_NE(pStorage, nullptr);
	EXPECT_EQ(pStorage->DDNetPath(), -1);
	pStorage->UseDDNetPath(true);
	EXPECT_EQ(pStorage->DDNetPath(), -1) << "no DDNet folder, nothing to put in";
	int Calls = 0;
	EXPECT_EQ(KogDdnetImport::Run(
			  pStorage.get(), [&](const char *, int) { return ++Calls > 0; }, [&](const char *) { ++Calls; }, [&]() { return ++Calls > 0; }),
		-1);
	EXPECT_EQ(Calls, 0);
}
