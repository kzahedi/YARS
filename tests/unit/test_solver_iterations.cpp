#include <gtest/gtest.h>

#include <yars/configuration/data/DataRobotSimulationDescription.h>
#include <yars/configuration/json/JsonParser.h>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace
{

class SolverIterations : public ::testing::Test
{
  protected:
    void SetUp() override
    {
      _folder = std::filesystem::path(::testing::TempDir()) /
                (std::string("solver-iterations-") +
                 ::testing::UnitTest::GetInstance()->current_test_info()->name());
      std::filesystem::create_directories(_folder);
    }

    void TearDown() override { std::filesystem::remove_all(_folder); }

    void write(const std::string &name, const std::string &text)
    {
      std::ofstream(_folder / name) << text;
    }

    // Parses a config with the given text inside "simulator". Returns the
    // solver iterations, or -1 with the message in error.
    int parse(const std::string &simulator)
    {
      write("config.json", "{\"yars\": {\"version\": \"0.8.41\", \"simulator\": {" +
                               simulator + "}}}");
      DataRobotSimulationDescription root;
      std::vector<std::string> errors;
      error.clear();
      if (!yars::parseJsonConfig((_folder / "config.json").string(), &root, errors))
      {
        for (const std::string &e : errors)
          error += e;
        return -1;
      }
      // YARS works with a copy of what it has read.
      const std::unique_ptr<DataSimulator> copy(root.simulator()->copy());
      return copy->getSolverIterations();
    }

    void expectError(const std::string &simulator,
                     const std::vector<std::string> &parts)
    {
      EXPECT_EQ(parse(simulator), -1) << simulator;
      for (const std::string &part : parts)
        EXPECT_NE(error.find(part), std::string::npos)
            << simulator << "\nexpected: " << part << "\nmessage:  " << error;
    }

    std::string error;

  private:
    std::filesystem::path _folder;
};

} // namespace

TEST_F(SolverIterations, ExplicitForm)
{
  EXPECT_EQ(parse(R"("frequency": 200, "solver": {"iterations": 250})"), 250);
  EXPECT_EQ(parse(R"("solver": {"iterations": 1})"), 1);
  EXPECT_EQ(parse(R"("solver": {"iterations": 10000})"), 10000);
}

TEST_F(SolverIterations, ShorthandMeansTheSame)
{
  EXPECT_EQ(parse(R"("frequency": 200, "solver_iterations": 250)"), 250);
}

TEST_F(SolverIterations, TenIfMissing)
{
  EXPECT_EQ(parse(R"("frequency": 200)"), 10);
  EXPECT_EQ(parse(R"("solver": {})"), 10);
  EXPECT_EQ(parse(R"("solver": null)"), 10);
}

// Accepted before, and still the same whole number.
TEST_F(SolverIterations, OlderSpellingsOfWholeNumbers)
{
  EXPECT_EQ(parse(R"("solver": [{"iterations": "250"}])"), 250);
  EXPECT_EQ(parse(R"("solver_iterations": "250")"), 250);
  EXPECT_EQ(parse(R"("solver_iterations": 250.0)"), 250);
}

TEST_F(SolverIterations, WrongValuesAreNamed)
{
  const std::vector<std::string> values = {
      "0", "-1", "10001", "12.5", "4294967306", "1e300", "\"many\"", "\"\"",
      "\"12.5\"", "\"250x\"", "true", "null", "[250]", "{}"};
  for (const std::string &value : values)
  {
    const std::string shown = value == "1e300" ? "1e+300" : value;
    const std::string allowed = " is " + shown + ", but must be a whole number from 1 to 10000";
    expectError("\"solver\": {\"iterations\": " + value + "}",
                {"config.json: solver.iterations" + allowed});
    expectError("\"solver_iterations\": " + value,
                {"config.json: solver_iterations" + allowed});
  }
}

TEST_F(SolverIterations, SolverMustBeAnObject)
{
  expectError(R"("solver": 250)", {"solver is 250", "\"iterations\""});
  expectError(R"("solver": [250])", {"solver is 250", "\"iterations\""});
}

TEST_F(SolverIterations, UnknownNamesAreNotIgnored)
{
  expectError(R"("solver": {"iteration": 250})", {"unknown name 'solver.iteration'"});
  expectError(R"("solver_iteration": 250)", {"unknown name 'solver_iteration'"});
}

TEST_F(SolverIterations, GivenTwiceIsAnError)
{
  const std::string twice = "solver is given more than once";
  expectError(R"("solver": {"iterations": 250}, "solver_iterations": 10)", {twice});
  expectError(R"("solver_iterations": 250, "solver": {"iterations": 250})", {twice});
  expectError(R"("solver": [{"iterations": 250}, {"iterations": 10}])", {twice});
}

TEST_F(SolverIterations, ChecksWhatAnIncludeBrings)
{
  write("explicit.json", R"({"frequency": 200, "solver": {"iterations": 250}})");
  EXPECT_EQ(parse(R"("$include": "explicit.json")"), 250);
  EXPECT_EQ(parse(R"("$include": "explicit.json", "solver": {"iterations": 30})"), 30);
  expectError(R"("$include": "explicit.json", "solver_iterations": 30)",
              {"solver is given more than once"});
}

TEST_F(SolverIterations, ChecksOrderedChildren)
{
  EXPECT_EQ(parse(R"("#children": [{"#tag": "solver", "iterations": 250}])"), 250);
  expectError(R"("#children": [{"#tag": "solver", "iterations": 0}])",
              {"solver.iterations is 0"});
}

// Only the simulator part: the rest needs the controller libraries.
TEST_F(SolverIterations, EveryConfigThatComesWithYars)
{
  const std::filesystem::path root(YARS_PROJECT_ROOT);
  std::ifstream corpus(root / "tests" / "json_corpus.txt");
  int configs = 0;
  std::string name;
  while (std::getline(corpus, name))
  {
    if (name.empty() || name[0] == '#')
      continue;
    std::ifstream file(root / name);
    const auto simulator =
        nlohmann::ordered_json::parse(file).at("yars").at("simulator");
    const std::string text = simulator.dump();
    EXPECT_EQ(parse(text.substr(1, text.size() - 2)),
              simulator.at("solver").at("iterations").get<int>())
        << name << ": " << error;
    configs++;
  }
  EXPECT_GT(configs, 0);
}
