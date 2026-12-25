#include "test.h"

#include <base/io.h>
#include <base/mem.h>
#include <base/str.h>

#include <engine/demo.h>
#include <engine/shared/demo.h>
#include <engine/shared/snapshot.h>
#include <engine/storage.h>

#include <gtest/gtest.h>

#include <initializer_list>
#include <memory>
#include <vector>

// A version 3 demo without map data, which is only tick markers. Every marker is an absolute keyframe.
static std::vector<unsigned char> BuildDemo(std::initializer_list<unsigned> Ticks)
{
	CDemoHeader Header;
	mem_zero(&Header, sizeof(Header));
	mem_copy(Header.m_aMarker, "TWDEMO\0", sizeof(Header.m_aMarker));
	Header.m_Version = 3;
	str_copy(Header.m_aNetversion, "0.6 626fce9a778df4d4");
	str_copy(Header.m_aMapName, "test");
	str_copy(Header.m_aType, "client");

	std::vector<unsigned char> Demo(sizeof(Header));
	mem_copy(Demo.data(), &Header, sizeof(Header));
	for(const unsigned Tick : Ticks)
	{
		Demo.push_back(0x80 | 0x40);
		for(int Shift = 24; Shift >= 0; Shift -= 8)
			Demo.push_back((Tick >> Shift) & 0xff);
	}
	return Demo;
}

class CDemoSeek : public ::testing::Test
{
protected:
	static constexpr const char *FILENAME = "seek.demo";

	CTestInfo m_Info;
	std::unique_ptr<IStorage> m_pStorage;
	CSnapshotDelta m_Delta;
	CSnapshotDelta m_DeltaSixup;
	CDemoPlayer m_Player{&m_Delta, &m_DeltaSixup, false};

	CDemoSeek()
	{
		m_Info.m_DeleteTestStorageFilesOnSuccess = true;
		m_pStorage = m_Info.CreateTestStorage();
	}

	void Load(std::initializer_list<unsigned> Ticks)
	{
		ASSERT_NE(m_pStorage, nullptr);
		const std::vector<unsigned char> Demo = BuildDemo(Ticks);
		IOHANDLE File = m_pStorage->OpenFile(FILENAME, IOFLAG_WRITE, IStorage::TYPE_SAVE);
		ASSERT_TRUE(File);
		ASSERT_EQ(io_write(File, Demo.data(), Demo.size()), Demo.size());
		ASSERT_EQ(io_close(File), 0);
		ASSERT_EQ(m_Player.Load(m_pStorage.get(), nullptr, FILENAME, IStorage::TYPE_SAVE), 0);
		m_Player.Play();
	}

	~CDemoSeek() override
	{
		m_Player.Stop();
		if(m_pStorage != nullptr)
			m_pStorage->RemoveFile(FILENAME, IStorage::TYPE_SAVE);
	}
};

TEST_F(CDemoSeek, LastTickBeforeFirstTick)
{
	Load({100, 50});
	ASSERT_EQ(m_Player.BaseInfo()->m_FirstTick, 100);
	ASSERT_EQ(m_Player.BaseInfo()->m_LastTick, 50);

	EXPECT_TRUE(m_Player.SetPos(0));
	EXPECT_TRUE(m_Player.SetPos(75));
	EXPECT_TRUE(m_Player.SetPos(1000));
	EXPECT_TRUE(m_Player.SeekPercent(0.5f));
	EXPECT_TRUE(m_Player.IsPlaying());
}

TEST_F(CDemoSeek, ChecksumOrderedTicks)
{
	Load({100, 150, 200});

	EXPECT_TRUE(m_Player.SetPos(175));
	EXPECT_TRUE(m_Player.SetPos(1000));
	EXPECT_TRUE(m_Player.SetPos(0));
	EXPECT_TRUE(m_Player.IsPlaying());
}
