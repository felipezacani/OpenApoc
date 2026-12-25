// Settings written by an older OpenApoc, which had the rule-changing options on by default, are
// brought back to the original's defaults once, the player is told once, and an option given on
// the command line is left as given (doc/openapoc-extras.md). Uses a temporary settings file only.
#include "framework/configfile.h"
#include "framework/filesystem.h"
#include "framework/logger.h"
#include "framework/options.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace OpenApoc;

namespace
{

bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

bool contains(const std::vector<UString> &list, const UString &key)
{
	return std::find(list.begin(), list.end(), key) != list.end();
}

} // namespace

int main(int, char **argv)
{
	const auto path =
	    (fs::temp_directory_path() / "openapoc_test_og_settings_upgrade.conf").string();
	{
		// As an older OpenApoc wrote it: no settings version, its defaults saved by the options
		// screen, and one option the player chose
		std::ofstream out(path);
		out << "[OpenApoc.NewFeature]\n"
		       "AllowAttackingOwnedVehicles=1\n"
		       "StoreDroppedEquipment=1\n"
		       "RunAndKneel=1\n"
		       "AdvancedInventoryControls=0\n"
		       "SeedRng=0\n";
	}
	const UString fileArg = "--Config.File=" + path;
	const char *args[] = {argv[0], fileArg.c_str(), "--Config.Save=0",
	                      "--OpenApoc.NewFeature.RunAndKneel=1"};
	if (config().parseOptions(4, args))
	{
		return EXIT_FAILURE;
	}

	check(Options::settingsVersionOption.get() == 0, "the old file has no settings version");
	const auto changed = Options::upgradeSettings();
	check(changed.size() == 2, format("two options are changed, not {0}", changed.size()));
	check(!Options::optionAllowAttackingOwnedVehicles.get() &&
	          contains(changed, Options::optionAllowAttackingOwnedVehicles.getKey()),
	      "AllowAttackingOwnedVehicles is back off and reported");
	check(!Options::optionStoreDroppedEquipment.get() &&
	          contains(changed, Options::optionStoreDroppedEquipment.getKey()),
	      "StoreDroppedEquipment is back off and reported");
	check(Options::optionRunAndKneel.get() &&
	          !contains(changed, Options::optionRunAndKneel.getKey()),
	      "RunAndKneel, given on the command line, stays on");
	check(!Options::optionAllowUnloadingClips.get() &&
	          !contains(changed, Options::optionAllowUnloadingClips.getKey()),
	      "an option already at its default is not reported");
	check(!Options::optionSeedRng.get(), "an option not in the list keeps the player's setting");
	check(Options::settingsVersionOption.get() == 1, "the settings version is now 1");

	// The player is told once
	check(Options::takeSettingsUpgradeChanges().size() == 2, "the main menu gets the two changes");
	check(Options::takeSettingsUpgradeChanges().empty(), "and only once");

	// Written back, the file has the version, so the next start changes nothing
	check(config().save(), "the settings are written");
	std::stringstream text;
	text << std::ifstream(path).rdbuf();
	check(text.str().find("SettingsVersion=1") != std::string::npos,
	      "the written file has the settings version");
	check(text.str().find("AllowAttackingOwnedVehicles=0") != std::string::npos,
	      "the written file has AllowAttackingOwnedVehicles off");
	check(Options::upgradeSettings().empty(), "an up-to-date file is not changed again");

	// A settings file with nothing changed from the defaults, as a new install's, tells nothing
	config().set(Options::settingsVersionOption.getKey(), 0);
	config().set(Options::optionAllowAttackingOwnedVehicles.getKey(), false);
	check(Options::upgradeSettings().empty(), "settings at the defaults are not reported");
	check(Options::takeSettingsUpgradeChanges().empty(), "and the main menu says nothing");

	fs::remove(path);
	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_settings_upgrade passed");
	return EXIT_SUCCESS;
}
