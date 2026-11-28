#include <gtest/gtest.h>
#include <mishmesh/games/Board2048.h>

using namespace mishmesh;
typedef Board2048::Dir Dir;

namespace {

void fill(Board2048& b, const uint8_t (&cells)[16]) {
  for (int i = 0; i < 16; i++) b.set(i, cells[i]);
}

int tiles(const Board2048& b) {
  int n = 0;
  for (int i = 0; i < 16; i++) n += b.at(i) != 0;
  return n;
}

}  // namespace

TEST(Board2048, ResetPlacesTwoSmallTiles) {
  Board2048 b;
  b.seed(7);
  b.reset();
  EXPECT_EQ(tiles(b), 2);
  for (int i = 0; i < 16; i++) EXPECT_LE(b.at(i), 2);
  EXPECT_EQ(b.score(), 0u);
}

TEST(Board2048, SlidesLeftAndMergesOncePerTile) {
  Board2048 b;
  fill(b, {1, 1, 1, 1,  2, 0, 2, 0,  1, 2, 2, 0,  0, 0, 0, 3});
  Board2048::Move m;
  ASSERT_TRUE(b.move(Dir::Left, &m));
  // 2 2 2 2 -> 4 4, not 8
  EXPECT_EQ(b.at(0), 2); EXPECT_EQ(b.at(1), 2);
  EXPECT_EQ(b.at(4), 3);
  EXPECT_EQ(b.at(8), 1); EXPECT_EQ(b.at(9), 3);
  EXPECT_EQ(b.at(12), 3);
  EXPECT_EQ(m.gained, 4u + 4u + 8u + 8u);
  EXPECT_EQ(b.score(), m.gained);
  EXPECT_GE(m.spawned, 0);
}

TEST(Board2048, MergeTakesThePairNearestTheWall) {
  Board2048 b;
  fill(b, {0, 1, 1, 1,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0});
  b.move(Dir::Right);
  EXPECT_EQ(b.at(3), 2);
  EXPECT_EQ(b.at(2), 1);
}

TEST(Board2048, VerticalMoves) {
  Board2048 b;
  fill(b, {1, 0, 0, 0,  0, 0, 0, 0,  1, 0, 0, 0,  2, 0, 0, 0});
  b.move(Dir::Up);
  EXPECT_EQ(b.at(0), 2);
  EXPECT_EQ(b.at(4), 2);
  Board2048 c;
  fill(c, {3, 0, 0, 0,  3, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0});
  c.move(Dir::Down);
  EXPECT_EQ(c.at(12), 4);
}

TEST(Board2048, BlockedMoveChangesNothing) {
  Board2048 b;
  fill(b, {1, 2, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0});
  Board2048::Move m;
  EXPECT_FALSE(b.move(Dir::Left, &m));
  EXPECT_EQ(m.count, 0);
  EXPECT_EQ(m.spawned, -1);
  EXPECT_EQ(tiles(b), 2);
}

TEST(Board2048, SlidesDescribeEveryTile) {
  Board2048 b;
  fill(b, {0, 1, 0, 1,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 5});
  Board2048::Move m;
  ASSERT_TRUE(b.move(Dir::Left, &m));
  ASSERT_EQ(m.count, 3);
  EXPECT_EQ(m.slides[0].from, 1); EXPECT_EQ(m.slides[0].to, 0); EXPECT_FALSE(m.slides[0].merged);
  EXPECT_EQ(m.slides[1].from, 3); EXPECT_EQ(m.slides[1].to, 0); EXPECT_TRUE(m.slides[1].merged);
  EXPECT_EQ(m.slides[2].from, 15); EXPECT_EQ(m.slides[2].to, 12);
}

TEST(Board2048, StuckBoardCannotMove) {
  Board2048 b;
  fill(b, {1, 2, 1, 2,  2, 1, 2, 1,  1, 2, 1, 2,  2, 1, 2, 1});
  EXPECT_FALSE(b.canMove());
  b.set(15, 2);
  EXPECT_TRUE(b.canMove());
}

TEST(Board2048, WinsOnceAndCanKeepGoing) {
  Board2048 b;
  fill(b, {10, 10, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0});
  b.move(Dir::Left);
  EXPECT_TRUE(b.won());
  b.keepGoing();
  EXPECT_FALSE(b.won());
}

TEST(Board2048, BestFollowsScoreAndSurvivesReset) {
  Board2048 b;
  fill(b, {1, 1, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0});
  b.move(Dir::Left);
  EXPECT_EQ(b.best(), 4u);
  b.reset();
  EXPECT_EQ(b.score(), 0u);
  EXPECT_EQ(b.best(), 4u);
}

TEST(Board2048, SaveLoadRoundTrip) {
  Board2048 a;
  a.seed(3);
  a.reset();
  a.set(5, 11);
  a.move(Dir::Up);
  a.keepGoing();
  uint8_t blob[Board2048::SAVE_BYTES];
  a.save(blob);
  Board2048 b;
  ASSERT_TRUE(b.load(blob, sizeof(blob)));
  for (int i = 0; i < 16; i++) EXPECT_EQ(b.at(i), a.at(i));
  EXPECT_EQ(b.score(), a.score());
  EXPECT_EQ(b.best(), a.best());
  EXPECT_FALSE(b.won());
}

TEST(Board2048, ShortBlobIsRejected) {
  Board2048 b;
  uint8_t blob[4] = {};
  EXPECT_FALSE(b.load(blob, sizeof(blob)));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
