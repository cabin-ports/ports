// The manifest builds only gtest-all.cc (no gtest_main), so this provides main.
#include <gtest/gtest.h>

#include <string>

TEST(Cabin, Arithmetic) {
  EXPECT_EQ(2 + 2, 4);
  EXPECT_NE(1, 2);
  EXPECT_NEAR(1.0 / 3.0, 0.3333, 1e-3);
}

TEST(Cabin, Strings) {
  const std::string s = "cabin ports";
  EXPECT_EQ(s.substr(0, 5), "cabin");
  EXPECT_STREQ(s.c_str() + 6, "ports");
}

TEST(Cabin, Assert) { ASSERT_TRUE(std::string("x").size() == 1); }

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
