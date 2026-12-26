#include <gtest/gtest.h>

#include <yars/configuration/data/DataRobotSimulationDescription.h>
#include <yars/configuration/json/JsonParser.h>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using nlohmann::ordered_json;

namespace
{

// YARS works with a copy of what it has read, and a reset takes the values
// from there again. After both, everything must be as it was read.
class Reset : public ::testing::Test
{
  protected:
    void SetUp() override
    {
      const ordered_json noise = {{"module", "white"},
                                  {"parameter", {{{"name", "mean"}, {"value", 0.125}},
                                                 {{"name", "sigma"}, {"value", 0.0}}}}};
      const auto range = [](double min, double max) -> ordered_json { return {{"min", min}, {"max", max}}; };
      const auto axis = [&](const std::string &type, const std::string &what, const ordered_json &domain,
                            const ordered_json &mapping) -> ordered_json
      { return {{"type", type}, {what, {{"domain", domain}, {"mapping", mapping}, {"noise", noise}}}}; };

      ordered_json sensors = ordered_json::array();
      sensors.push_back({{"#tag", "generic"},
                         {"x", axis("angular", "deflection", range(-5, 20), range(-1, 1))},
                         {"y", axis("linear", "velocity", range(-3, 7), range(-2, 4))},
                         {"z", axis("angular", "deflection", range(-25, 35), range(0, 1))}});
      sensors.push_back({{"#tag", "proximity"}, {"distance_meter", 0.7}, {"mapping", range(1, -1)}});
      sensors.push_back({{"#tag", "light"}, {"mapping", range(-1, 1)}});
      sensors.push_back({{"#tag", "deflection"}, {"domain", range(-30, 40)}, {"mapping", range(-1, 1)}});
      sensors.push_back({{"#tag", "velocity"}, {"max", 5}, {"domain", range(-4, 6)}, {"mapping", range(-1, 1)}});
      for (const std::string tag : {"position", "orientation", "object_velocity", "object_angular_velocity"})
        sensors.push_back({{"#tag", tag}, {"coordinates", {{"x", true}, {"y", false}, {"z", true}}},
                           {"mapping", range(-1, 1)}});
      sensors.push_back({{"#tag", "binaryContact"}, {"domain", range(0, 1)}, {"mapping", range(-1, 1)}});
      sensors.push_back({{"#tag", "muscle"},
                         {"#children", {{{"#tag", "domain"}, {"min", 0}, {"max", 5}},
                                        {{"#tag", "mapping"}, {"min", 0}, {"max", 3}},
                                        {{"#tag", "domain"}, {"min", -1}, {"max", 2}},
                                        {{"#tag", "mapping"}, {"min", -1}, {"max", 1}}}}});
      for (auto &sensor : sensors)
      {
        sensor["name"] = "sensor " + sensor["#tag"].get<std::string>();
        if (sensor["#tag"] == "muscle")
        {
          sensor["#children"].push_back({{"#tag", "object"}, {"name", "ball"}});
          continue;
        }
        sensor["object_name"] = "ball";
        if (sensor["#tag"] != "generic") sensor["noise"] = noise;
        if (sensor["#tag"] != "generic") sensor["filter"] = {{"module", "mean"}};
      }

      const auto body = [&](const std::string &name, const ordered_json &dimension) -> ordered_json
      { return {{"name", name}, {"dimension", dimension}, {"pose", {{"x", 1.5}, {"gamma", 30}}},
                {"visualisation", {{"texture_name", "YARS/Blue"}}},
                {"physics", {{"mass_kg", 0.3}, {"friction", {{"dynamic", 0.4}}}}}}; };
      ordered_json box = body("block", {{"width", 1}, {"height", 2}, {"depth", 3}});
      box.erase("visualisation");
      const ordered_json config = {
          {"yars",
           {{"version", "0.8.41"},
            {"simulator", {{"frequency", 100}}},
            {"screens", ordered_json::object()},
            {"environment", ordered_json::object()},
            {"robots",
             {{{"name", "robot"},
               {"body", {{"sphere", body("ball", {{"radius", 0.1}})},
                         {"cylinder", body("wheel", {{"radius", 0.1}, {"height", 0.2}})},
                         {"capsule", body("pill", {{"radius", 0.1}, {"height", 0.2}})},
                         {"box", box}}},
               {"sensors", sensors}}}}}}};

      _file = std::filesystem::path(::testing::TempDir()) /
              (std::string("reset-") +
               ::testing::UnitTest::GetInstance()->current_test_info()->name() + ".json");
      std::ofstream(_file) << config.dump(2);
      // read and used are as in Data
      std::vector<std::string> errors;
      read = new DataRobotSimulationDescription();
      ASSERT_TRUE(yars::parseJsonConfig(_file.string(), read, errors, [](const std::string &) {}))
          << ::testing::PrintToString(errors);
      used = read->copy();
      ASSERT_EQ(sensorsOf(read).size(), sensors.size());
    }

    void TearDown() override { std::filesystem::remove(_file); }

    static std::vector<DataSensor *> sensorsOf(DataRobotSimulationDescription *d)
    {
      DataRobot *robot = d->robots()->front();
      return {robot->s_begin(), robot->s_end()};
    }

    static std::vector<DataObject *> objectsOf(DataRobotSimulationDescription *d)
    {
      DataRobot *robot = d->robots()->front();
      return {robot->o_begin(), robot->o_end()};
    }

    // What a sensor tells about itself, and what it makes out of some values
    static std::string behaviour(DataSensor *sensor)
    {
      std::ostringstream text;
      text << sensor->type() << " " << sensor->name() << " " << sensor->object() << " " << sensor->dimension() << "\n";
      for (int i = 0; i < sensor->dimension(); i++)
      {
        const Domain in = sensor->getInternalDomain(i), out = sensor->getExternalDomain(i);
        text << i << " " << sensor->logName(i) << " internal " << in.min << " " << in.max
             << " external " << out.min << " " << out.max;
        for (const double value : {-100.0, -0.2, 0.0, 0.1, 0.5, 100.0})
        {
          sensor->setInternalValue(i, value);
          text << " " << sensor->internalValue(i) << "->" << sensor->externalValue(i);
        }
        text << "\n";
      }
      return text.str();
    }

    void expectAsRead(const std::string &when)
    {
      const auto expected = sensorsOf(read), sensors = sensorsOf(used);
      ASSERT_EQ(expected.size(), sensors.size());
      for (size_t i = 0; i < sensors.size(); i++)
        EXPECT_EQ(behaviour(sensors[i]), behaviour(expected[i])) << when;
    }

    // Both sides delete what they hold
    void expectNothingShared()
    {
      const auto original = sensorsOf(read), sensors = sensorsOf(used);
      for (size_t i = 0; i < sensors.size(); i++)
      {
        if (original[i]->filter() == nullptr) continue;
        ASSERT_NE(sensors[i]->filter(), nullptr) << sensors[i]->name();
        EXPECT_NE(sensors[i]->filter(), original[i]->filter()) << sensors[i]->name();
      }
      const auto from = objectsOf(read), objects = objectsOf(used);
      ASSERT_EQ(objects.size(), 4u);
      for (size_t i = 0; i < objects.size(); i++)
      {
        EXPECT_NE(objects[i]->physics(), from[i]->physics()) << objects[i]->name();
        EXPECT_DOUBLE_EQ(objects[i]->physics()->mass(), from[i]->physics()->mass());
        EXPECT_DOUBLE_EQ(objects[i]->physics()->friction(), from[i]->physics()->friction());
      }
    }

    DataRobotSimulationDescription *read = nullptr, *used = nullptr;

  private:
    std::filesystem::path _file;
};

} // namespace

TEST_F(Reset, SensorsOfACopy)
{
  expectAsRead("copy");
  expectNothingShared();
}

TEST_F(Reset, SensorsAfterReset)
{
  for (const std::string when : {"first reset", "second reset"})
  {
    used->resetTo(read);
    expectAsRead(when);
  }
}

TEST_F(Reset, NothingIsShared)
{
  used->resetTo(read);
  expectNothingShared();
}
