#include <gtest/gtest.h>

#include <yars/configuration/data/Data.h>
#include <yars/configuration/json/JsonParser.h>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

// Every body can wear a mesh. The robots of the simulation are copies of those in the file, and they wear it too.
TEST(MeshCopy, EveryKindOfBodyKeepsItsMesh)
{
  using json = nlohmann::json;
  auto body = [](const std::string &name, json shape) {
    shape["name"] = name;
    shape["physics"] = {{"mass_kg", 1.0}};
    shape["visualisation"] = {{"mesh_name", name + ".mesh"}};
    return shape;
  };
  json config = {{"yars", {{"version", "0.8.41"},
    {"simulator", {{"frequency", 100}}},
    {"environment", {{"name", "nothing"}}},
    {"robots", {{{"name", "dressed"}, {"body", {
      {"box", {body("box", {{"dimension", {{"width", 1}, {"depth", 1}, {"height", 1}}}})}},
      {"sphere", {body("sphere", {{"dimension_radius", 1}})}},
      {"cylinder", {body("cylinder", {{"dimension", {{"radius", 1}, {"height", 1}}}})}},
      {"capsule", {body("capsule", {{"dimension", {{"radius", 1}, {"height", 1}}}})}}}}}}}}}};

  const std::string file = ::testing::TempDir() + "mesh-copy.json";
  std::ofstream(file) << config;
  Data::instance()->clear();
  std::vector<std::string> errors;
  const bool read = yars::parseJsonConfig(file, Data::instance()->newSpecification(), errors);
  std::filesystem::remove(file);
  ASSERT_TRUE(read) << (errors.empty() ? "" : errors.front());
  Data::instance()->initialise();

  DataRobot *robot = *Data::instance()->current()->robots()->begin();
  ASSERT_EQ(robot->g_size(), 4);
  for (auto g = robot->g_begin(); g != robot->g_end(); ++g)
  {
    ASSERT_EQ((*g)->m_size(), 1) << (*g)->name();
    EXPECT_EQ((*(*g)->m_begin())->name(), (*g)->name() + ".mesh");
  }
  Data::instance()->clear();
}
