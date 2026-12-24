// Starting a raid drops the building owner's attitude to X-COM to -60 if it was higher
// (doc/organisations-spec.md 4)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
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

void checkRaid()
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

	auto player = state->getPlayer();
	StateRef<Organisation> megapol = {state.get(), "ORG_MEGAPOL"};
	StateRef<Organisation> cult = {state.get(), "ORG_CULT_OF_SIRIUS"};
	StateRef<Organisation> marsec = {state.get(), "ORG_MARSEC"};

	// A friendly owner becomes hostile at -60; nobody else's attitude changes
	megapol->current_relations[player] = 40.0f;
	marsec->current_relations[megapol] = 80.0f;
	marsec->current_relations[player] = 10.0f;
	megapol->raidedByPlayer(*state);
	check(megapol->getRelationTo(player) == -60.0f, "a friendly owner drops to -60");
	check(player->getRelationTo(megapol) == -60.0f, "X-COM's attitude mirrors the owner's");
	check(megapol->isRelatedTo(player) == Organisation::Relation::Hostile,
	      "the raided owner is hostile");
	check(marsec->getRelationTo(player) == 10.0f, "no ripple to the owner's allies");

	// An owner already below -60 keeps its attitude
	cult->current_relations[player] = -90.0f;
	cult->raidedByPlayer(*state);
	check(cult->getRelationTo(player) == -90.0f, "an owner below -60 keeps its attitude");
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

	checkRaid();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_raid_attitude passed");
	return EXIT_SUCCESS;
}
