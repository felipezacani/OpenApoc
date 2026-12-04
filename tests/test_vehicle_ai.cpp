// Checks the city vehicle AI against doc/vehicle-ai-spec.md.
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicleaiprofile.h"
#include "game/state/rules/city/vehicletype.h"
#include <iostream>
#include <map>
#include <set>

using namespace OpenApoc;

namespace
{

constexpr int TYPES = VehicleAIProfile::TYPE_COUNT;

// The original's vehicle type numbers used below (spec section 1)
constexpr int PHOENIX = 16, HOVERBIKE = 17, VALKYRIE = 18, HAWK = 19, PROBE = 20, BIOTRANS = 21,
              EXPLORER = 22, RETALIATOR = 23, ANNIHILATOR = 24;

std::vector<int> allTypes(int value) { return std::vector<int>(TYPES, value); }

std::vector<int> typesOnly(const std::map<int, int> &values, int otherwise = 0)
{
	auto list = allTypes(otherwise);
	for (const auto &v : values)
	{
		list[v.first] = v.second;
	}
	return list;
}

struct ExpectedProfile
{
	bool looks;
	std::vector<int> keep;
	bool fires;
	std::vector<int> fireAt;
	bool chases;
	std::vector<int> chaseTypes;
	bool evades;
	std::vector<int> evadeTypes;
	int range;
	int mission;
	int retreat;
};

// Spec section 1, row by row
std::vector<ExpectedProfile> expectedProfiles()
{
	const auto all = allTypes(1);
	const auto none = allTypes(0);
	const auto bigCraft = typesOnly({{EXPLORER, 1}, {RETALIATOR, 1}, {ANNIHILATOR, 1}});
	return {
	    // 0 Evasive
	    {false, allTypes(20), false, none, false, none, true, all, 5, 0, 75},
	    // 1 Defensive
	    {true, allTypes(12), true, all, false, none, true, all, 8, 0, 50},
	    // 2 Standard: chase flag clear, per-type chase entries set
	    {true, allTypes(8), true, all, false, all, true, all, 15, 0, 25},
	    // 3 Aggressive
	    {true, allTypes(4), true, all, false, all, false, none, 40, 0, 15},
	    // 4 unused
	    {false, allTypes(10), true, all, false, none, true, all, 5, 0, 33},
	    // 5 UFO building attack
	    {false, typesOnly({{EXPLORER, 10}, {RETALIATOR, 12}, {ANNIHILATOR, 14}}, 8), true, all,
	     false, none, true, all, 8, 1, 30},
	    // 6 organisation fighters
	    {true, allTypes(5), true, all, true, all, true, all, 15, 0, 10},
	    // 7 UFO infiltration
	    {true,
	     typesOnly({{PHOENIX, 4},
	                {HOVERBIKE, 4},
	                {VALKYRIE, 5},
	                {HAWK, 6},
	                {PROBE, 2},
	                {BIOTRANS, 2},
	                {EXPLORER, 7},
	                {RETALIATOR, 8},
	                {ANNIHILATOR, 9}}),
	     true, all, false, none, true, bigCraft, 7, 3, 30},
	    // 8 UFO X-COM base attack
	    {false, allTypes(5), true, all, false, none, true, all, 7, 2, 20},
	    // 9 unused
	    {true, allTypes(8), true, all, false, none, true, all, 5, 4, 10},
	    // 10 UFO, wave code 10
	    {false, allTypes(10), true, all, false, none, true, all, 5, 5, 25},
	    // 11 UFO escort
	    {true, allTypes(3), true, all, true, all, true, bigCraft, 16, 0, 10},
	    // 12-14 unused
	    {true, allTypes(5), true, all, true, all, true, all, 15, 0, 10},
	    {true, allTypes(5), true, all, true, all, true, all, 15, 0, 10},
	    {true, allTypes(5), true, all, true, all, true, all, 15, 0, 10},
	};
}

bool sameFlags(const std::vector<bool> &actual, const std::vector<int> &expected)
{
	if (actual.size() != expected.size())
	{
		return false;
	}
	for (size_t i = 0; i < actual.size(); i++)
	{
		if (actual[i] != (expected[i] != 0))
		{
			return false;
		}
	}
	return true;
}

bool testProfiles(const GameState &state)
{
	const auto expected = expectedProfiles();
	if (state.vehicle_ai_profiles.size() != expected.size())
	{
		LogError("Expected {0} vehicle AI profiles, found {1}", expected.size(),
		         state.vehicle_ai_profiles.size());
		return false;
	}
	bool ok = true;
	for (size_t p = 0; p < expected.size(); p++)
	{
		const auto &a = state.vehicle_ai_profiles[p];
		const auto &e = expected[p];
		bool same = a.looksForTargets == e.looks && a.keepsDistance && a.keepDistance == e.keep &&
		            a.mayFire == e.fires && sameFlags(a.mayFireAt, e.fireAt) &&
		            a.chases == e.chases && sameFlags(a.mayChase, e.chaseTypes) &&
		            a.evades == e.evades && sameFlags(a.evadesFrom, e.evadeTypes) &&
		            a.detectionRange == e.range && a.missionType == e.mission &&
		            a.retreatPercent == e.retreat;
		if (!same)
		{
			LogError("Vehicle AI profile {0} does not match the spec", p);
			ok = false;
		}
	}
	return ok;
}

// The types' indices are the original's type order (spec section 1)
bool testTypeIndices(const GameState &state)
{
	const std::map<UString, int> expected = {
	    {"VEHICLETYPE_ALIEN_PROBE", 0},        {"VEHICLETYPE_ALIEN_MOTHERSHIP", 9},
	    {"VEHICLETYPE_POLICE_HOVERCAR", 10},   {"VEHICLETYPE_AIRTAXI", 11},
	    {"VEHICLETYPE_AIRTRANS", 14},          {"VEHICLETYPE_PHOENIX_HOVERCAR", 16},
	    {"VEHICLETYPE_HAWK_AIR_WARRIOR", 19},  {"VEHICLETYPE_EXPLORER", 22},
	    {"VEHICLETYPE_RETALIATOR", 23},        {"VEHICLETYPE_ANNIHILATOR", 24},
	    {"VEHICLETYPE_AUTOTAXI", 25},          {"VEHICLETYPE_CIVILIAN_CAR", 28},
	    {"VEHICLETYPE_BLAZER_TURBO_BIKE", 31}, {"VEHICLETYPE_GRIFFON_AFV", 32},
	};
	bool ok = true;
	std::set<int> seen;
	for (const auto &t : state.vehicle_types)
	{
		const int index = t.second->aiTypeIndex;
		if (index < 0 || index >= TYPES || !seen.insert(index).second)
		{
			LogError("Vehicle type {0} has a bad or repeated AI index {1}", t.first, index);
			ok = false;
		}
	}
	for (const auto &e : expected)
	{
		auto it = state.vehicle_types.find(e.first);
		if (it == state.vehicle_types.end() || it->second->aiTypeIndex != e.second)
		{
			LogError("Vehicle type {0} should have AI index {1}", e.first, e.second);
			ok = false;
		}
	}
	// The lookups follow the index
	const auto &explorer = *state.vehicle_types.at("VEHICLETYPE_EXPLORER");
	const auto &phoenix = *state.vehicle_types.at("VEHICLETYPE_PHOENIX_HOVERCAR");
	if (state.vehicle_ai_profiles[5].keepDistanceFrom(explorer) != 10 ||
	    state.vehicle_ai_profiles[7].keepDistanceFrom(phoenix) != 4 ||
	    !state.vehicle_ai_profiles[7].evadesType(explorer) ||
	    state.vehicle_ai_profiles[7].evadesType(phoenix))
	{
		LogError("Vehicle AI profile lookups by type are wrong");
		ok = false;
	}
	return ok;
}

// A save from before the profiles gets them, and the types' indices, from the game data
bool testOldSaveBackfill(GameState &state)
{
	const auto profiles = state.vehicle_ai_profiles;
	std::map<UString, int> indices;
	for (auto &t : state.vehicle_types)
	{
		indices[t.first] = t.second->aiTypeIndex;
		t.second->aiTypeIndex = -1;
	}
	state.vehicle_ai_profiles.clear();
	state.backfillVehicleAIRules();
	bool ok = state.vehicle_ai_profiles.size() == profiles.size();
	for (const auto &t : state.vehicle_types)
	{
		ok &= t.second->aiTypeIndex == indices[t.first];
	}
	if (!ok)
	{
		LogError("An older save did not get the vehicle AI profiles back");
	}
	return ok;
}

} // namespace

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	auto gamestateName = config().getString("gamestate");
	auto commonName = config().getString("common");
	if (gamestateName.empty() || commonName.empty())
	{
		std::cerr << "Must provide common and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load gamestate");
		return EXIT_FAILURE;
	}

	bool ok = true;
	ok &= testProfiles(*state);
	ok &= testTypeIndices(*state);
	ok &= testOldSaveBackfill(*state);
	if (!ok)
	{
		LogError("test_vehicle_ai FAILED");
		return EXIT_FAILURE;
	}
	LogInfo("test_vehicle_ai passed");
	return EXIT_SUCCESS;
}
