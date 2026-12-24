#include "test.h"

#include <base/fs.h>
#include <base/io.h>

#include <engine/shared/kog_atomic_write.h>
#include <engine/storage.h>

#include <gtest/gtest.h>

#include <cstdlib>
#include <memory>
#include <string>

namespace {

constexpr char NAME[] = "kog_atomic_write_test";
constexpr char TMP[] = "kog_atomic_write_test.tmp";

std::string Read(IStorage *pStorage, const char *pName)
{
	char *pText = pStorage->ReadFileStr(pName, IStorage::TYPE_SAVE);
	std::string Result = pText ? pText : "<missing>";
	free(pText);
	return Result;
}

class CKogAtomicWriteTest : public ::testing::Test
{
protected:
	CTestInfo m_Info;
	std::unique_ptr<IStorage> m_pStorage;

	void SetUp() override
	{
		m_Info.m_DeleteTestStorageFilesOnSuccess = true;
		m_pStorage = m_Info.CreateTestStorage();
		ASSERT_NE(m_pStorage, nullptr);
		(void)m_pStorage->RemoveFile(NAME, IStorage::TYPE_SAVE);
		(void)m_pStorage->RemoveFile(TMP, IStorage::TYPE_SAVE);
	}

	void TearDown() override
	{
		(void)m_pStorage->RemoveFile(NAME, IStorage::TYPE_SAVE);
		(void)m_pStorage->RemoveFile(TMP, IStorage::TYPE_SAVE);
	}
};

}

TEST_F(CKogAtomicWriteTest, WritesAndReplaces)
{
	ASSERT_TRUE(KogAtomicWrite(m_pStorage.get(), NAME, "one\n", 4));
	EXPECT_EQ(Read(m_pStorage.get(), NAME), "one\n");
	ASSERT_TRUE(KogAtomicWrite(m_pStorage.get(), NAME, "second\n", 7));
	EXPECT_EQ(Read(m_pStorage.get(), NAME), "second\n");
	EXPECT_FALSE(m_pStorage->FileExists(TMP, IStorage::TYPE_SAVE));
}

TEST_F(CKogAtomicWriteTest, AFailedWriteKeepsTheOldFile)
{
	ASSERT_TRUE(KogAtomicWrite(m_pStorage.get(), NAME, "anchor 7\n", 9));
	// a folder where the temporary file belongs: the write cannot start
	char aBlocked[IO_MAX_PATH_LENGTH];
	m_pStorage->GetCompletePath(IStorage::TYPE_SAVE, TMP, aBlocked, sizeof(aBlocked));
	ASSERT_EQ(fs_makedir(aBlocked), 0);
	EXPECT_FALSE(KogAtomicWrite(m_pStorage.get(), NAME, "", 0));
	EXPECT_EQ(Read(m_pStorage.get(), NAME), "anchor 7\n");
	ASSERT_EQ(fs_removedir(aBlocked), 0);
}
