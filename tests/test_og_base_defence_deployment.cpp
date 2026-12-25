// Base defence deployment as in the original: the defenders take the base's civilian blocks and
// the attackers its player blocks (doc/battle-maps-spec.md section 10)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemapsector.h"
#include "game/state/shared/agent.h"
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

// The spawn type of the first block with a spawn priority holding the unit, if any
bool blockType(Battle &battle, BattleUnit &u, SpawnType &type)
{
	for (auto &b : battle.losBlocks)
	{
		if (b->spawn_priority > 0 && b->contains(u.position))
		{
			type = b->spawn_type;
			return true;
		}
	}
	return false;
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

	for (int run = 0; run < 3; run++)
	{
		auto state = mksp<GameState>();
		if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
		{
			LogError("Failed to load the game state");
			return EXIT_FAILURE;
		}
		state->startGame();
		state->initState();
		state->fillPlayerStartingProperty();

		StateRef<Base> base = {state.get(), state->player_bases.begin()->first};
		std::list<StateRef<Agent>> agents;
		std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 6}};
		const int guards = 0, civilians = 0;
		Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &guards, &civilians,
		                    {}, base->building);
		if (!state->current_battle)
		{
			LogError("FAILED: the base defence did not start");
			return EXIT_FAILURE;
		}
		Battle::enterBattle(*state);
		auto &battle = *state->current_battle;

		int defenders = 0, attackers = 0;
		for (auto &e : battle.units)
		{
			auto &u = *e.second;
			if (u.agent->type->id.find("TURRET") != UString::npos)
			{
				continue;
			}
			SpawnType type = SpawnType::Player;
			const bool inBlock = blockType(battle, u, type);
			if (u.owner == state->getPlayer())
			{
				defenders++;
				check(inBlock && type == SpawnType::Civilian,
				      format("defender {0} ({1}) at {2} is in a civilian block", u.id,
				             u.agent->type.id, u.position));
			}
			else
			{
				attackers++;
				check(inBlock && type == SpawnType::Player,
				      format("attacker {0} at {1} is in a player block", u.id, u.position));
			}
		}
		check(defenders > 0, "the base has defenders");
		check(attackers == 6, format("{0} attackers placed, expected 6", attackers));
		state->current_battle.reset();
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_base_defence_deployment passed");
	return EXIT_SUCCESS;
}
