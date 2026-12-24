// Who defends a base in the original: the people in it and the agents in its parked craft, with
// four places per turret cell left for the turrets and each type cut in proportion
// (doc/battle-maps-spec.md section 2)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/facility.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/city/facilitytype.h"
#include "game/state/shared/agent.h"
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
	return state;
}

// Moves every X-COM person to nowhere, then puts the given numbers in the base
void staffBase(GameState &state, StateRef<Base> base, int soldiers, int biochemists, int engineers)
{
	for (auto &a : state.agents)
	{
		if (a.second->owner == state.getPlayer())
		{
			a.second->currentBuilding = {};
		}
	}
	const std::map<UString, int> counts = {{"AGENTTYPE_X-COM_AGENT_HUMAN", soldiers},
	                                       {"AGENTTYPE_X-COM_BIOCHEMIST", biochemists},
	                                       {"AGENTTYPE_X-COM_MECHANIC", engineers}};
	for (auto &[type, count] : counts)
	{
		for (int i = 0; i < count; i++)
		{
			auto a = state.agent_generator.createAgent(state, state.getPlayer(), {&state, type});
			a->homeBuilding = base->building;
			a->currentBuilding = base->building;
		}
	}
}

std::map<AgentType::Role, int> byRole(const std::list<StateRef<Agent>> &agents)
{
	std::map<AgentType::Role, int> count;
	for (auto &a : agents)
	{
		count[a->type->role]++;
	}
	return count;
}

void addTurrets(GameState &state, StateRef<Base> base, int count)
{
	for (int i = 0; i < count; i++)
	{
		base->facilities.push_back(
		    mksp<Facility>(StateRef<FacilityType>{&state, "FACILITYTYPE_SECURITY_STATION"}));
	}
}

void checkFew()
{
	auto state = prepare();
	StateRef<Base> base = {state.get(), state->player_bases.begin()->first};
	staffBase(*state, base, 10, 5, 5);
	auto d = byRole(BattleMap::getBaseDefenders(*state, base));
	check(d[AgentType::Role::Soldier] == 10 && d[AgentType::Role::BioChemist] == 5 &&
	          d[AgentType::Role::Engineer] == 5,
	      format("few people: all take part ({0} {1} {2})", d[AgentType::Role::Soldier],
	             d[AgentType::Role::BioChemist], d[AgentType::Role::Engineer]));
}

void checkCut()
{
	auto state = prepare();
	StateRef<Base> base = {state.get(), state->player_bases.begin()->first};
	// 30 soldiers, 15 and 15 staff: 60 people for 36 places, each type cut to 3/5
	staffBase(*state, base, 30, 15, 15);
	auto d = byRole(BattleMap::getBaseDefenders(*state, base));
	check(d[AgentType::Role::Soldier] == 18 && d[AgentType::Role::BioChemist] == 9 &&
	          d[AgentType::Role::Engineer] == 9,
	      format("60 people: 18 9 9 expected, got {0} {1} {2}", d[AgentType::Role::Soldier],
	             d[AgentType::Role::BioChemist], d[AgentType::Role::Engineer]));
}

void checkTurrets()
{
	auto state = prepare();
	StateRef<Base> base = {state.get(), state->player_bases.begin()->first};
	// Two turret cells leave 28 places: 40 soldiers and 0 staff gives 28 soldiers
	staffBase(*state, base, 40, 0, 0);
	addTurrets(*state, base, 2);
	auto d = byRole(BattleMap::getBaseDefenders(*state, base));
	check(d[AgentType::Role::Soldier] == 28,
	      format("two turret cells: 28 soldiers expected, got {0}", d[AgentType::Role::Soldier]));
	// Five cells leave 36 - 12 places, the most turrets can take
	addTurrets(*state, base, 3);
	d = byRole(BattleMap::getBaseDefenders(*state, base));
	check(d[AgentType::Role::Soldier] == 24,
	      format("five turret cells: 24 soldiers expected, got {0}", d[AgentType::Role::Soldier]));
	// A turret still being built takes no places
	auto building =
	    mksp<Facility>(StateRef<FacilityType>{state.get(), "FACILITYTYPE_SECURITY_STATION"});
	building->buildTime = 5;
	base->facilities.push_back(building);
	d = byRole(BattleMap::getBaseDefenders(*state, base));
	check(d[AgentType::Role::Soldier] == 24,
	      format("unfinished turret: 24 soldiers expected, got {0}", d[AgentType::Role::Soldier]));
}

void checkStaffAway()
{
	auto state = prepare();
	StateRef<Base> base = {state.get(), state->player_bases.begin()->first};
	staffBase(*state, base, 0, 4, 0);
	// A biochemist who lives at the base but is out does not take part
	for (auto &a : state->agents)
	{
		if (a.second->type->role == AgentType::Role::BioChemist &&
		    a.second->currentBuilding == base->building)
		{
			a.second->currentBuilding = {};
			break;
		}
	}
	auto d = byRole(BattleMap::getBaseDefenders(*state, base));
	check(d[AgentType::Role::BioChemist] == 3,
	      format("staff out of the base: 3 expected, got {0}", d[AgentType::Role::BioChemist]));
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

	checkFew();
	checkCut();
	checkTurrets();
	checkStaffAway();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_base_defenders passed");
	return EXIT_SUCCESS;
}
