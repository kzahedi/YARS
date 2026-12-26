#ifndef __GUIDE_H__
#define __GUIDE_H__

#include <cmath>
#include <memory>
#include <vector>

/**
 * @brief Where a robot shall go.
 *
 * It comes from the robot file (DataGuide) or from a client, and is drawn on
 * the ground. Nothing of it changes the physics.
 */
struct Guide
{
  /** The wanted velocity along x and y in m/s, and where the front of the robot shall point, in
      degrees from the x axis towards the y axis. Empty: not shown. */
  std::vector<double> target;

  /** The way to go: x and y of each point in m. NULL or empty: not shown. Shared, because it is
      copied for each picture. */
  std::shared_ptr<const std::vector<double>> path;

  static constexpr size_t MOST_PATH_VALUES = 20000;

  static bool isValidTarget(const std::vector<double> &v)
  {
    return (v.empty() || v.size() == 3) && finite(v);
  }

  static bool isValidPath(const std::vector<double> &v)
  {
    return v.size() % 2 == 0 && v.size() != 2 && v.size() <= MOST_PATH_VALUES && finite(v);
  }

  private:
    static bool finite(const std::vector<double> &v)
    {
      for (double d : v)
        if (!std::isfinite(d)) return false;
      return true;
    }
};

#endif // __GUIDE_H__
