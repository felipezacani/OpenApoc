// Checks the city vehicle AI against doc/vehicle-ai-spec.md.
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehicleai.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicleaiprofile.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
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

// Every vehicle of a new game has a profile and the retreat threshold that goes with it (spec
// section 1)
bool testVehicleProfiles(GameState &state)
{
	bool ok = true;
	int player = 0, organisation = 0, aliens = 0;
	for (auto &pair : state.vehicles)
	{
		auto &v = *pair.second;
		int expected;
		if (v.owner == state.getPlayer())
		{
			expected = VehicleAIProfile::defaultFor(*v.type);
			player++;
		}
		else if (v.owner == state.getAliens())
		{
			expected = VehicleAIProfile::ORGANISATION_FIGHTER;
			aliens++;
		}
		else if (v.homeBuilding)
		{
			// Bought by the organisation
			expected = VehicleAIProfile::ORGANISATION_FIGHTER;
			organisation++;
		}
		else
		{
			expected = VehicleAIProfile::defaultFor(*v.type);
		}
		const int threshold =
		    state.vehicle_ai_profiles[expected].retreatPercent * v.type->health / 100;
		if (v.aiProfile != expected || v.retreatThreshold != threshold)
		{
			LogError("Vehicle {0} ({1}): profile {2} threshold {3}, expected {4} and {5}", v.name,
			         v.owner.id, v.aiProfile, v.retreatThreshold, expected, threshold);
			ok = false;
		}
	}
	if (player == 0 || organisation == 0)
	{
		LogError("The new game has {0} X-COM and {1} organisation vehicles", player, organisation);
		ok = false;
	}
	LogWarning("Profiles checked: {0} X-COM, {1} organisation, {2} alien vehicles", player,
	           organisation, aliens);

	// The attack-mode buttons set profiles 0-3
	auto &v = *state.vehicles.begin()->second;
	const std::vector<std::pair<Vehicle::AttackMode, int>> modes = {
	    {Vehicle::AttackMode::Evasive, 0},
	    {Vehicle::AttackMode::Defensive, 1},
	    {Vehicle::AttackMode::Standard, 2},
	    {Vehicle::AttackMode::Aggressive, 3}};
	for (const auto &m : modes)
	{
		v.setAttackMode(state, m.first);
		if (v.aiProfile != m.second || v.attackMode != m.first ||
		    v.retreatThreshold !=
		        state.vehicle_ai_profiles[m.second].retreatPercent * v.type->health / 100)
		{
			LogError("Attack mode {0} did not set profile {0}", m.second);
			ok = false;
		}
	}
	// A profile outside 0-3 leaves the attack mode alone
	v.setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	if (v.aiProfile != 6 || v.attackMode != Vehicle::AttackMode::Aggressive)
	{
		LogError("Profile 6 changed the attack mode");
		ok = false;
	}
	return ok;
}

// Decisions come every 18 original ticks whatever the update step, staggered (spec section 3);
// the "fired at" memory lasts 35 original ticks
bool testDecisionCycle(GameState &state)
{
	bool ok = true;
	std::set<uint64_t> firstDecision;
	int checked = 0;
	for (auto &pair : state.vehicles)
	{
		if (checked++ == 40)
		{
			break;
		}
		const auto &v = *pair.second;
		for (unsigned step : {1u, 4u, 16u, 72u})
		{
			GameTime time = state.gameTime;
			int decisions = 0;
			uint64_t first = 0;
			for (unsigned t = 0; t < VehicleAI::DECISION_INTERVAL * 10; t += step)
			{
				if (VehicleAI::decisionDue(state, v, step))
				{
					if (decisions++ == 0)
					{
						first = state.gameTime.getTicks();
					}
				}
				state.gameTime.addTicks(step);
			}
			state.gameTime = time;
			if (decisions != 10)
			{
				LogError("{0} decided {1} times in 10 intervals at step {2}", v.name, decisions,
				         step);
				ok = false;
			}
			if (step == 1)
			{
				firstDecision.insert(first % VehicleAI::DECISION_INTERVAL);
			}
		}
	}
	if (firstDecision.size() < 8)
	{
		LogError("Decisions are not staggered: {0} different slots", firstDecision.size());
		ok = false;
	}

	auto it = state.vehicles.begin();
	auto &target = *it->second;
	auto &attacker = *(++it)->second;
	VehicleAI::recordShot(state, target, attacker);
	const int typeIndex = attacker.type->aiTypeIndex;
	if (target.lastAttacker != StateRef<Vehicle>(&state, it->first) ||
	    !VehicleAI::firedAtByType(target, typeIndex))
	{
		LogError("A shot was not remembered");
		ok = false;
	}
	VehicleAI::updateMemory(target, fromOriginalTicks(34));
	ok &= VehicleAI::firedAtByType(target, typeIndex);
	VehicleAI::updateMemory(target, fromOriginalTicks(1));
	if (VehicleAI::firedAtByType(target, typeIndex))
	{
		LogError("The fired-at memory outlasted 35 original ticks");
		ok = false;
	}
	VehicleAI::forget(state, it->first);
	if (target.lastAttacker)
	{
		LogError("A removed vehicle is still remembered as attacker");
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
	// An X-COM vehicle keeps its saved attack mode
	StateRef<Vehicle> xcom;
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getPlayer())
		{
			xcom = {&state, v.first};
		}
		v.second->aiProfile = -1;
	}
	xcom->attackMode = Vehicle::AttackMode::Defensive;
	state.backfillVehicleAIRules();
	bool ok = state.vehicle_ai_profiles.size() == profiles.size();
	for (const auto &t : state.vehicle_types)
	{
		ok &= t.second->aiTypeIndex == indices[t.first];
	}
	for (const auto &v : state.vehicles)
	{
		ok &= v.second->aiProfile >= 0;
	}
	ok &= xcom->aiProfile == VehicleAIProfile::DEFENSIVE;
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

	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	ok &= testVehicleProfiles(*state);
	ok &= testDecisionCycle(*state);
	ok &= testOldSaveBackfill(*state);
	if (!ok)
	{
		LogError("test_vehicle_ai FAILED");
		return EXIT_FAILURE;
	}
	LogWarning("test_vehicle_ai passed");
	return EXIT_SUCCESS;
}
