// The manifest builds gtest and gmock but no main library, so this provides main.
#include <gmock/gmock.h>
#include <gtest/gtest-spi.h>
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

class Counter {
 public:
  virtual ~Counter() = default;
  virtual int Add(int a, int b) = 0;
  virtual void Reset() = 0;
};

class MockCounter : public Counter {
 public:
  MOCK_METHOD(int, Add, (int a, int b), (override));
  MOCK_METHOD(void, Reset, (), (override));
};

TEST(CabinMock, MatcherAndAction) {
  using ::testing::_;
  using ::testing::Gt;
  using ::testing::Invoke;
  using ::testing::Le;
  using ::testing::Return;
  MockCounter m;
  EXPECT_CALL(m, Add(Gt(10), _)).Times(1).WillOnce(Return(99));
  EXPECT_CALL(m, Add(Le(10), _)).WillRepeatedly(Invoke([](int a, int b) {
    return a + b;
  }));
  EXPECT_CALL(m, Reset()).Times(2);
  EXPECT_EQ(m.Add(11, 1), 99);
  EXPECT_EQ(m.Add(2, 3), 5);
  m.Reset();
  m.Reset();
}

TEST(CabinMock, Matchers) {
  using ::testing::AllOf;
  using ::testing::Ge;
  using ::testing::HasSubstr;
  using ::testing::Lt;
  using ::testing::Not;
  EXPECT_THAT(5, AllOf(Ge(1), Lt(10)));
  EXPECT_THAT(std::string("cabin ports"), HasSubstr("ports"));
  EXPECT_THAT(7, Not(Lt(3)));
}

TEST(CabinMock, UnmetExpectationIsReportedAsFailure) {
  MockCounter m;
  EXPECT_CALL(m, Reset()).Times(1);
  // The expectation is unsatisfied, so verification reports one nonfatal
  // failure; the fake reporter observes it without failing this test.
  EXPECT_NONFATAL_FAILURE(::testing::Mock::VerifyAndClearExpectations(&m),
                          "Actual function call count doesn't match");
}

int main(int argc, char** argv) {
  ::testing::InitGoogleMock(&argc, argv);
  return RUN_ALL_TESTS();
}
