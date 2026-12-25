// An organisation's recurring mission picks the building it sends vehicles from by the buildings'
// ids, not by where they happen to sit in memory, so that a loaded game, whose buildings are made
// again in a different place, picks as the uninterrupted game does
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
#include "library/xorshift.h"
#include <iostream>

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

} // namespace

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	const UString commonName = config().getString("common");
	const UString gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		return EXIT_FAILURE;
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();

	StateRef<City> city = {state.get(), "CITYMAP_HUMAN"};
	auto org = state->getGovernment();
	StateRef<Building> model;
	for (auto &b : org->buildings)
	{
		if (b->city == city && !b->base)
		{
			model = b;
			break;
		}
	}
	check((bool)model, "the government has a building in the city");
	if (!model)
	{
		return EXIT_FAILURE;
	}

	// Two more government buildings, the one made at the higher address getting the lower id
	auto first = mksp<Building>();
	auto second = mksp<Building>();
	auto lowId = first.get() > second.get() ? first : second;
	auto highId = lowId == first ? second : first;
	state->buildings["BUILDING_ZZ_TEST_A"] = lowId;
	state->buildings["BUILDING_ZZ_TEST_B"] = highId;
	StateRef<Building> a = {state.get(), "BUILDING_ZZ_TEST_A"};
	StateRef<Building> b = {state.get(), "BUILDING_ZZ_TEST_B"};
	// One craft of a type the government has nowhere else parked in each
	StateRef<VehicleType> type = {state.get(), "VEHICLETYPE_VALKYRIE_INTERCEPTOR"};
	std::map<StateRef<Building>, sp<Vehicle>> parked;
	for (StateRef<Building> bld : {a, b})
	{
		bld->name = bld.id;
		bld->owner = org;
		bld->city = city;
		bld->bounds = model->bounds;
		city->buildings.push_back(bld);
		org->buildings.push_back(bld);
		auto v = city->placeVehicle(*state, type, org, model);
		StateRef<Vehicle> ref = {state.get(), v};
		model->currentVehicles.erase(ref);
		bld->currentVehicles.insert(ref);
		parked[bld] = v;
	}

	Organisation::RecurringMission mission(0, 10, 10, 1, 1, {type},
	                                       Organisation::MissionPattern::Target::Owned);
	for (int run = 0; run < 8; run++)
	{
		for (auto &p : parked)
		{
			p.second->missions.clear();
		}
		// The draws the mission makes, in the order it makes them: its next time, the number of
		// vehicles, then the building they leave from among those in id order
		auto rng = state->rng;
		randBoundsInclusive(rng, mission.pattern.minIntervalRepeat,
		                    mission.pattern.maxIntervalRepeat);
		randBoundsInclusive(rng, mission.pattern.minAmount, mission.pattern.maxAmount);
		const std::list<StateRef<Building>> sources = {a, b};
		const auto expected = pickRandom(rng, sources);

		mission.execute(*state, city, org);
		for (auto &p : parked)
		{
			check(p.second->missions.empty() != (p.first == expected),
			      format("run {0}: the craft in {1} {2}", run, p.first.id,
			             p.first == expected ? "is sent" : "stays"));
		}
		state->rng();
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_org_mission_order passed");
	return EXIT_SUCCESS;
}
