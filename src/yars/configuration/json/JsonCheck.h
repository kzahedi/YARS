#ifndef YARS_CONFIGURATION_JSON_JSON_CHECK_H
#define YARS_CONFIGURATION_JSON_JSON_CHECK_H

#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <vector>

namespace yars
{

/// The text of schema/yars-config.schema.json.
extern const char *const CONFIG_SCHEMA;

struct ConfigFindings
{
  std::vector<std::string> errors;   ///< YARS cannot read this
  std::vector<std::string> warnings; ///< YARS reads it, but not as written
};

/**
 * Compares a config (includes already resolved) with the schema. The Data*
 * classes skip names that they do not know and read values with atoi and
 * atof, so without this check a slip of the pen changes the simulation
 * silently. One text per fault: which element, which value, what is allowed,
 * and what YARS does with it, if that can be said.
 *
 * Forms that are read correctly are fine, even if the schema (written for
 * editors) is stricter: "12" for 12, "true" for true, colours without '#',
 * arrays around single elements, {} instead of null.
 *
 * @param frequencies "simulator" and "controller": what is used where none is
 *                    given. YARS says so, because the whole physics and the
 *                    whole behaviour depend on these two.
 */
ConfigFindings checkConfig(const nlohmann::ordered_json &document,
                           const std::map<std::string, int> &frequencies);

/// Legacy spelling -> name of today. JsonParser refuses the legacy ones.
const std::map<std::string, std::string> &retiredElementNames();

/// The text that the Data* classes get for a JSON value.
std::string toAttributeString(const nlohmann::ordered_json &value);

} // namespace yars

#endif // YARS_CONFIGURATION_JSON_JSON_CHECK_H
