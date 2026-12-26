#include <gtest/gtest.h>

#include <yars/configuration/YarsConfiguration.h>
#include <yars/configuration/data/DataRobotSimulationDescription.h>
#include <yars/configuration/json/JsonParser.h>
#include <yars/util/YarsErrorHandler.h>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using nlohmann::ordered_json;

namespace
{

// Two spheres and a muscle between them, nothing missing.
const char *const COMPLETE = R"({"yars": {
  "version": "0.8.41",
  "simulator": {"frequency": 100},
  "screens": {},
  "environment": {},
  "robots": [{
    "name": "robot",
    "body": {"sphere": [
      {"name": "upper", "dimension_radius": 0.1, "physics": {"mass_kg": 0.0},
       "visualisation": {"texture_name": "YARS/Blue"}},
      {"name": "lower", "dimension_radius": 0.1, "physics": {"mass_kg": 0.1},
       "visualisation": {"texture_name": "YARS/Blue"}}]},
    "actuators": [{
      "#tag": "muscle", "name": "biceps",
      "source_name": "upper", "destination_name": "lower",
      "source_anchor": {"sphere": {"name": "a", "dimension_radius": 0.05, "physics": {"mass_kg": 0.01},
                                   "visualisation": {"texture_name": "YARS/Blue"}}},
      "destination_anchor": {"sphere": {"name": "b", "dimension_radius": 0.05, "physics": {"mass_kg": 0.01},
                                        "visualisation": {"texture_name": "YARS/Blue"}}},
      "force_max": 2.0, "velocity_max": 0.5,
      "mapping": {"min": 0, "max": 1}, "deflection": {"min": -0.5, "max": 0.5}}]
  }]
}})";

class ConfigurationCheck : public ::testing::Test
{
  protected:
    void SetUp() override
    {
      // Some examples plot. With a window YARS ends if there is no display to
      // plot on, which is so on a build server.
      _visualisation = __YARS_GET_USE_VISUALISATION;
      __YARS_SET_USE_VISUALISATION(false);
      _folder = std::filesystem::path(::testing::TempDir()) /
                (std::string("configuration-check-") +
                 ::testing::UnitTest::GetInstance()->current_test_info()->name());
      std::filesystem::create_directories(_folder);
      config = ordered_json::parse(COMPLETE);
    }

    void TearDown() override
    {
      __YARS_SET_USE_VISUALISATION(_visualisation);
      std::filesystem::remove_all(_folder);
    }

    ordered_json &at(const std::string &place)
    {
      return config[ordered_json::json_pointer("/yars" + place)];
    }

    ordered_json &muscle() { return at("/robots/0/actuators/0"); }

    // Reads config. False with the messages in errors if it is refused.
    bool read()
    {
      const std::string file = (_folder / "config.json").string();
      std::ofstream(file) << config.dump(2);
      errors.clear();
      warnings.clear();
      root = std::make_unique<DataRobotSimulationDescription>();
      return yars::parseJsonConfig(file, root.get(), errors,
                                   [this](const std::string &w) { warnings.push_back(w); });
    }

    // Exactly one message, and it names all parts
    static void expectOne(const std::vector<std::string> &messages,
                          const std::vector<std::string> &parts)
    {
      ASSERT_EQ(messages.size(), 1u) << ::testing::PrintToString(messages);
      for (const std::string &part : parts)
        EXPECT_NE(messages[0].find(part), std::string::npos)
            << "expected: " << part << "\nmessage:  " << messages[0];
    }

    void expectWarning(const std::vector<std::string> &parts)
    {
      EXPECT_TRUE(read()) << ::testing::PrintToString(errors);
      expectOne(warnings, parts);
    }

    void expectRefused(const std::vector<std::string> &parts)
    {
      EXPECT_FALSE(read());
      expectOne(errors, parts);
    }

    ordered_json config;
    std::unique_ptr<DataRobotSimulationDescription> root;
    std::vector<std::string> errors, warnings;

  private:
    std::filesystem::path _folder;
    bool _visualisation = true;
};

} // namespace

TEST_F(ConfigurationCheck, NothingToSayAboutACompleteConfig)
{
  EXPECT_TRUE(read()) << ::testing::PrintToString(errors);
  EXPECT_TRUE(warnings.empty()) << ::testing::PrintToString(warnings);
}

TEST_F(ConfigurationCheck, NothingToSayAboutTheExamples)
{
  std::ifstream list(std::string(YARS_PROJECT_ROOT) + "/tests/json_corpus.txt");
  ASSERT_TRUE(list.good());
  std::string line;
  int files = 0;
  while (std::getline(list, line))
  {
    if (line.empty() || line[0] == '#') continue;
    std::ifstream file(std::string(YARS_PROJECT_ROOT) + "/" + line);
    ASSERT_TRUE(file.good()) << line;
    config = ordered_json::parse(file);
    if (config.dump().find("\"$include\"") != std::string::npos) continue;
    // Controllers are libraries, which a unit test does not have
    if (config["yars"].contains("robots"))
      for (auto &robot : config["yars"]["robots"])
        if (robot.is_object()) robot.erase("controller");
    read();
    EXPECT_TRUE(warnings.empty()) << line << ": " << ::testing::PrintToString(warnings);
    files++;
  }
  EXPECT_GT(files, 10);
}

TEST_F(ConfigurationCheck, MissingPartsGetDefaults)
{
  for (const std::string part : {"version", "simulator", "screens", "environment"})
  {
    config = ordered_json::parse(COMPLETE);
    config["yars"].erase(part);
    expectWarning({"yars." + part, "is missing"});
    // YARS works with a copy; this one ended in a NULL pointer
    const std::unique_ptr<DataRobotSimulationDescription> copy(root->copy());
    EXPECT_NE(copy->simulator(), nullptr);
    EXPECT_NE(copy->screens(), nullptr);
    EXPECT_NE(copy->environment(), nullptr);
    EXPECT_NE(copy->robots(), nullptr);
  }
}

TEST_F(ConfigurationCheck, NoRobots)
{
  at("/robots") = ordered_json::array();
  EXPECT_TRUE(read()) << ::testing::PrintToString(errors);
}

TEST_F(ConfigurationCheck, PhysicsFrequency)
{
  EXPECT_TRUE(read());
  EXPECT_DOUBLE_EQ(root->simulator()->stepSize(), 0.01);

  at("/simulator").erase("frequency");
  expectWarning({"yars.simulator.frequency is missing", "100"});
  EXPECT_EQ(root->simulator()->simulatorFrequency(), 100);
  EXPECT_DOUBLE_EQ(root->simulator()->stepSize(), 0.01);

  for (const ordered_json &wrong : {ordered_json(0), ordered_json(-5), ordered_json("abc")})
  {
    at("/simulator/frequency") = wrong;
    expectWarning({"yars.simulator.frequency is " + wrong.dump(), "at least 1", "100 is used"});
    EXPECT_DOUBLE_EQ(root->simulator()->stepSize(), 0.01);
  }
}

TEST_F(ConfigurationCheck, UnknownNames)
{
  at("/simulator/frequenzy") = 200;
  expectWarning({"'yars.simulator.frequenzy'", "not read", "did you mean 'frequency'?"});

  config = ordered_json::parse(COMPLETE);
  muscle()["_remark"] = "names with an underscore in front are remarks";
  EXPECT_TRUE(read());
  EXPECT_TRUE(warnings.empty()) << ::testing::PrintToString(warnings);
}

TEST_F(ConfigurationCheck, WrongValues)
{
  muscle()["force"] = {{"max", "much"}};
  muscle().erase("force_max");
  expectWarning({"force.max is \"much\"", "a number", "read as 0"});

  config = ordered_json::parse(COMPLETE);
  at("/robots/0/body/sphere/0/visualise") = "yes";
  expectWarning({"visualise is \"yes\"", "read as false"});
}

TEST_F(ConfigurationCheck, MuscleWithoutItsObjects)
{
  for (const std::string end : {"source", "destination"})
  {
    config = ordered_json::parse(COMPLETE);
    muscle()[end + "_name"] = "nobody";
    expectRefused({"biceps", end, "nobody"});

    config = ordered_json::parse(COMPLETE);
    muscle().erase(end + "_anchor");
    expectRefused({"biceps", end + "_anchor"});
  }
}

TEST_F(ConfigurationCheck, JointTypes)
{
  muscle() = {{"#tag", "hinge"}, {"name", "knee"}, {"type", "positoinal"}, {"mode", "active"},
              {"source_name", "upper"}, {"destination_name", "lower"}};
  expectRefused({"type is \"positoinal\"", "must be one of", "velocity"});
  muscle().erase("type");
  expectRefused({"knee", "needs a type", "velocity"});

  // YARS always started with these
  muscle()["#tag"] = "slider";
  expectWarning({"type is missing", "positional", "velocity"});
  muscle()["type"] = "positoinal";
  expectWarning({"type is \"positoinal\"", "must be one of", "positional"});
  muscle()["mode"] = "passive";
  muscle().erase("type");
  EXPECT_TRUE(read());
  EXPECT_TRUE(warnings.empty()) << ::testing::PrintToString(warnings);
}

#ifndef _MSC_VER

TEST(ErrorHandler, LongMessagesAreComplete)
{
  const std::string text(1000, 'x');
  EXPECT_EXIT(YarsErrorHandler::push("%s, %d and the end", text.c_str(), 42),
              ::testing::ExitedWithCode(255), "xxx, 42 and the end");
}

#endif // _MSC_VER
