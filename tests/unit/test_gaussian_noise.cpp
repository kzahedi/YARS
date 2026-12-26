#include <gtest/gtest.h>

#include <yars/util/noise/GaussianNoise.h>

#include <cmath>

// It once divided by RAND_MAX twice. Then no pair of numbers was ever good
// enough, and the loop had no end.
TEST(GaussianNoiseTest, HasAnEndAndTheRightWidth)
{
  DataNoise data(NULL);
  GaussianNoise noise(&data);

  const int n   = 20000;
  double sum    = 0.0;
  double square = 0.0;
  for (int i = 0; i < n; i++)
  {
    const double value = noise.calculate(5.0) - 5.0;
    sum    += value;
    square += value * value;
  }
  EXPECT_NEAR(sum / n, 0.0, 0.05);
  EXPECT_NEAR(std::sqrt(square / n), 1.0, 0.05);
}
