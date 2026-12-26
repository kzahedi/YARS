#include <gtest/gtest.h>
#include <yars/util/PID.h>

#include <cmath>

// A camera behind an object that moves with a constant speed: where is it after
// ten seconds, if it is moved so many times per second?
static double follow(int picturesPerSecond, double i, double d)
{
  const double stepsPerSecond = 100.0;
  PID pid(0.05, i, d, 0.0, 100);
  double c = 0.0;
  for (int n = 1; n <= 10 * picturesPerSecond; n++)
    c = pid.advance((double)n / picturesPerSecond, stepsPerSecond / picturesPerSecond);
  return c;
}

TEST(PIDTest, OneStepIsExactlyAnUpdate)
{
  PID a(0.25, 0.001, 0.002, 1.0, 100);
  PID b(a);
  for (int n = 0; n < 300; n++)
  {
    const double value = sin(0.1 * n);
    EXPECT_EQ(a.update(value), b.advance(value, 1.0));
  }
}

TEST(PIDTest, NoTimeNoChange)
{
  PID pid(1.0, 0.0, 0.0, 2.0, 100);
  EXPECT_EQ(2.0, pid.advance(5.0, 0.0));
  EXPECT_EQ(5.0, pid.advance(5.0, 0.3)); // p = 1 closes the gap at once
}

TEST(PIDTest, PartsOfAStepCloseTheSameGap)
{
  PID whole(0.3, 0.0, 0.0, 0.0, 100);
  PID parts(0.3, 0.0, 0.0, 0.0, 100);
  whole.update(1.0);
  for (int n = 0; n < 8; n++)
    parts.advance(1.0, 0.125);
  EXPECT_NEAR(whole.c(), parts.c(), 1e-12);
}

TEST(PIDTest, TheSameForManyAndForFewPictures)
{
  // It is about 0.2 behind. What remains as a difference is the way of the
  // object during one picture.
  const double at60 = follow(60, 0.0001, 0.0002);
  EXPECT_NEAR(at60, follow(20, 0.0001, 0.0002), 0.05);
  EXPECT_NEAR(at60, follow(800, 0.0001, 0.0002), 0.05);
}
