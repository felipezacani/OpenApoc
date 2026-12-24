// How a battle ends, as in the original (doc/battle-end-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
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
	state->rng.seed(4242ULL);
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

// A battle at a building of the human city with the player's soldiers, a few aliens and civilians
sp<Battle> startBattle(GameState &state, int civilians = 4, int guards = 0)
{
	StateRef<Building> building;
	for (auto &b : state.cities["CITYMAP_HUMAN"]->buildings)
	{
		if (!b->base && b->battle_map && !building)
		{
			building = b;
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state.agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state.getPlayer())
		{
			agents.emplace_back(&state, a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getPlayer() && !craft)
		{
			craft = {&state, v.first};
		}
	}
	std::map<StateRef<AgentType>, int> aliens = {{{&state, "AGENTTYPE_ANTHROPOD"}, 3}};
	Battle::beginBattle(state, false, state.getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state.current_battle)
	{
		LogError("Battle did not start");
		exit(EXIT_FAILURE);
	}
	Battle::enterBattle(state);
	return state.current_battle;
}

std::vector<sp<BattleUnit>> unitsOf(Battle &battle, StateRef<Organisation> org)
{
	std::vector<sp<BattleUnit>> list;
	for (auto &u : battle.units)
	{
		if (u.second->owner == org)
		{
			list.push_back(u.second);
		}
	}
	return list;
}

void knockOut(BattleUnit &u) { u.stunDamage = u.agent->getHealth(); }

// Agents killed in a battle are noted for removal when the battle is left
bool agentExists(GameState &state, const UString &id)
{
	auto it = state.agents.find(id);
	return it != state.agents.end() && !it->second->isDead() &&
	       state.agentsDeathNote.find(id) == state.agentsDeathNote.end();
}

// Section 1: unless the player won, an unconscious agent is lost; after a win it comes home
void checkUnconsciousAgents(bool won)
{
	auto state = prepare();
	auto battle = startBattle(*state);
	auto agents = unitsOf(*battle, state->getPlayer());
	check(agents.size() >= 2, "the player has at least two units");
	knockOut(*agents[0]);
	const UString downed = agents[0]->agent.id, standing = agents[1]->agent.id;
	battle->playerWon = won;
	Battle::finishBattle(*state);
	state->current_battle.reset();
	check(agentExists(*state, downed) == won,
	      format("an unconscious agent {0} after a {1}", won ? "comes home" : "is lost",
	             won ? "win" : "loss"));
	check(agentExists(*state, standing), "a conscious agent comes home");
}

// Clears what a unit sees and targets, so only the rules under test decide
void blind(Battle &battle, BattleUnit &u)
{
	u.visibleUnits.clear();
	u.visibleEnemies.clear();
	u.targetUnit.clear();
	u.focusUnit.clear();
	u.stopAttacking();
	battle.visibleUnits[u.owner].clear();
	battle.visibleEnemies[u.owner].clear();
}

// Section 2: an unconscious agent is lost; with every enemy down the others get away; an agent in
// a conscious enemy's line of sight is lost even when the enemy does not see it
void checkAbort()
{
	auto state = prepare();
	auto battle = startBattle(*state);
	auto agents = unitsOf(*battle, state->getPlayer());
	auto aliens = unitsOf(*battle, state->getAliens());
	check(agents.size() >= 3 && !aliens.empty(), "agents and aliens in the battle");
	for (auto &a : aliens)
	{
		knockOut(*a);
		blind(*battle, *a);
	}
	for (auto &a : agents)
	{
		blind(*battle, *a);
	}
	knockOut(*agents[0]);
	check(battle->killStrandedUnits(*state, state->getPlayer(), true) == 1,
	      "with every enemy down only the unconscious agent would be lost");
	// One alien wakes up where the second agent stands, facing any way, seeing nothing
	auto &alien = *aliens[0];
	alien.stunDamage = 0;
	alien.setPosition(*state, agents[1]->position);
	blind(*battle, alien);
	check(battle->killStrandedUnits(*state, state->getPlayer(), true) >= 2,
	      "an agent in a conscious enemy's line of sight would be lost");
	const UString downed = agents[0]->agent.id, sighted = agents[1]->agent.id;
	battle->abortMission(*state);
	Battle::finishBattle(*state);
	state->current_battle.reset();
	check(!agentExists(*state, downed), "the unconscious agent is lost on abort");
	check(!agentExists(*state, sighted), "the agent in sight of an enemy is lost on abort");
}

// Section 3: on a win, what the other sides' units still on the map carry is recovered, whether
// they stand or are down; after a loss it is not
void checkRecovery(bool won)
{
	auto state = prepare();
	auto battle = startBattle(*state, 4, 3);
	StateRef<AEquipmentType> medikit = {state.get(), "AEQUIPMENTTYPE_MEDI-KIT"};
	int given = 0;
	for (auto &org : {battle->locationOwner, state->getAliens()})
	{
		for (auto &u : unitsOf(*battle, org))
		{
			if (!u->agent->type->inventory)
			{
				continue;
			}
			if (u->agent->addEquipmentByType(*state, medikit, true))
			{
				given++;
				if (org == state->getAliens())
				{
					knockOut(*u);
				}
				break;
			}
		}
	}
	check(given == 2, format("a guard and an alien carry a medikit ({0})", given));
	for (auto &u : unitsOf(*battle, state->getAliens()))
	{
		knockOut(*u);
	}
	int before = 0;
	for (auto &u : unitsOf(*battle, state->getPlayer()))
	{
		for (auto &e : u->agent->equipment)
		{
			before += e->type == medikit ? 1 : 0;
		}
	}
	battle->playerWon = won;
	Battle::finishBattle(*state);
	const int recovered = battle->cargoLoot[medikit];
	state->current_battle.reset();
	check(recovered == (won ? given : 0),
	      format("{0} medikits recovered from the other sides after a {1} ({2} carried by the "
	             "player's units)",
	             recovered, won ? "win" : "loss", before));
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
		std::cerr << "Must provide common and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}
	Framework fw("OpenApoc", false);
	config().set("OpenApoc.NewFeature.SeedRng", false);

	checkUnconsciousAgents(false);
	checkUnconsciousAgents(true);
	checkAbort();
	checkRecovery(true);
	checkRecovery(false);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_battle_end success");
	return EXIT_SUCCESS;
}
