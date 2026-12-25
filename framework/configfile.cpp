#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "framework/configfile.h"
#include "framework/filesystem.h"
#include "framework/logger.h"
#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <list>
#include <optional>
#include <physfs.h>
#include <set>
#include <string>
#include <variant>

namespace OpenApoc
{

static ConfigFile *configInstance = nullptr;

ConfigFile &ConfigFile::getInstance()
{
	if (!configInstance)
		configInstance = new ConfigFile();
	return *configInstance;
}

namespace
{

UString trim(const UString &str)
{
	const auto first = str.find_first_not_of(" \t\r\n");
	if (first == UString::npos)
		return "";
	const auto last = str.find_last_not_of(" \t\r\n");
	return str.substr(first, last - first + 1);
}

} // namespace

class ConfigFileImpl
{
  private:
	using OptionValue = std::variant<int, float, bool, UString>;

	struct OptionDefinition
	{
		// "Section.Name", or just "Name" for options in the unnamed section
		UString key;
		UString shortName;
		UString description;
		// Options without a default value are flags, which don't take a value
		std::optional<OptionValue> defaultValue;
	};

	// Sections are sorted by name, options are kept in the order they were added
	std::map<UString, std::vector<OptionDefinition>> optionSections;
	// Values from the command line, or the config file if not on the command line
	std::map<UString, OptionValue> parsedValues;
	// Flags given on the command line
	std::set<UString> setFlags;
	// Options given a value on the command line
	std::set<UString> commandLineKeys;
	bool parsed;
	std::vector<UString> positionalArgNames;
	UString programName;

	using ModifiedOptionT = OptionValue;
	std::map<UString, ModifiedOptionT> modifiedOptions;

	struct ToStringVisitor
	{
		using result_type = UString;
		UString operator()(const int &operand) const { return Strings::fromInteger(operand); }
		UString operator()(const float &operand) const { return Strings::fromFloat(operand); }
		UString operator()(const bool &operand) const { return operand ? "1" : "0"; }
		UString operator()(const UString &str) const { return str; }
	};

	const OptionDefinition *findOption(const UString &key) const
	{
		for (const auto &section : optionSections)
		{
			for (const auto &option : section.second)
			{
				if (option.key == key)
					return &option;
			}
		}
		return nullptr;
	}

	const OptionDefinition *findShortOption(const UString &shortName) const
	{
		for (const auto &section : optionSections)
		{
			for (const auto &option : section.second)
			{
				if (!option.shortName.empty() && option.shortName == shortName)
					return &option;
			}
		}
		return nullptr;
	}

	// Parses 'text' as the type of the option's default value
	static bool parseValue(const OptionDefinition &option, const UString &text, OptionValue &value)
	{
		switch (option.defaultValue->index())
		{
			case 0: // int
			{
				errno = 0;
				char *end = nullptr;
				const long parsedInt = std::strtol(text.c_str(), &end, 10);
				if (text.empty() || *end != '\0' || errno == ERANGE || parsedInt < INT_MIN ||
				    parsedInt > INT_MAX)
					return false;
				value = static_cast<int>(parsedInt);
				return true;
			}
			case 1: // float
			{
				errno = 0;
				char *end = nullptr;
				const float parsedFloat = std::strtof(text.c_str(), &end);
				if (text.empty() || *end != '\0' || errno == ERANGE)
					return false;
				value = parsedFloat;
				return true;
			}
			case 2: // bool
			{
				const auto lower = to_lower(text);
				if (lower.empty() || lower == "on" || lower == "yes" || lower == "1" ||
				    lower == "true")
					value = true;
				else if (lower == "off" || lower == "no" || lower == "0" || lower == "false")
					value = false;
				else
					return false;
				return true;
			}
			default: // string
				value = text;
				return true;
		}
	}

	// Accepts "--key=value", "--key value", "-k", "-k value", "-kvalue", "--" and positional
	// arguments. Unknown options are ignored. Returns false and sets 'error' on failure.
	bool parseCommandLine(int argc, const char *const argv[], UString &error)
	{
		size_t nextPositional = 0;
		bool onlyPositional = false;
		for (int i = 1; i < argc; i++)
		{
			const UString arg = argv[i];
			if (!onlyPositional && arg == "--")
			{
				onlyPositional = true;
				continue;
			}

			const OptionDefinition *option = nullptr;
			UString value;
			bool hasValue = false;
			if (!onlyPositional && arg.size() > 2 && arg.compare(0, 2, "--") == 0)
			{
				auto name = arg.substr(2);
				const auto equals = name.find('=');
				if (equals != UString::npos)
				{
					value = name.substr(equals + 1);
					name = name.substr(0, equals);
					hasValue = true;
				}
				option = findOption(name);
			}
			else if (!onlyPositional && arg.size() > 1 && arg[0] == '-')
			{
				option = findShortOption(arg.substr(1, 1));
				if (arg.size() > 2)
				{
					value = arg.substr(2);
					hasValue = true;
				}
			}
			else
			{
				if (nextPositional >= positionalArgNames.size())
				{
					error = "too many positional options have been specified on the command line";
					return false;
				}
				parsedValues[positionalArgNames[nextPositional++]] = arg;
				continue;
			}

			if (!option)
			{
				LogWarning("Ignoring option \"{0}\"", arg);
				continue;
			}
			if (!option->defaultValue)
			{
				if (hasValue)
				{
					error = format("option '{0}' does not take any arguments", option->key);
					return false;
				}
				setFlags.insert(option->key);
				continue;
			}
			if (!hasValue)
			{
				if (i + 1 >= argc)
				{
					error =
					    format("the required argument for option '--{0}' is missing", option->key);
					return false;
				}
				value = argv[++i];
			}
			OptionValue parsedValue;
			if (!parseValue(*option, value, parsedValue))
			{
				error = format("the argument ('{0}') for option '--{1}' is invalid", value,
				               option->key);
				return false;
			}
			parsedValues[option->key] = parsedValue;
			commandLineKeys.insert(option->key);
		}
		return true;
	}

	// Reads "[Section]" headers and "Name=value" lines, '#' starts a comment. Unknown options are
	// ignored. Values already given on the command line take priority. Returns false and sets
	// 'error' on failure.
	bool parseConfigFile(std::istream &in, UString &error)
	{
		UString section;
		UString line;
		while (std::getline(in, line))
		{
			const auto comment = line.find('#');
			if (comment != UString::npos)
				line.erase(comment);
			line = trim(line);
			if (line.empty())
				continue;
			if (line.front() == '[' && line.back() == ']')
			{
				section = trim(line.substr(1, line.size() - 2));
				continue;
			}
			const auto equals = line.find('=');
			if (equals == UString::npos)
			{
				error = format("invalid line \"{0}\"", line);
				return false;
			}
			const auto name = trim(line.substr(0, equals));
			const auto value = trim(line.substr(equals + 1));
			const auto key = section.empty() ? name : section + "." + name;
			const auto *option = findOption(key);
			if (!option || !option->defaultValue)
			{
				LogWarning("Ignoring unknown option \"{0}\" in config file", key);
				continue;
			}
			OptionValue parsedValue;
			if (!parseValue(*option, value, parsedValue))
			{
				error = format("the argument ('{0}') for option '{1}' is invalid", value, key);
				return false;
			}
			const auto it = parsedValues.emplace(key, parsedValue).first;
			// Keep the settings stored in the config file so we can write them back to the
			// config again at save()
			this->modifiedOptions[key] = it->second;
		}
		return true;
	}

  public:
	ConfigFileImpl() : parsed(false), programName("program") {}

	template <typename T> void set(const UString &key, const T value)
	{
		this->modifiedOptions[key] = value;
	}

	bool givenOnCommandLine(const UString &key) const
	{
		return commandLineKeys.find(key) != commandLineKeys.end();
	}

	bool resetToDefault(const UString &key)
	{
		const auto *option = findOption(key);
		if (!option || !option->defaultValue)
			return false;
		this->modifiedOptions[key] = *option->defaultValue;
		return true;
	}

	bool parseOptions(int argc, const char *const argv[])
	{
		if (this->parsed)
		{
			LogError("Already parsed options");
			return true;
		}
		fs::path programPath(argv[0]);
		// Remove extension (if any) and path
		programName = programPath.filename().string();
		if (ends_with(programName, ".exe"))
		{
			programName = programName.substr(0, programName.length() - 4);
		}
		if (!PHYSFS_isInit())
		{
			PHYSFS_init(programName.c_str());
		}
		UString settingsPath;
		// If a file called 'portable.txt' exists in $(PWD), use a local config folder instead of a
		// system one.
		// This can't go through the normal settings system, as it's used by the normal settings
		// system...
		std::ifstream portableFile("./portable.txt");
		if (portableFile)
		{
			LogInfo("portable mode set");
			settingsPath = programName + "_";
		}
		else
		{
			settingsPath = PHYSFS_getPrefDir("OpenApoc", programName.c_str());
		}
		settingsPath += "settings.conf";
		// Setup some config-related options
		this->addOption("", "help", "h", "Show help text and exit");
		this->addOptionTyped<UString>("Config", "File", "", "Path to config file", settingsPath);
		this->addOptionTyped<bool>("Config", "Read", "", "Read the config file at startup", true);
		this->addOptionTyped<bool>("Config", "Save", "", "Save the config file at exit", true);

		UString error;
		if (!this->parseCommandLine(argc, argv, error))
		{
			std::cerr << "Failed to parse options: \"" << error << "\"\n";
			this->showHelp();
			return true;
		}
		this->parsed = true;

		if (this->getTyped<bool>("Config.Read"))
		{
			auto configPath = this->getTyped<UString>("Config.File");
			std::ifstream inConfig(configPath);
			if (inConfig && !this->parseConfigFile(inConfig, error))
			{
				std::cerr << "Failed to parse config options: \"" << error << "\"\n";
				this->showHelp();
				return true;
			}
		}

		if (this->get("help"))
		{
			this->showHelp();
			return true;
		}

		return false;
	}

	bool loaded() const { return this->parsed; }

	bool save()
	{
		// Don't try to save if we've not successfully loaded anything
		if (!this->parsed)
			return false;
		auto configPathString = this->getTyped<UString>("Config.File");

		if (this->modifiedOptions.empty())
		{
			// nothing to do
			return true;
		}

		std::map<UString, std::list<UString>> configFileContents;

		for (auto &optionPair : this->modifiedOptions)
		{
			auto splitString = split(optionPair.first, ".");
			if (splitString.size() < 1)
			{
				LogError("Invalid option string \"{0}\"", optionPair.first);
				continue;
			}
			UString sectionName;
			for (unsigned i = 0; i < splitString.size() - 1; i++)
			{
				if (i != 0)
					sectionName += ".";
				sectionName += splitString[i];
			}

			auto optionName = splitString[splitString.size() - 1];
			UString configFileLine =
			    format("{0}={1}", optionName, std::visit(ToStringVisitor(), optionPair.second));
			configFileContents[sectionName].push_back(configFileLine);
		}

		try
		{
			fs::path configPath(configPathString);
			auto dir = configPath.parent_path();
			if (!dir.empty())
				fs::create_directories(dir);
			std::ofstream outFile(configPath.string());
			if (!outFile)
			{
				std::cerr << "Failed to open config file \"" << configPath << "\" for writing\n";
				return false;
			}
			for (auto &section : configFileContents)
			{
				auto &sectionName = section.first;
				outFile << "[" << sectionName << "]\n";
				for (auto &line : section.second)
				{
					outFile << line << "\n";
				}
			}
		}
		catch (fs::filesystem_error &e)
		{
			std::cerr << "Failed to write config file \"" << configPathString << "\" : \""
			          << e.what() << "\"\n";
			return false;
		}

		return true;
	}

	bool get(const UString name)
	{
		if (!this->parsed)
		{
			LogError("Not yet parsed options");
			return false;
		}
		if (this->modifiedOptions.find(name) != this->modifiedOptions.end() ||
		    this->parsedValues.find(name) != this->parsedValues.end() ||
		    this->setFlags.find(name) != this->setFlags.end())
		{
			return true;
		}
		const auto *option = findOption(name);
		return option && option->defaultValue;
	}
	template <typename T> const T &getTyped(const UString &key)
	{
		if (!this->parsed)
		{
			LogError("Not yet parsed options");
			throw std::exception();
		}
		if (!this->get(key))
		{
			LogError("Option \"{0}\" not set", key);
			throw std::exception();
		}
		auto it = this->modifiedOptions.find(key);
		if (it != this->modifiedOptions.end())
		{
			return std::get<T>(it->second);
		}
		auto parsedIt = this->parsedValues.find(key);
		if (parsedIt != this->parsedValues.end())
		{
			return std::get<T>(parsedIt->second);
		}
		return std::get<T>(*findOption(key)->defaultValue);
	}

	UString describe(const UString section, const UString name)
	{
		if (!this->parsed)
		{
			LogError("Not yet parsed options");
			return "";
		}
		UString combinedOption;
		if (section.empty())
			combinedOption = name;
		else
			combinedOption = section + "." + name;
		const auto *option = findOption(combinedOption);
		if (!option)
		{
			LogError("No option \"{0}\" to describe", combinedOption);
			return "";
		}
		return option->description;
	}

	void addOption(const UString section, const UString longName, const UString shortName,
	               const UString description)
	{
		this->addOptionDefinition(section, longName, shortName, description, std::nullopt);
	}
	template <typename T>
	void addOptionTyped(const UString section, const UString longName, const UString shortName,
	                    const UString description, const T defaultValue)
	{
		this->addOptionDefinition(section, longName, shortName, description,
		                          OptionValue(defaultValue));
	}
	void addOptionDefinition(const UString &section, const UString &longName,
	                         const UString &shortName, const UString &description,
	                         std::optional<OptionValue> defaultValue)
	{
		if (this->parsed)
		{
			LogError("Adding option when already parsed");
		}
		UString combinedOption;
		if (section.empty())
			combinedOption = longName;
		else
			combinedOption = section + "." + longName;
		if (findOption(combinedOption))
		{
			LogError("Option \"{0}\" already added", combinedOption);
			return;
		}
		this->optionSections[section].push_back(
		    {combinedOption, shortName, description, std::move(defaultValue)});
	}
	void addPositionalArgument(const UString name, const UString description)
	{
		if (this->parsed)
		{
			LogError("Adding option when already parsed");
		}
		this->positionalArgNames.push_back(name);
		this->addOptionTyped<UString>("", name, "", description, "");
	}

	void showHelp()
	{
		std::cout << "Usage: " << this->programName << " [options]";
		for (auto &arg : positionalArgNames)
			std::cout << " " << arg;
		std::cout << "\n";
		for (auto &optPair : this->optionSections)
		{
			std::cout << optPair.first << " options:\n";
			std::vector<std::pair<UString, UString>> lines;
			size_t width = 0;
			for (auto &option : optPair.second)
			{
				UString usage = option.shortName.empty()
				                    ? format("  --{0}", option.key)
				                    : format("  -{0} [ --{1} ]", option.shortName, option.key);
				if (option.defaultValue)
				{
					const auto defaultText = std::visit(ToStringVisitor(), *option.defaultValue);
					usage += defaultText.empty() ? " arg" : format(" arg (={0})", defaultText);
				}
				width = std::max(width, usage.size());
				lines.emplace_back(usage, option.description);
			}
			// Long entries put their description on the next line
			constexpr size_t maxWidth = 40;
			width = std::min(width, maxWidth);
			for (auto &line : lines)
			{
				std::cout << line.first;
				if (line.first.size() > width)
					std::cout << "\n" << UString(width, ' ');
				else
					std::cout << UString(width - line.first.size(), ' ');
				std::cout << "  " << line.second << "\n";
			}
			std::cout << "\n";
		}
	}

	std::map<UString, std::vector<ConfigOption>> getOptions()
	{
		std::map<UString, std::vector<ConfigOption>> options;
		for (auto &optPair : this->optionSections)
		{
			std::vector<ConfigOption> vec;
			for (auto &opt : optPair.second)
			{
				std::string short_name = opt.key;
				size_t dot = short_name.find_last_of('.');
				if (dot != std::string::npos)
				{
					short_name = short_name.substr(dot + 1);
				}
				vec.emplace_back(ConfigOption(optPair.first, short_name, opt.description));
			}
			options[optPair.first] = vec;
		}
		return options;
	}
};

ConfigFile::ConfigFile() { this->pimpl.reset(new ConfigFileImpl()); }
ConfigFile::~ConfigFile() = default;

bool ConfigFile::save() { return this->pimpl->save(); }

UString ConfigFile::getString(const UString &key) { return this->pimpl->getTyped<UString>(key); }
int ConfigFile::getInt(const UString &key) { return this->pimpl->getTyped<int>(key); }
bool ConfigFile::getBool(const UString &key) { return this->pimpl->getTyped<bool>(key); }
float ConfigFile::getFloat(const UString &key) { return this->pimpl->getTyped<float>(key); }
bool ConfigFile::get(const UString &key) { return this->pimpl->get(key); }

UString ConfigFile::describe(const UString &section, const UString &name)
{
	return this->pimpl->describe(section, name);
}

void ConfigFile::set(const UString &key, const UString value) { this->pimpl->set(key, value); }
void ConfigFile::set(const UString &key, const int value) { this->pimpl->set(key, value); }
void ConfigFile::set(const UString &key, const bool value) { this->pimpl->set(key, value); }
void ConfigFile::set(const UString &key, const float value) { this->pimpl->set(key, value); }
bool ConfigFile::resetToDefault(const UString &key) { return this->pimpl->resetToDefault(key); }
bool ConfigFile::givenOnCommandLine(const UString &key) const
{
	return this->pimpl->givenOnCommandLine(key);
}

void ConfigFile::addOptionString(const UString section, const UString longName,
                                 const UString shortName, const UString description,
                                 const UString defaultValue)
{
	this->pimpl->addOptionTyped<UString>(section, longName, shortName, description, defaultValue);
}
void ConfigFile::addOptionInt(const UString section, const UString longName,
                              const UString shortName, const UString description,
                              const int defaultValue)
{
	this->pimpl->addOptionTyped<int>(section, longName, shortName, description, defaultValue);
}
void ConfigFile::addOptionBool(const UString section, const UString longName,
                               const UString shortName, const UString description,
                               const bool defaultValue)
{
	this->pimpl->addOptionTyped<bool>(section, longName, shortName, description, defaultValue);
}
void ConfigFile::addOptionFloat(const UString section, const UString longName,
                                const UString shortName, const UString description,
                                const float defaultValue)
{
	this->pimpl->addOptionTyped<float>(section, longName, shortName, description, defaultValue);
}
void ConfigFile::addOption(const UString section, const UString longName, const UString shortName,
                           const UString description)
{
	this->pimpl->addOption(section, longName, shortName, description);
}

void ConfigFile::addPositionalArgument(const UString name, const UString description)
{
	this->pimpl->addPositionalArgument(name, description);
}

bool ConfigFile::parseOptions(int argc, const char *const argv[])
{
	return this->pimpl->parseOptions(argc, argv);
}

bool ConfigFile::loaded() const { return this->pimpl->loaded(); }

void ConfigFile::showHelp() { this->pimpl->showHelp(); }

std::map<UString, std::vector<ConfigOption>> ConfigFile::getOptions()
{
	return this->pimpl->getOptions();
}

ConfigOption::ConfigOption(const UString section, const UString name, const UString description)
    : section(section), name(name), description(description)
{
}

UString ConfigOption::getKey() const
{
	if (section.empty())
		return name;
	else
		return section + "." + name;
}

ConfigOptionString::ConfigOptionString(const UString section, const UString name,
                                       const UString description, const UString defaultValue)
    : ConfigOption(section, name, description)
{
	config().addOptionString(section, name, "", description, defaultValue);
}

UString ConfigOptionString::get() const { return config().getString(getKey()); }

void ConfigOptionString::set(const UString &newValue) { config().set(getKey(), newValue); }

ConfigOptionInt::ConfigOptionInt(const UString section, const UString name,
                                 const UString description, const int defaultValue)
    : ConfigOption(section, name, description)
{
	config().addOptionInt(section, name, "", description, defaultValue);
}

int ConfigOptionInt::get() const { return config().getInt(getKey()); }

void ConfigOptionInt::set(int newValue) { config().set(getKey(), newValue); }

ConfigOptionBool::ConfigOptionBool(const UString section, const UString name,
                                   const UString description, const bool defaultValue)
    : ConfigOption(section, name, description)
{
	config().addOptionBool(section, name, "", description, defaultValue);
}

bool ConfigOptionBool::get() const { return config().getBool(getKey()); }
void ConfigOptionBool::set(bool newValue) { config().set(getKey(), newValue); }

ConfigOptionFloat::ConfigOptionFloat(const UString section, const UString name,
                                     const UString description, const float defaultValue)
    : ConfigOption(section, name, description)
{
	config().addOptionFloat(section, name, "", description, defaultValue);
}

float ConfigOptionFloat::get() const { return config().getFloat(getKey()); }

}; // namespace OpenApoc
