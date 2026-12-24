// Manufacturing stops when the stores have no room for the next unit, as in the original
// (doc/bases-spec.md, "Manufacturing")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/facility.h"
#include "game/state/city/research.h"
#include "game/state/gamestate.h"
#include "game/state/gametime.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/city/vammotype.h"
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

struct Setup
{
	sp<GameState> state;
	sp<Base> base;
	StateRef<Lab> lab;
	StateRef<ResearchTopic> topic;
	StateRef<AEquipmentType> item;
	UString filler;
};

// A workshop with one engineer making Boomeroids, one hour short of the first unit
Setup prepare()
{
	Setup s;
	s.state = mksp<GameState>();
	if (!s.state->loadGame(commonName) || !s.state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	s.state->startGame();
	s.state->initState();
	s.state->fillPlayerStartingProperty();
	auto &state = *s.state;
	s.base = state.player_bases.begin()->second;
	state.current_base = {&state, state.player_bases.begin()->first};
	for (auto &f : s.base->facilities)
	{
		if (f->lab && f->lab->type == ResearchTopic::Type::Engineering)
		{
			s.lab = f->lab;
			break;
		}
	}
	for (auto &a : state.agents)
	{
		if (a.second->type->role == AgentType::Role::Engineer &&
		    a.second->homeBuilding == s.base->building)
		{
			StateRef<Agent> agent{&state, a.first};
			agent->currentBuilding = agent->homeBuilding;
			agent->lab_assigned = s.lab;
			s.lab->assigned_agents.push_back(agent);
			break;
		}
	}
	s.topic = {&state, "MANUFACTURE_BOOMEROID"};
	s.item = {&state, s.topic->itemId};
	// Vehicle ammo of size 1, to fill the stores
	s.filler = "VEQUIPMENTAMMOTYPE_ELERIUM_115";
	state.getPlayer()->balance = 100000;
	Lab::setResearch(s.lab, s.topic, s.state);
	Lab::setQuantity(s.lab, 3);
	return s;
}

// Leaves the given room in the stores
void leaveRoom(Setup &s, int room)
{
	auto &state = *s.state;
	s.base->inventoryVehicleAmmo[s.filler] = 0;
	const int free = s.base->getCapacityTotal(FacilityType::Capacity::Stores) -
	                 s.base->getCapacityUsed(state, FacilityType::Capacity::Stores);
	s.base->inventoryVehicleAmmo[s.filler] = free - room;
}

// Runs the workshop until one unit is finished
void finishUnit(Setup &s)
{
	s.lab->manufacture_man_hours_invested = s.topic->man_hours - 1;
	s.lab->ticks_since_last_progress = 0;
	Lab::update(TICKS_PER_HOUR, s.lab, s.state);
}

void checkRoom()
{
	auto s = prepare();
	check(s.lab && !s.lab->assigned_agents.empty(), "a workshop with an engineer");
	const int size = s.item->store_space;
	// Room for the unit being made and the next one
	leaveRoom(s, 2 * size);
	const int balance = s.state->getPlayer()->balance;
	finishUnit(s);
	check(s.base->inventoryAgentEquipment[s.item.id] == 1, "the unit reaches the stores");
	check(s.lab->current_project == s.topic, "with room, work goes on");
	check(s.state->getPlayer()->balance == balance - s.topic->cost, "the next unit is paid");
}

void checkNoRoom()
{
	auto s = prepare();
	const int size = s.item->store_space;
	// Room for the unit being made, but not for another one
	leaveRoom(s, 2 * size - 1);
	const int balance = s.state->getPlayer()->balance;
	finishUnit(s);
	check(s.base->inventoryAgentEquipment[s.item.id] == 1, "the finished unit still arrives");
	check(!s.lab->current_project, "with no room for the next unit, the order is cancelled");
	check(s.state->getPlayer()->balance == balance, "the next unit is not paid");
	check(!s.topic->fitsInStores(*s.state, *s.base), "an order is refused with no room");
}

void checkFunds()
{
	auto s = prepare();
	leaveRoom(s, 10 * s.item->store_space);
	// A balance equal to the cost is not enough for the next unit
	s.state->getPlayer()->balance = s.topic->cost;
	finishUnit(s);
	check(!s.lab->current_project, "a balance equal to the cost halts the order");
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

	checkRoom();
	checkNoRoom();
	checkFunds();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_workshop_storage passed");
	return EXIT_SUCCESS;
}
