// The brainsucker's victims, leap and take-over, as in the original
// (doc/brainsucker-attack-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleforces.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tilemap.h"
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
	else
	{
		LogInfo("ok: {0}", what);
	}
}

// Section 1: only X-COM agents (not androids), scientists and organisation staff can be taken
void checkHostTypes(GameState &state)
{
	auto immune = [&state](const UString &id)
	{ return state.agent_types[id]->immuneToBrainsuckers; };
	check(!immune("AGENTTYPE_X-COM_AGENT_HUMAN"), "an X-COM human can be taken");
	check(!immune("AGENTTYPE_X-COM_AGENT_HYBRID"), "an X-COM hybrid can be taken");
	check(immune("AGENTTYPE_X-COM_AGENT_ANDROID"), "an X-COM android cannot be taken");
	check(!immune("AGENTTYPE_X-COM_BIOCHEMIST"), "a scientist can be taken");
	check(!immune("AGENTTYPE_POLICE"), "a police officer can be taken");
	check(!immune("AGENTTYPE_GANGSTER"), "a gangster can be taken");
	check(immune("AGENTTYPE_CORPORATE_BOSS"), "the corporate boss cannot be taken");
	check(immune("AGENTTYPE_CIVILIAN_MALE"), "a civilian cannot be taken");
	check(immune("AGENTTYPE_ANDROID"), "an android cannot be taken");
	check(immune("AGENTTYPE_ALIEN_GREY"), "a grey cannot be taken");
	check(immune("AGENTTYPE_ANTHROPOD"), "an alien cannot be taken");
	check(immune("AGENTTYPE_X-COM_BASE_TURRET_PLASMA"), "a base turret cannot be taken");
}

// A new game with a real-time raid with one brainsucker
sp<GameState> startBattle()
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
	state->fillOrgStartingProperty();
	StateRef<Building> building;
	for (auto &c : state->cities)
	{
		for (auto &b : c.second->buildings)
		{
			if (!b->base && b->battle_map && !building)
			{
				building = b;
			}
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state->agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state->getPlayer() && !a.second->type->immuneToBrainsuckers)
		{
			agents.emplace_back(state.get(), a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getPlayer() && !craft)
		{
			craft = {state.get(), v.first};
		}
	}
	if (!building || agents.empty() || !craft)
	{
		LogError("No building, agents or craft for the battle");
		exit(EXIT_FAILURE);
	}
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_BRAINSUCKER"}, 1}};
	const int guards = 0, civilians = 0;
	Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state->current_battle)
	{
		LogError("Battle did not start");
		exit(EXIT_FAILURE);
	}
	Battle::enterBattle(*state);
	return state;
}

bool open(GameState &state, Vec3<int> p)
{
	auto &b = *state.current_battle;
	if (p.x < 0 || p.y < 0 || p.x >= b.size.x || p.y >= b.size.y)
	{
		return false;
	}
	auto tile = b.map->getTile(p);
	return tile->getCanStand() && !tile->getUnitIfPresent(true, true);
}

void checkBattle(GameState &state)
{
	auto &battle = *state.current_battle;
	sp<BattleUnit> sucker, soldier;
	for (auto &e : battle.units)
	{
		if (e.second->agent->isBrainsucker && !sucker)
		{
			sucker = e.second;
		}
	}
	if (!sucker)
	{
		LogError("No brainsucker in the battle");
		failed = true;
		return;
	}
	// A soldier with a free tile next to it, at the same level, for the brainsucker
	for (auto &e : battle.units)
	{
		auto &s = *e.second;
		if (s.owner != state.getPlayer() || s.isDead() || soldier)
		{
			continue;
		}
		const Vec3<int> p = s.position;
		for (auto d :
		     {Vec3<int>{1, 0, 0}, Vec3<int>{-1, 0, 0}, Vec3<int>{0, 1, 0}, Vec3<int>{0, -1, 0}})
		{
			if (!soldier && open(state, p + d))
			{
				sucker->setPosition(state, Vec3<float>(p + d) + Vec3<float>{0.5f, 0.5f, 0.0f});
				soldier = e.second;
			}
		}
	}
	if (!soldier)
	{
		LogError("No soldier with a free tile next to it");
		failed = true;
		return;
	}
	sucker->missions.clear();

	check(soldier->canBeBrainsuckedBy(*sucker), "a conscious hostile X-COM human is a victim");
	check(!sucker->canBeBrainsuckedBy(*sucker), "an alien is not a victim");

	// The leap needs the brainsucker's side to see the victim
	battle.visibleUnits[sucker->owner].erase({&state, soldier->id});
	check(!sucker->useBrainsucker(state), "no leap at a victim the side does not see");
	battle.visibleUnits[sucker->owner].insert({&state, soldier->id});
	soldier->brainsucked = true;
	check(!soldier->canBeBrainsuckedBy(*sucker) && !sucker->useBrainsucker(state),
	      "a unit taken over once is never a victim again");
	soldier->brainsucked = false;

	// In turn-based play the leap costs 20% of the turn's time units
	battle.mode = Battle::Mode::TurnBased;
	sucker->initialTU = sucker->agent->modified_stats.time_units = 50;
	const bool leapt = sucker->useBrainsucker(state);
	check(leapt && !sucker->missions.empty() &&
	          sucker->missions.front()->type == BattleUnitMission::Type::Jump,
	      "a brainsucker next to a victim leaps at it");
	check(sucker->agent->modified_stats.time_units == 40,
	      format("the turn-based leap costs 20% of the turn's time units (left {0} of 50)",
	             sucker->agent->modified_stats.time_units));
	sucker->missions.clear();
	battle.mode = Battle::Mode::RealTime;

	// The take-over is refused when the aliens' squads are full
	auto &squads = battle.forces[state.getAliens()].squads;
	std::vector<size_t> sizes;
	for (auto &squad : squads)
	{
		sizes.push_back(squad.units.size());
		while (squad.units.size() < 6)
		{
			squad.units.push_back(sucker);
		}
	}
	const auto owner = soldier->owner;
	check(!soldier->changeOwner(state, state.getAliens()) && soldier->owner == owner,
	      "no change of side when the aliens' squads are full");
	for (size_t i = 0; i < squads.size(); i++)
	{
		squads[i].units.resize(sizes[i]);
	}
	check(soldier->changeOwner(state, state.getAliens()) && soldier->owner == state.getAliens(),
	      "the change of side with room in a squad");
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

	auto state = startBattle();
	checkHostTypes(*state);
	checkBattle(*state);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_brainsucker passed");
	return EXIT_SUCCESS;
}
