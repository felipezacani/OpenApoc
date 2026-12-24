// At most 6 small and 4 large labs and workshops per base, as in the original
// (doc/bases-spec.md, "Facilities")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/facility.h"
#include "game/state/gamestate.h"
#include "game/state/shared/organisation.h"
#include "library/strings_format.h"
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

// Clears the base down to its access lift and makes every tile a corridor
void emptyBase(GameState &state, Base &base)
{
	for (int x = 0; x < Base::SIZE; x++)
	{
		for (int y = 0; y < Base::SIZE; y++)
		{
			base.corridors[x][y] = true;
		}
	}
	for (auto it = base.facilities.begin(); it != base.facilities.end();)
	{
		if ((*it)->type->fixed)
		{
			++it;
			continue;
		}
		if ((*it)->lab)
		{
			state.research.labs.erase((*it)->lab.id);
		}
		it = base.facilities.erase(it);
	}
}

// The result of trying to build the type on the first free place
Base::BuildError tryBuild(GameState &state, Base &base, const UString &typeId)
{
	StateRef<FacilityType> type{&state, typeId};
	Base::BuildError last = Base::BuildError::OutOfBounds;
	for (int x = 0; x < Base::SIZE; x++)
	{
		for (int y = 0; y < Base::SIZE; y++)
		{
			last = base.canBuildFacility(type, {x, y});
			if (last == Base::BuildError::NoError)
			{
				base.buildFacility(state, type, {x, y});
				return last;
			}
			if (last == Base::BuildError::TooManyLabs || last == Base::BuildError::NoMoney)
			{
				return last;
			}
		}
	}
	return last;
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
	auto commonName = config().getString("common");
	auto gamestateName = config().getString("gamestate");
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

	auto base = state->player_bases.begin()->second;
	state->getPlayer()->balance = 10000000;

	// Small ones: Bio, Quantum Physics and Workshop share the cap of 6, built or not
	emptyBase(*state, *base);
	check(tryBuild(*state, *base, "FACILITYTYPE_BIOCHEMISTRY_LAB") == Base::BuildError::NoError,
	      "first small lab");
	check(tryBuild(*state, *base, "FACILITYTYPE_QUANTUM_PHYSICS_LAB") == Base::BuildError::NoError,
	      "second small lab");
	for (int i = 0; i < 4; i++)
	{
		check(tryBuild(*state, *base, "FACILITYTYPE_WORKSHOP") == Base::BuildError::NoError,
		      format("workshop {0}", i + 1));
	}
	check(tryBuild(*state, *base, "FACILITYTYPE_BIOCHEMISTRY_LAB") == Base::BuildError::TooManyLabs,
	      "the seventh small lab is refused");
	check(tryBuild(*state, *base, "FACILITYTYPE_STORES") == Base::BuildError::NoError,
	      "other facilities are not capped");
	// Large ones have their own cap of 4
	check(tryBuild(*state, *base, "FACILITYTYPE_ADVANCED_WORKSHOP") == Base::BuildError::NoError,
	      "a large workshop next to 6 small labs");

	emptyBase(*state, *base);
	for (int i = 0; i < 4; i++)
	{
		check(tryBuild(*state, *base, "FACILITYTYPE_ADVANCED_BIOCHEMISTRY_LAB") ==
		          Base::BuildError::NoError,
		      format("large lab {0}", i + 1));
	}
	check(tryBuild(*state, *base, "FACILITYTYPE_ADVANCED_QUANTUM_PHYSICS_LAB") ==
	          Base::BuildError::TooManyLabs,
	      "the fifth large lab is refused");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_lab_cap passed");
	return EXIT_SUCCESS;
}
