#include <yars/configuration/json/JsonCheck.h>

#include <yars/configuration/data/XmlChangeLog.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <regex>
#include <set>
#include <sstream>

using nlohmann::ordered_json;

namespace yars
{

const std::map<std::string, std::string> &retiredElementNames()
{
  static const std::map<std::string, std::string> retired = {
      {"ldr", "light"},
      {"ov", "object_velocity"},
      {"oav", "object_angular_velocity"},
      {"srcAnchor", "source_anchor"},
      {"dstAnchor", "destination_anchor"},
      // camelCase spellings shipped briefly in v0.12.0:
      {"objectVelocity", "object_velocity"},
      {"objectAngularVelocity", "object_angular_velocity"},
      {"sourceAnchor", "source_anchor"},
      {"destinationAnchor", "destination_anchor"},
      // box face textures (legacy first..sixth):
      {"first", "top"},
      {"second", "left"},
      {"third", "bottom"},
      {"fourth", "right"},
      {"fifth", "front"},
      {"sixth", "back"},
  };
  return retired;
}

// All attribute values must be stringified before being handed to
// DataParseAttribute::setValue — the Data* classes' typed accessors
// (intValue/realValue/boolValue) do atoi/atof/"true"-compare on the stored
// string (see docs/planning/json-migration-notes.md §1). XmlToJson always
// emits strings for attribute fields, but be robust to a hand-written or
// hand-edited JSON config that used a native JSON number/bool.
std::string toAttributeString(const ordered_json &value)
{
  if (value.is_string())
    return value.get<std::string>();
  if (value.is_boolean())
    return value.get<bool>() ? "true" : "false";
  // Numbers (and anything else scalar): dump() renders a plain textual
  // form ("3.5", "12", ...) that atof/atoi parse identically to what an
  // XML attribute string would have looked like.
  return value.dump();
}

namespace
{

const ordered_json &schema()
{
  static const ordered_json parsed = ordered_json::parse(CONFIG_SCHEMA);
  return parsed;
}

const ordered_json &referenced(const std::string &reference)
{
  return schema().at(ordered_json::json_pointer(reference.substr(1)));
}

/// "#/definitions/pose" -> "pose", anything else -> ""
std::string definitionName(const ordered_json &rule)
{
  static const std::string prefix = "#/definitions/";
  const std::string reference = rule.value("$ref", "");
  if (reference.rfind(prefix, 0) != 0)
    return "";
  const std::string name = reference.substr(prefix.size());
  return name.find('/') == std::string::npos ? name : "";
}

/// What the schema says about one name inside of an element.
struct Member
{
  std::string child;            ///< the definition, if it may be an element
  const ordered_json *value;    ///< the rule, if it may be a plain value
  std::set<std::string> tagged; ///< the entries, if it is a container
  bool plural = false;          ///< entries of a container need no "#tag"

  explicit Member(const ordered_json &rule) : value(nullptr)
  {
    child = definitionName(rule);
    if (rule.contains("items"))
    {
      const std::string entry = definitionName(rule["items"]);
      plural = !entry.empty();
      if (plural)
        tagged.insert(entry);
      else if (rule["items"].contains("allOf"))
        for (const auto &either : rule["items"]["allOf"][1]["anyOf"])
          tagged.insert(definitionName(either));
    }
    else if (rule.contains("anyOf"))
    {
      for (const auto &either : rule["anyOf"])
      {
        if (!definitionName(either).empty())
          child = definitionName(either);
        else if (either.value("type", "") != "array")
          value = &either;
      }
    }
    else if (child.empty() && rule.contains("$ref"))
    {
      value = &referenced(rule["$ref"].get<std::string>());
    }
    else if (child.empty() && rule.value("type", ordered_json()) != "null")
    {
      value = &rule;
    }
  }
};

std::string join(const std::vector<std::string> &words)
{
  std::string text;
  for (const auto &word : words)
    text += (text.empty() ? "" : ", ") + word;
  return text;
}

/// How many letters have to be changed, added or left out.
int distance(const std::string &a, const std::string &b)
{
  std::vector<int> row(b.size() + 1);
  for (size_t j = 0; j <= b.size(); j++)
    row[j] = static_cast<int>(j);
  for (size_t i = 1; i <= a.size(); i++)
  {
    int diagonal = row[0];
    row[0] = static_cast<int>(i);
    for (size_t j = 1; j <= b.size(); j++)
    {
      const int change = diagonal + (std::tolower(a[i - 1]) != std::tolower(b[j - 1]));
      diagonal = row[j];
      row[j] = std::min({change, row[j] + 1, row[j - 1] + 1});
    }
  }
  return row[b.size()];
}

/// Near enough to be a slip of the pen, and not just as short.
bool similarNames(const std::string &a, const std::string &b)
{
  const int changes = distance(a, b);
  return changes <= 2 && changes * 2 < static_cast<int>(a.size());
}

class Check
{
public:
  Check(ConfigFindings &findings, const std::map<std::string, int> &frequencies)
      : _findings(findings), _frequencies(frequencies)
  {
  }

  void document(const ordered_json &yars)
  {
    element(yars, "yars", "yars");
    if (!given(yars, "version"))
      _warn("yars.version is missing — " + _version() + " is assumed");
    if (!given(yars, "simulator"))
      missingFrequency("simulator", "yars.simulator");
    if (!given(yars, "screens"))
      _warn("yars.screens is missing — no window is opened");
    if (!given(yars, "environment"))
      _warn("yars.environment is missing — there is no ground, and the "
            "gravitation is 0, 0, -9.81");
  }

private:
  ConfigFindings &_findings;
  const std::map<std::string, int> &_frequencies;

  void _warn(const std::string &text) { _findings.warnings.push_back(text); }

  static std::string _version()
  {
    std::ostringstream text;
    text << XmlChangeLog::version();
    return text.str();
  }

  /// Is an element there in one of its forms? "a": {}, "a_b": 1, "#children"
  static bool given(const ordered_json &object, const std::string &name)
  {
    for (const auto &entry : object.items())
    {
      if (entry.key() == name || entry.key().rfind(name + "_", 0) == 0)
        return true;
      if (entry.key() == "#children" && entry.value().is_array())
        for (const auto &child : entry.value())
          if (child.is_object() && child.value("#tag", ordered_json()) == name)
            return true;
    }
    return false;
  }

  void missingFrequency(const std::string &name, const std::string &path)
  {
    const auto used = _frequencies.find(name);
    if (used != _frequencies.end())
      _warn(path + ".frequency is missing — " + std::to_string(used->second) +
            " is used");
  }

  void element(const ordered_json &object, const std::string &name,
               const std::string &path)
  {
    const ordered_json &known = schema()["definitions"][name]["properties"];
    for (const auto &entry : object.items())
    {
      const std::string &key = entry.key();
      if (key == "#tag" || key[0] == '_' || key[0] == '$' ||
          retiredElementNames().count(key) != 0)
        continue;
      if (key == "#children")
        children(entry.value(), name, path);
      else if (known.contains(key))
        member(Member(known[key]), name, key, entry.value(), path + "." + key);
      else
        unknown(key, name, path);
    }
    if (_frequencies.count(name) != 0 && !object.contains("frequency"))
      missingFrequency(name, path);
    if (name == "slider" && !object.contains("type") &&
        object.value("mode", ordered_json("active")) != "passive")
      _warn(path + ".type is missing, but must be " + allowed(*Member(known["type"]).value));
  }

  void unknown(const std::string &key, const std::string &name,
               const std::string &path)
  {
    std::vector<std::string> names;
    std::string similar;
    for (const auto &entry : schema()["definitions"][name]["properties"].items())
    {
      const std::string &candidate = entry.key();
      if (candidate[0] == '$' || candidate[0] == '#')
        continue;
      // "elem_attr" forms double the list and add nothing new
      if (definitionName(entry.value()).empty() && entry.value().contains("$ref"))
      {
        if (similar.empty() && similarNames(key, candidate))
          similar = candidate;
        continue;
      }
      names.push_back(candidate);
      if (similarNames(key, candidate))
        similar = candidate;
    }
    std::string text = "unknown name '" + path + "." + key + "', it is not read — ";
    if (!similar.empty())
      text += "did you mean '" + similar + "'?";
    else if (names.empty())
      text += name + " has no content";
    else
      text += name + " has: " + join(names);
    _warn(text);
  }

  /// The ordered form of an element: "#children": [ { "#tag": ... }, ... ]
  void children(const ordered_json &list, const std::string &name,
                const std::string &path)
  {
    if (!list.is_array())
    {
      _findings.errors.push_back(path + ".#children is " + shortText(list) +
                                 ", but must be an array of objects");
      return;
    }
    const ordered_json &known = schema()["definitions"][name]["properties"];
    int index = 0;
    for (const auto &child : list)
    {
      const std::string place = path + ".#children[" + std::to_string(index++) + "]";
      if (!tagGiven(child, place))
        continue;
      const std::string tag = child["#tag"].get<std::string>();
      if (known.contains(tag))
        member(Member(known[tag]), name, tag, child, place);
      else if (retiredElementNames().count(tag) == 0)
        unknown(tag, name, place);
    }
  }

  bool tagGiven(const ordered_json &child, const std::string &place)
  {
    if (child.is_object() && child.contains("#tag") && child["#tag"].is_string())
      return true;
    _findings.errors.push_back(place + " is " + shortText(child) +
                               ", but must be an object with a \"#tag\" that "
                               "says what it is");
    return false;
  }

  void member(const Member &rule, const std::string &element_,
              const std::string &key, const ordered_json &value,
              const std::string &path)
  {
    if (!rule.tagged.empty())
      container(rule, key, value, path);
    else if (value.is_array() && !value.empty())
      repeated(rule, value, path);
    else if (value.is_object() || (value.is_null() && !rule.child.empty()))
    {
      if (!rule.child.empty())
        element(value.is_null() ? ordered_json::object() : value, rule.child, path);
      else if (rule.value != nullptr)
        _warn(path + " is " + shortText(value) + ", but must be " +
              allowed(*rule.value) + " — it is not read");
    }
    else if (rule.value != nullptr)
      plain(*rule.value, element_, key, value, path);
    else if (!value.is_null() && !value.is_array())
      _warn(path + " is " + shortText(value) + ", but must be " +
            (rule.child.empty() ? "null (its presence is all that counts)"
                                : "an object") +
            " — it is not read");
  }

  void repeated(const Member &rule, const ordered_json &list,
                const std::string &path)
  {
    if (list.front().is_object() && list.front().contains("#tag") &&
        !rule.child.empty())
    {
      children(list, rule.child, path);
      return;
    }
    int index = 0;
    for (const auto &entry : list)
    {
      const std::string place = path + "[" + std::to_string(index++) + "]";
      if (rule.child.empty())
      {
        _findings.errors.push_back(path + " is an array, but must be " +
                                   (rule.value ? allowed(*rule.value) : "null"));
        return;
      }
      if (entry.is_object())
        element(entry, rule.child, place);
      else if (entry.is_array() && entry.empty())
        _warn(place + " is [], but must be an object — it is not read");
      else if (!entry.is_null())
        _findings.errors.push_back(place + " is " + shortText(entry) +
                                   ", but must be an object");
    }
  }

  /// sensors, actuators and robots
  void container(const Member &rule, const std::string &key,
                 const ordered_json &value, const std::string &path)
  {
    if (value.is_object())
    {
      for (const auto &entry : value.items())
      {
        const std::string &name = entry.key();
        if (name == "#children" && entry.value().is_array())
          container(rule, key, entry.value(), path);
        else if (rule.tagged.count(name) != 0)
          member(Member(ordered_json{{"$ref", "#/definitions/" + name}}), key, name,
                 entry.value(), path + "." + name);
        else if (name[0] != '#' && name[0] != '_' && name[0] != '$')
          unknownEntry(name, rule, key, path + "." + name);
      }
      return;
    }
    if (!value.is_array())
    {
      if (!value.is_null())
        _warn(path + " is " + shortText(value) +
              ", but must be an array of objects — it is not read");
      return;
    }

    const bool tagged = !value.empty() && value.front().is_object() &&
                        value.front().contains("#tag");
    int index = 0;
    for (const auto &entry : value)
    {
      const std::string place = path + "[" + std::to_string(index++) + "]";
      if (tagged && (!rule.plural || (entry.is_object() && entry.contains("#tag"))))
      {
        if (!tagGiven(entry, place))
          continue;
        const std::string tag = entry["#tag"].get<std::string>();
        if (rule.tagged.count(tag) != 0)
          element(entry, tag, place);
        else if (retiredElementNames().count(tag) == 0)
          unknownEntry(tag, rule, key, place);
      }
      else if (!entry.is_object())
      {
        if (entry.is_array() && entry.empty())
          _warn(place + " is [], but must be an object — it is not read");
        else if (!entry.is_null())
          _findings.errors.push_back(place + " is " + shortText(entry) +
                                     ", but must be an object");
      }
      // the always-arrays form: "robots": [ { "robot": [ ... ] } ]
      else if (!rule.plural || entry.contains(*rule.tagged.begin()))
        container(rule, key, entry, place);
      else
        element(entry, *rule.tagged.begin(), place);
    }
  }

  void unknownEntry(const std::string &name, const Member &rule,
                    const std::string &key, const std::string &place)
  {
    std::string similar;
    for (const auto &candidate : rule.tagged)
      if (similarNames(name, candidate))
        similar = candidate;
    _warn("unknown entry '" + name + "' in " + key + " (" + place +
          "), it is not read — " +
          (similar.empty() ? key + " can be: " +
                                 join({rule.tagged.begin(), rule.tagged.end()})
                           : "did you mean '" + similar + "'?"));
  }

  void plain(const ordered_json &rule, const std::string &element_,
             const std::string &key, const ordered_json &value,
             const std::string &path)
  {
    const std::string consequence = problem(rule, element_, key, value);
    if (consequence == "-")
      return;
    const std::string message = path + " is " + shortText(value) +
                                ", but must be " + allowed(rule);
    // A hinge cannot be built without its type (a slider can)
    if (key == "type" && element_ == "hinge")
      _findings.errors.push_back(message);
    else
      _warn(message + (consequence.empty() ? "" : " — ") + consequence);
  }

  /// "-" if the value is fine, else what YARS makes out of it ("": unsaid)
  std::string problem(const ordered_json &rule, const std::string &element_,
                      const std::string &key, const ordered_json &value)
  {
    if (value.is_null() || value.is_array())
      return "it is not read";
    const std::string text = toAttributeString(value);

    if (rule.contains("enum"))
      return std::find(rule["enum"].begin(), rule["enum"].end(), text) !=
                     rule["enum"].end()
                 ? "-"
                 : "";

    if (rule.contains("pattern"))
    {
      const std::string pattern = rule["pattern"].get<std::string>();
      if (std::regex_match(text, std::regex(pattern)) ||
          std::regex_match("#" + text, std::regex(pattern)))
        return "-";
      if (key == "version" && std::count(text.begin(), text.end(), '.') < 2)
        return _version() + " is assumed";
      return "";
    }

    const ordered_json &type = rule["type"];
    if (type.is_array() || type == "string")
      return "-"; // any plain value can be read as a text
    if (type == "boolean")
      return text == "true" || text == "false" ? "-" : "it is read as false";

    char *end = nullptr;
    const double number = std::strtod(text.c_str(), &end);
    while (end != nullptr && std::isspace(static_cast<unsigned char>(*end)))
      end++;
    const bool complete = !value.is_boolean() && end != text.c_str() &&
                          *end == '\0' && std::isfinite(number);
    if (type == "number")
    {
      if (complete)
        return "-";
      std::ostringstream read;
      read << "it is read as " << std::atof(text.c_str());
      return read.str();
    }

    const int read = std::atoi(text.c_str());
    const bool inside = read >= rule.value("minimum", read) &&
                        read <= rule.value("maximum", read);
    if (complete && number == read && inside)
      return "-";
    if (!inside && key == "frequency" && _frequencies.count(element_) != 0)
      return std::to_string(_frequencies.at(element_)) + " is used";
    if (!inside && rule.contains("default"))
      return rule["default"].dump() + " is used";
    return "it is read as " + std::to_string(read);
  }

  static std::string allowed(const ordered_json &rule)
  {
    if (rule.contains("enum"))
    {
      std::vector<std::string> words;
      for (const auto &word : rule["enum"])
        words.push_back(word.dump());
      return "one of " + join(words);
    }
    if (rule.contains("examples"))
      return "like " + rule["examples"][0].dump();
    const ordered_json &type = rule["type"];
    if (type == "integer" && rule.contains("minimum"))
      return "a whole number of at least " + rule["minimum"].dump();
    if (type == "integer")
      return "a whole number";
    if (type == "number")
      return "a number";
    if (type == "boolean")
      return "true or false";
    return "a text";
  }

  /// The value as it is written in the file, but not a whole robot
  static std::string shortText(const ordered_json &value)
  {
    if (value.is_object() && !value.empty())
      return "an object";
    if (value.is_array() && !value.empty())
      return "an array";
    std::string text =
        value.dump(-1, ' ', false, ordered_json::error_handler_t::replace);
    if (text.size() > 60)
      text = text.substr(0, 57) + "...";
    return text;
  }
};

} // namespace

ConfigFindings checkConfig(const ordered_json &document,
                           const std::map<std::string, int> &frequencies)
{
  ConfigFindings findings;
  Check(findings, frequencies).document(document.at("yars"));
  return findings;
}

} // namespace yars
