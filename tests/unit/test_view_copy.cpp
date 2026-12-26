#include <gtest/gtest.h>

#include <yars/configuration/data/Data.h>
#include <yars/configuration/data/DataMuscleActuator.h>
#include <yars/configuration/data/ViewCopy.h>
#include <yars/configuration/json/JsonParser.h>

#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace
{

// The simulation moves everything to x = 1, 2, 3, ... and the window looks at it.
class ViewCopyTest : public ::testing::Test
{
  protected:
    void SetUp() override { load("muscle.json"); }

    void TearDown() override
    {
      ViewCopy::use(false);
      Data::instance()->clear();
    }

    void load(const std::string &scene)
    {
      Data::instance()->clear();
      // Without the controllers, because their libraries are looked for in the current folder.
      nlohmann::json config = nlohmann::json::parse(std::ifstream(std::string(YARS_PROJECT_ROOT) + "/xml/" + scene));
      for (auto &r : config["yars"]["robots"])
        r.erase("controller");
      const std::string file = ::testing::TempDir() + "view-copy-" + scene;
      std::ofstream(file) << config;
      std::vector<std::string> errors;
      const bool read = yars::parseJsonConfig(file, Data::instance()->newSpecification(), errors);
      std::filesystem::remove(file);
      ASSERT_TRUE(read) << (errors.empty() ? "" : errors.front());
      Data::instance()->initialise();
      ASSERT_GT(robot()->g_size(), 1);
    }

    static DataRobot *robot() { return *Data::instance()->current()->robots()->begin(); }

    static void moveTo(double x)
    {
      for (auto g = robot()->g_begin(); g != robot()->g_end(); ++g)
        (*g)->setPosition(P3D(x, 0, 0));
      for (auto a = robot()->a_begin(); a != robot()->a_end(); ++a)
      {
        (*a)->setCurrentAxisPosition(P3D(x, 0, 0));
        if ((*a)->type() == DATA_ACTUATOR_MUSCLE)
        {
          static_cast<DataMuscleActuator *>(*a)->setMusclePosition(P3D(x, 0, 0));
          static_cast<DataMuscleActuator *>(*a)->setMuscleLength(x);
        }
      }
    }

    // What one picture reads, in its order.
    static std::vector<double> look()
    {
      std::vector<double> r;
      for (auto g = robot()->g_begin(); g != robot()->g_end(); ++g)
        r.push_back((*g)->pose().position.x);
      for (auto a = robot()->a_begin(); a != robot()->a_end(); ++a)
      {
        r.push_back((*a)->getCurrentAxisPosition().x);
        if ((*a)->type() == DATA_ACTUATOR_MUSCLE)
        {
          r.push_back(static_cast<DataMuscleActuator *>(*a)->getMusclePosition().x);
          r.push_back(static_cast<DataMuscleActuator *>(*a)->getMuscleLength());
        }
      }
      return r;
    }

    static std::vector<double> all(double x) { return std::vector<double>(look().size(), x); }
};

} // namespace

TEST_F(ViewCopyTest, AllPartsOfAPictureAreFromOneStep)
{
  std::atomic<bool> run{true};
  moveTo(0);
  std::thread simulation([&run]() {
    for (int step = 1; run; step++)
    {
      ViewCopy::Change change;
      moveTo(step);
    }
  });

  ViewCopy::use(true);
  int mixed = 0, pictures = 0;
  const auto end = std::chrono::steady_clock::now() + 300ms;
  while (std::chrono::steady_clock::now() < end)
  {
    if (!ViewCopy::renew(1000ms)) continue;
    const std::vector<double> seen = look();
    pictures++;
    for (double x : seen)
      if (x != seen.front())
      {
        mixed++;
        break;
      }
  }
  run = false;
  simulation.join();
  EXPECT_GT(pictures, 0);
  EXPECT_EQ(mixed, 0) << "of " << pictures << " pictures";
}

TEST_F(ViewCopyTest, OnlyTheWindowReadsTheCopy)
{
  moveTo(1);
  EXPECT_TRUE(ViewCopy::renew(0ms));
  moveTo(2);
  EXPECT_EQ(look(), all(2));
  ViewCopy::use(true);
  EXPECT_EQ(look(), all(1));
  std::thread([]() { EXPECT_EQ(look(), all(2)); }).join();
  EXPECT_TRUE(ViewCopy::renew(0ms));
  EXPECT_EQ(look(), all(2));
}

// A controller can wait for its client as long as it likes.
TEST_F(ViewCopyTest, ALongChangeDoesNotStopTheWindow)
{
  moveTo(1);
  EXPECT_TRUE(ViewCopy::renew(0ms));
  ViewCopy::use(true);
  {
    ViewCopy::Change change;
    moveTo(2);
    EXPECT_FALSE(ViewCopy::renew(5ms));
    EXPECT_EQ(look(), all(1));
  }
  EXPECT_EQ(look(), all(1)); // nobody waited for it any more
  EXPECT_TRUE(ViewCopy::renew(0ms));
  EXPECT_EQ(look(), all(2));
}

TEST_F(ViewCopyTest, ATraceIsWhereItsObjectIs)
{
  load("braitenberg_trace_projection.json");
  DataTraces *traces = Data::instance()->current()->traces();
  ASSERT_NE(traces, nullptr);
  ASSERT_GT(traces->l_size(), 0);
  DataTraceLine *line = *traces->l_begin();

  moveTo(1);
  line->update();
  moveTo(2); // the simulation adds the point of this step later
  EXPECT_TRUE(ViewCopy::renew(0ms));
  ViewCopy::use(true);
  const double seen = line->position().x;
  EXPECT_EQ(line->size(), 1u);
  ViewCopy::use(false);

  EXPECT_NE(line->position().x, seen);
  line->update();
  EXPECT_EQ(line->position().x, seen);
}

// Otherwise a line would lead from the end of the last run to the new start.
TEST_F(ViewCopyTest, TheWindowSeesAResetTogetherWithThePoses)
{
  load("braitenberg_trace_projection.json");
  EXPECT_TRUE(ViewCopy::renew(0ms));
  const int resets = DataTraceLine::resets;
  DataTraceLine::presentResets++;
  EXPECT_EQ(DataTraceLine::resets, resets);
  EXPECT_TRUE(ViewCopy::renew(0ms));
  EXPECT_EQ(DataTraceLine::resets, resets + 1);
}
