#include <engine/shared/kog_limits.h>

#include <gtest/gtest.h>

#include <climits>

using namespace KogLimits;

TEST(KogLimits, AnnouncedMapSize)
{
	EXPECT_TRUE(MapSizeAllowed(0));
	EXPECT_TRUE(MapSizeAllowed(30 * 1024 * 1024));
	EXPECT_TRUE(MapSizeAllowed(MAX_MAP_DOWNLOAD_SIZE));
	EXPECT_FALSE(MapSizeAllowed(-1));
	EXPECT_FALSE(MapSizeAllowed(INT_MIN));
	EXPECT_FALSE(MapSizeAllowed(MAX_MAP_DOWNLOAD_SIZE + 1));
}

TEST(KogLimits, ChunksStayWithinTheAnnouncedSize)
{
	EXPECT_TRUE(MapChunkFits(0, 1024, 1024));
	EXPECT_TRUE(MapChunkFits(1000, 24, 1024));
	EXPECT_FALSE(MapChunkFits(1000, 25, 1024)); // one byte more than announced
	EXPECT_FALSE(MapChunkFits(1024, 1, 1024)); // endless download: the next chunk after the last byte
	EXPECT_FALSE(MapChunkFits(0, 0, 1024));
	EXPECT_FALSE(MapChunkFits(0, -5, 1024));
	EXPECT_FALSE(MapChunkFits(-1, 10, 1024));
	EXPECT_FALSE(MapChunkFits(0, 10, -1)); // nothing announced
	EXPECT_FALSE(MapChunkFits(INT_MAX, INT_MAX, INT_MAX)); // the sum does not wrap into range
	EXPECT_TRUE(MapChunkFits(INT_MAX - 10, 10, INT_MAX));
}
