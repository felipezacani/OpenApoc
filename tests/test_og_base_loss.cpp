// Losing a base whose building drops below 10% intact, as in the original
// (doc/city-rules-spec.md 3)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/facility.h"
#include "game/state/city/research.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/baselayout.h"
#include "game/state/rules/city/scenerytiletype.h"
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
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

// A second base in another Government building with a base layout
StateRef<Base> secondBase(GameState &state)
{
	for (auto &b : state.current_city->buildings)
	{
		if (!b->base && b->base_layout && b->owner == state.getGovernment())
		{
			auto base = mksp<Base>(state, b);
			base->name = "Base 2";
			state.player_bases[Base::getPrefix() + "2"] = base;
			b->base = {&state, base};
			b->owner = state.getPlayer();
			return b->base;
		}
	}
	return {};
}

// Destroys the building's general tiles above ground until the base is gone; checks that it
// stays until the building is below 10% intact
bool wreck(GameState &state, StateRef<Building> building)
{
	bool ok = true;
	for (auto &s : state.current_city->scenery)
	{
		if (!building->base)
		{
			break;
		}
		if (s->building == building && s->tileObject &&
		    s->type->tile_type == SceneryTileType::TileType::General && s->initialPosition.z > 1)
		{
			s->die(state, true);
			ok = ok && (building->isAtLeastTenPercentIntact() == (bool)building->base);
		}
	}
	return ok && !building->base;
}

void checkLoss()
{
	auto state = prepare();
	auto first = state->current_base;
	auto lost = first->building;
	auto other = secondBase(*state);
	check((bool)other, "a second base");
	if (!other)
	{
		return;
	}

	// Research under way at the lost base
	StateRef<Lab> lab;
	for (auto &f : first->facilities)
	{
		if (f->lab && f->lab->type == ResearchTopic::Type::BioChem)
		{
			lab = f->lab;
			break;
		}
	}
	StateRef<ResearchTopic> topic;
	for (auto &t : state->research.topics)
	{
		if (t.second->type == ResearchTopic::Type::BioChem && !t.second->isComplete() &&
		    t.second->required_lab_size == ResearchTopic::LabSize::Small &&
		    t.second->dependencies.satisfied(state->current_base))
		{
			topic = {state.get(), t.first};
			break;
		}
	}
	check(lab && topic, "a lab and a topic to research");
	if (lab && topic)
	{
		Lab::setResearch(lab, topic, state);
		topic->man_hours_progress = 7;
	}

	int agents = 0, vehicles = 0;
	for (auto &a : state->agents)
	{
		agents += a.second->owner == state->getPlayer() && a.second->homeBuilding == lost;
	}
	for (auto &v : state->vehicles)
	{
		vehicles += v.second->owner == state->getPlayer() && v.second->homeBuilding == lost;
	}
	check(agents > 0 && vehicles > 0, "the base has agents and craft");
	const auto agentCount = state->agents.size();
	const auto vehicleCount = state->vehicles.size();

	check(wreck(*state, lost), "the base is lost exactly when its building is below 10% intact");
	state->cleanUpDeathNote();
	check(state->player_bases.size() == 1, "one base left");
	check(lost->owner == state->getGovernment(), "the building goes to the Government");
	check(state->agents.size() == agentCount, "nobody dies");
	check(state->vehicles.size() == vehicleCount, "no craft is destroyed");
	for (auto &a : state->agents)
	{
		if (a.second->owner == state->getPlayer())
		{
			check(a.second->homeBuilding == other->building, "agents move home to the other base");
		}
	}
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getPlayer())
		{
			check(v.second->homeBuilding == other->building, "craft move home to the other base");
		}
	}
	if (topic)
	{
		check(!topic->current_lab, "the research is unassigned");
		check(topic->man_hours_progress == 7, "the research keeps its progress");
		check(state->research.labs.find(lab.id) == state->research.labs.end(),
		      "the lost base's labs are gone");
	}
}

void checkLastBase()
{
	auto state = prepare();
	auto lost = state->current_base->building;
	const auto agentCount = state->agents.size();
	check(wreck(*state, lost), "the last base is lost too");
	state->cleanUpDeathNote();
	check(state->player_bases.empty(), "no base left");
	check(state->agents.size() == agentCount, "nobody dies with the last base either");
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

	checkLoss();
	checkLastBase();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_base_loss passed");
	return EXIT_SUCCESS;
}
