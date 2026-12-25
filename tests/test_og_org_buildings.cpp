// Each organisation's list of buildings follows the buildings' owners when a building changes
// hands (the first base at a new game, a lost base), and a loaded game makes the same lists, so
// that a loaded game plays on as the uninterrupted one does
#include "framework/configfile.h"
#include "framework/filesystem.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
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

bool listed(const Organisation &org, const StateRef<Building> &building)
{
	for (auto &b : org.buildings)
	{
		if (b == building)
		{
			return true;
		}
	}
	return false;
}

// Every organisation's list holds exactly the buildings it owns
void checkOwners(GameState &state, const UString &when)
{
	for (auto &o : state.organisations)
	{
		size_t owned = 0;
		for (auto &c : state.cities)
		{
			for (auto &b : c.second->buildings)
			{
				if (b->owner == o.second)
				{
					owned++;
					check(listed(*o.second, b),
					      format("{0}: {1} lists its building {2}", when, o.first, b.id));
				}
			}
		}
		check(o.second->buildings.size() == owned,
		      format("{0}: {1} lists {2} buildings and owns {3}", when, o.first,
		             o.second->buildings.size(), owned));
	}
}

// A save of the game, loaded, has the same lists in the same order
void checkRoundTrip(GameState &state, const UString &when)
{
	const UString path =
	    (fs::temp_directory_path() / "openapoc_test_og_org_buildings.save").string();
	check(state.saveGame(path, true, false), when + ": the game saves");
	auto loaded = mksp<GameState>();
	check(loaded->loadGame(path), when + ": the save loads");
	loaded->initState();
	fs::remove(path);
	for (auto &o : state.organisations)
	{
		auto &other = loaded->organisations[o.first];
		UString a, b;
		for (auto &bld : o.second->buildings)
		{
			a += bld.id + " ";
		}
		for (auto &bld : other->buildings)
		{
			b += bld.id + " ";
		}
		check(a == b, format("{0}: {1}'s buildings after loading are\n  {2}\ninstead of\n  {3}",
		                     when, o.first, b, a));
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

	auto base = state->player_bases.begin()->second;
	const StateRef<Building> building = base->building;
	check(listed(*state->getPlayer(), building), "X-COM lists its first base's building");
	check(!listed(*state->getGovernment(), building),
	      "the government no longer lists X-COM's first base's building");
	checkOwners(*state, "new game");
	checkRoundTrip(*state, "new game");

	// The base lost: its building goes back to the government
	base->die(*state, false);
	check(building->owner == state->getGovernment(),
	      "the lost base's building is the government's");
	check(!listed(*state->getPlayer(), building), "X-COM no longer lists the lost base's building");
	check(listed(*state->getGovernment(), building),
	      "the government lists the lost base's building");
	checkOwners(*state, "base lost");
	checkRoundTrip(*state, "base lost");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_org_buildings passed");
	return EXIT_SUCCESS;
}
