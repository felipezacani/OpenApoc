// Destroying a lab or workshop removes its lab and frees its staff
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/facility.h"
#include "game/state/gamestate.h"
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

void checkDestroyLab()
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

	auto base = state->player_bases.begin()->second;
	StateRef<FacilityType> type = {state.get(), "FACILITYTYPE_QUANTUM_PHYSICS_LAB"};
	Vec2<int> pos = {-1, -1};
	for (int x = 0; x < Base::SIZE && pos.x < 0; x++)
	{
		for (int y = 0; y < Base::SIZE && pos.x < 0; y++)
		{
			if (base->canBuildFacility(type, {x, y}, true) == Base::BuildError::NoError)
			{
				pos = {x, y};
			}
		}
	}
	check(pos.x >= 0, "room for a lab");
	if (pos.x < 0)
	{
		return;
	}
	base->buildFacility(*state, type, pos, true);
	auto facility = base->getFacility(pos);
	check(facility && facility->lab, "the new lab has its lab");
	if (!facility || !facility->lab)
	{
		return;
	}
	const auto labId = facility->lab.id;
	check(state->research.labs.find(labId) != state->research.labs.end(), "the lab is listed");

	// A physicist assigned to it
	sp<Agent> physicist;
	for (auto &a : state->agents)
	{
		if (a.second->owner == state->getPlayer() &&
		    a.second->type->role == AgentType::Role::Physicist)
		{
			physicist = a.second;
			break;
		}
	}
	if (physicist)
	{
		facility->lab->assigned_agents.push_back({state.get(), physicist});
		physicist->lab_assigned = facility->lab;
	}

	const auto labsBefore = state->research.labs.size();
	base->destroyFacility(*state, pos);
	check(!base->getFacility(pos), "the lab is gone");
	check(state->research.labs.find(labId) == state->research.labs.end(),
	      "its lab is removed from the research labs");
	check(state->research.labs.size() == labsBefore - 1, "exactly one lab is removed");
	if (physicist)
	{
		check(!physicist->lab_assigned, "the physicist is free again");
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

	checkDestroyLab();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_destroy_lab passed");
	return EXIT_SUCCESS;
}
