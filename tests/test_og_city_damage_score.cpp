// The "damage to city" score counts hits by X-COM and the aliens on building tiles
// (doc/city-rules-spec.md 5)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/scenerytiletype.h"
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

void checkScore()
{
	auto state = prepare();
	sp<Scenery> buildingTile, outsideTile;
	for (auto &s : state->current_city->scenery)
	{
		if (!s->tileObject || s->type->value <= 0)
		{
			continue;
		}
		if (!buildingTile && s->building && !s->building->base && s->initialPosition.z > 1 &&
		    s->type->tile_type == SceneryTileType::TileType::General)
		{
			buildingTile = s;
		}
		if (!outsideTile && !s->building)
		{
			outsideTile = s;
		}
	}
	check(buildingTile && outsideTile, "tiles to hit");
	if (!buildingTile || !outsideTile)
	{
		return;
	}
	const int value = buildingTile->type->value;
	const int before = state->totalScore.cityDamage;
	buildingTile->scoreHit(*state, state->getPlayer());
	check(state->totalScore.cityDamage == before - value, "an X-COM hit costs the tile's value");
	check(state->weekScore.cityDamage == -value, "and counts in the week's score");
	buildingTile->scoreHit(*state, state->getAliens());
	check(state->totalScore.cityDamage == before - 2 * value, "an alien hit too");
	buildingTile->scoreHit(*state, {state.get(), "ORG_MEGAPOL"});
	check(state->totalScore.cityDamage == before - 2 * value,
	      "an organisation's hit costs nothing");
	outsideTile->scoreHit(*state, state->getPlayer());
	check(state->totalScore.cityDamage == before - 2 * value,
	      "a tile outside any building costs nothing");
	// Destroying a tile costs nothing by itself
	buildingTile->die(*state, true);
	outsideTile->die(*state, true);
	check(state->totalScore.cityDamage == before - 2 * value, "destruction costs nothing more");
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

	checkScore();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_city_damage_score passed");
	return EXIT_SUCCESS;
}
