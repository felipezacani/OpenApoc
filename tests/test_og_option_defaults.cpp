// The rule-changing options default to what the original does, and "Reset to defaults" in the
// More Options screen brings a changed option back (doc/openapoc-extras.md)
#include "framework/configfile.h"
#include "framework/logger.h"
#include "framework/options.h"
#include <iostream>
#include <utility>
#include <vector>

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

// Each option and the setting that plays like the original
const std::vector<std::pair<const ConfigOptionBool *, bool>> originalSettings = {
    // Battle
    {&Options::optionInstantExplosionDamage, false},
    {&Options::optionPayloadExplosion, true},
    {&Options::optionNoInstantThrows, false},
    {&Options::optionGravliftLineOfFire, false},
    {&Options::optionAllowForceFiringParallel, false},
    {&Options::optionAutoReload, true},
    {&Options::optionLoadSameAmmo, false},
    {&Options::optionRunAndKneel, false},
    {&Options::optionAllowUnloadingClips, false},
    {&Options::optionUFODamageModel, false},
    {&Options::optionGravliftSounds, false},
    {&Options::optionStunHostileAction, false},
    {&Options::optionDebugHotkeys, false},
    {&Options::optionInstantPrimingRealTime, false},
    // City vehicles
    {&Options::optionFallingGroundVehicles, false},
    {&Options::optionDGCrashingVehicles, false},
    {&Options::optionFuelCrashingVehicles, false},
    {&Options::optionArmoredRoads, false},
    {&Options::optionInvulnerableRoads, false},
    {&Options::optionATVUFOMission, false},
    {&Options::optionAllowAttackingOwnedVehicles, false},
    {&Options::optionAlternateVehicleShieldSound, false},
    {&Options::optionVanillaCityControls, false},
    {&Options::optionScrambleOnUnintentionalHit, false},
    {&Options::optionCollapseRaidedBuilding, false},
    {&Options::optionRaidHostileAction, false},
    {&Options::optionAllowManualCityTeleporters, false},
    {&Options::optionAllowSoldierTaxiUse, false},
    // Purchases, transfers and loot
    {&Options::optionFerryChecksRelationshipWhenBuying, false},
    {&Options::optionAllowManualCargoFerry, false},
    {&Options::optionCallExistingFerry, false},
    {&Options::optionStoreDroppedEquipment, false},
    {&Options::optionEnforceCargoLimits, false},
    {&Options::optionAllowNearbyVehicleLootPickup, true},
    {&Options::optionAllowBuildingLootDeposit, false},
    {&Options::optionMarketRight, false},
    // Saves
    {&Options::optionAutosave, false},
};

} // namespace

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	// Read no settings file: a developer's own settings must not hide the defaults
	std::vector<char *> args(argv, argv + argc);
	char noConfig[] = "--Config.Read=0";
	args.push_back(noConfig);
	if (config().parseOptions(static_cast<int>(args.size()), args.data()))
	{
		return EXIT_FAILURE;
	}

	for (const auto &[option, original] : originalSettings)
	{
		check(option->get() == original, format("{0} defaults to {1}", option->getKey(), original));
	}

	// Reset to defaults
	const UString key = Options::optionRunAndKneel.getKey();
	config().set(key, true);
	check(config().getBool(key), "the option can be switched on");
	check(config().resetToDefault(key), "a known option can be reset");
	check(!config().getBool(key), "the reset option is back to its default");
	check(!config().resetToDefault("OpenApoc.NewFeature.NoSuchOption"),
	      "an unknown option cannot be reset");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_option_defaults passed");
	return EXIT_SUCCESS;
}
