// The aliens' all-out attack after the Control Chamber, as in the original
// (doc/organisations-spec.md 10.1)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicleaiprofile.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

UString commonName;
UString gamestateName;
bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

sp<GameState> prepare()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

// UFOs of each original type in the given city, by type
std::map<int, int> ufos(GameState &state, const UString &city)
{
	std::map<int, int> count;
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getAliens() && v.second->city.id == city &&
		    v.second->type->type == VehicleType::Type::UFO)
		{
			count[v.second->type->aiTypeIndex]++;
		}
	}
	return count;
}

// Gives the alien dimension the given number of UFOs of each type 1 to 9
void stockUp(GameState &state, int each)
{
	StateRef<City> alienCity{&state, "CITYMAP_ALIEN"};
	auto stock = ufos(state, "CITYMAP_ALIEN");
	for (auto &t : state.vehicle_types)
	{
		const int index = t.second->aiTypeIndex;
		if (t.second->type == VehicleType::Type::UFO && index >= 1 && index <= 9)
		{
			for (int i = stock[index]; i < each; i++)
			{
				alienCity->placeVehicle(state, {&state, t.first}, state.getAliens());
			}
		}
	}
}

// With a full stock: 20 UFOs dealt round robin from type 1, launched on top of the stock
void checkAttack()
{
	auto state = prepare();
	stockUp(*state, 3);
	const auto stockBefore = ufos(*state, "CITYMAP_ALIEN");
	auto humanBefore = ufos(*state, "CITYMAP_HUMAN");
	state->alienAllOutAttack = true;
	state->invasion();

	check(!state->alienAllOutAttack, "the flag is cleared once the attack is launched");
	check(ufos(*state, "CITYMAP_ALIEN") == stockBefore,
	      "the alien dimension's stock is not lowered");
	auto human = ufos(*state, "CITYMAP_HUMAN");
	int total = 0;
	for (int type = 1; type <= 9; type++)
	{
		const int launched = human[type] - humanBefore[type];
		total += launched;
		const int expected = type <= 2 ? 3 : 2;
		check(launched == expected,
		      format("type {0}: {1} UFOs launched, {2} expected", type, launched, expected));
	}
	check(total == 20, format("20 UFOs launched ({0})", total));

	int attackers = 0;
	for (auto &v : state->vehicles)
	{
		auto &ufo = *v.second;
		if (ufo.owner != state->getAliens() || ufo.city.id != "CITYMAP_HUMAN" ||
		    ufo.missions.empty() ||
		    ufo.missions.front().type != VehicleMission::MissionType::ArriveFromDimensionGate)
		{
			continue;
		}
		check(ufo.legs == 20 && ufo.flightRadius == 50 && ufo.flightArea == 2,
		      format("{0} has 20 legs and a radius of 50 around the centre", ufo.name));
		if (ufo.aiProfile == VehicleAIProfile::UFO_OVERSPAWN)
		{
			check(ufo.type->aiTypeIndex == 9, "only the largest UFOs drop the Overspawn");
			continue;
		}
		check(ufo.aiProfile == VehicleAIProfile::UFO_ALL_OUT_ATTACK,
		      format("{0} has the all-out attack profile", ufo.name));
		auto attack =
		    std::find_if(ufo.missions.begin(), ufo.missions.end(), [](const VehicleMission &m)
		                 { return m.type == VehicleMission::MissionType::AttackBuilding; });
		check(attack != ufo.missions.end() && attack->targetBuilding,
		      format("{0} attacks a building", ufo.name));
		if (attack != ufo.missions.end() && attack->targetBuilding)
		{
			auto owner = attack->targetBuilding->owner;
			check(state->getAliens()->getRelationTo(owner) < 75.0f && !owner->takenOver,
			      "the target's owner is neither allied with nor held by the aliens");
		}
		attackers++;
	}
	check(attackers > 0, "the attackers were found");
}

// With fewer than 10 UFOs to deal the attack is called off and a normal wave comes
void checkCalledOff()
{
	auto state = prepare();
	state->alienAllOutAttack = true;
	const auto stock = ufos(*state, "CITYMAP_ALIEN");
	int available = 0;
	for (auto &s : stock)
	{
		if (s.first >= 1 && s.first <= 9)
		{
			available += s.second;
		}
	}
	if (available >= 10)
	{
		LogWarning("Skipping the called-off check: the new game has {0} UFOs", available);
		return;
	}
	state->invasion();
	check(!state->alienAllOutAttack, "the flag is cleared when the attack is called off");
	for (auto &v : state->vehicles)
	{
		check(v.second->aiProfile != VehicleAIProfile::UFO_ALL_OUT_ATTACK,
		      "no UFO has the all-out attack profile");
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
	commonName = config().getString("common");
	gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	checkAttack();
	checkCalledOff();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_all_out_attack passed");
	return EXIT_SUCCESS;
}
