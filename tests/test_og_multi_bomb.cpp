// The Disruptor Multi-Bomb splits into one fragment per hostile vehicle in reach, at most six
// (doc/city-rules-spec.md 7)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/organisation.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/tilemap.h"
#include <glm/glm.hpp>
#include <iostream>
#include <set>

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

// Lets a bomb expire at `at` with `hostile` alien probes and one Megapol car in reach; returns
// the fragments made
std::vector<sp<Projectile>> split(int hostile)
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
	auto &city = state->current_city;
	state->getPlayer()->current_relations[state->getAliens()] = -100.0f;
	state->getPlayer()->current_relations[{state.get(), "ORG_MEGAPOL"}] = 0.0f;

	StateRef<VEquipmentType> launcher = {state.get(),
	                                     "VEQUIPMENTTYPE_DISRUPTOR_MULTI-BOMB_LAUNCHER"};
	check(launcher->splitIntoTypes.size() == 1, "the bomb names one fragment type");
	auto fragmentType = launcher->splitIntoTypes.front();
	check(fragmentType->speed == 22 && fragmentType->range == 400 && fragmentType->damage == 65,
	      "the fragment is the original's weapon record 24");

	const Vec3<float> at = {70.5f, 70.5f, 10.5f};
	auto hawk = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                               state->getPlayer(), at + Vec3<float>{-30.0f, 0.0f, 0.0f}, 0.0f);
	for (int i = 0; i < hostile; i++)
	{
		// Within 12.5 tiles (400 units)
		city->placeVehicle(
		    *state, {state.get(), "VEHICLETYPE_ALIEN_PROBE"}, state->getAliens(),
		    at + Vec3<float>{(float)(i % 4) * 2.0f - 3.0f, (float)(i / 4) * 2.0f, 0.0f}, 0.0f);
	}
	// Out of reach
	city->placeVehicle(*state, {state.get(), "VEHICLETYPE_ALIEN_PROBE"}, state->getAliens(),
	                   at + Vec3<float>{14.0f, 0.0f, 0.0f}, 0.0f);
	// Not hostile
	city->placeVehicle(*state, {state.get(), "VEHICLETYPE_POLICE_HOVERCAR"},
	                   {state.get(), "ORG_MEGAPOL"}, at + Vec3<float>{0.0f, -2.0f, 0.0f}, 0.0f);

	auto bomb = mksp<Projectile>(Projectile::Type::Missile, StateRef<Vehicle>{state.get(), hawk},
	                             StateRef<Vehicle>{}, at, at, Vec3<float>{1.0f, 0.0f, 0.0f}, 0,
	                             1600, 98, 0, 0, 0, std::list<sp<Image>>{}, nullptr,
	                             StateRef<DoodadType>{}, nullptr, 0, launcher->splitIntoTypes);
	city->projectiles.clear();
	city->projectiles.insert(bomb);
	city->handleProjectileHit(*state, bomb, false, false, true);
	std::vector<sp<Projectile>> fragments(city->projectiles.begin(), city->projectiles.end());
	std::set<UString> targets;
	for (auto &f : fragments)
	{
		check(f->trackedVehicle && f->trackedVehicle->owner == state->getAliens(),
		      "each fragment chases a hostile craft");
		check(glm::length(f->trackedVehicle->position - at) < 12.5f, "within reach");
		targets.insert(f->trackedVehicle.id);
	}
	check(targets.size() == fragments.size(), "one fragment per craft");
	return fragments;
}

void checkSplit()
{
	check(split(8).size() == 6, "at most six fragments");
	check(split(2).size() == 2, "one per craft in reach");
	check(split(0).empty(), "none without a target");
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

	checkSplit();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_multi_bomb passed");
	return EXIT_SUCCESS;
}
