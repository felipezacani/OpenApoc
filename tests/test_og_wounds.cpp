// Bleeding every 100 original ticks and four times a turn-based round; two medikits heal two
// body parts, a wound every 150 original ticks, as in the original (doc/wounds-spec.md)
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

// A new game with a real-time raid on the first building with a battle map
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
		    a.second->owner == state->getPlayer())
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
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 2}};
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

sp<BattleUnit> firstUnit(GameState &state, StateRef<Organisation> owner)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == owner && !u.second->isDead())
		{
			return u.second;
		}
	}
	LogError("No unit of {0}", owner.id);
	exit(EXIT_FAILURE);
}

void emptyHands(GameState &state, BattleUnit &unit)
{
	for (auto slot : {EquipmentSlotType::LeftHand, EquipmentSlotType::RightHand})
	{
		while (auto e = unit.agent->getFirstItemInSlot(slot))
		{
			unit.agent->removeEquipment(state, e);
		}
	}
}

sp<BattleUnit> woundedUnit(GameState &state)
{
	auto unit = firstUnit(state, state.getPlayer());
	unit->agent->current_stats.health = 60;
	unit->agent->modified_stats.health = 50;
	unit->fatalWounds[BodyPart::Body] = 2;
	unit->fatalWounds[BodyPart::Legs] = 1;
	unit->woundTicksAccumulated = 0;
	return unit;
}

void checkBleeding()
{
	auto state = startBattle();
	auto unit = woundedUnit(*state);
	auto &health = unit->agent->modified_stats.health;
	unit->updateWoundsAndHealing(*state, 399);
	check(health == 50, "no bleeding before 400 ticks");
	unit->updateWoundsAndHealing(*state, 1);
	check(health == 47,
	      format("every 400 ticks the unit loses its wounds in health ({0})", health));
	// Turn based: four times a round
	state->current_battle->mode = Battle::Mode::TurnBased;
	unit->updateStateAndStats(*state, TICKS_PER_TURN);
	check(health == 35, format("a turn-based round bleeds four times ({0})", health));
}

void checkMedikit()
{
	auto state = startBattle();
	auto unit = woundedUnit(*state);
	auto &health = unit->agent->modified_stats.health;
	const StateRef<AEquipmentType> medikit = {state.get(), "AEQUIPMENTTYPE_MEDI-KIT"};
	emptyHands(*state, *unit);
	unit->agent->addEquipmentByType(*state, medikit, EquipmentSlotType::RightHand, false);
	unit->agent->addEquipmentByType(*state, medikit, EquipmentSlotType::LeftHand, false);

	check(unit->useMedikit(*state, BodyPart::Body, true), "the right hand heals the body");
	check(!unit->useMedikit(*state, BodyPart::Body, false), "not the same part with both hands");
	check(unit->useMedikit(*state, BodyPart::Legs, false), "the left hand heals the legs");
	unit->updateMedikitHealing(*state, TICKS_PER_MEDIKIT_HEAL - 1);
	check(unit->fatalWounds[BodyPart::Body] == 2 && health == 50, "no heal before 600 ticks");
	unit->updateMedikitHealing(*state, 1);
	check(unit->fatalWounds[BodyPart::Body] == 1 && unit->fatalWounds[BodyPart::Legs] == 0,
	      "each hand heals a wound of its part at once");
	check(health == 60, format("each healed wound gives 5 health ({0})", health));
	check(unit->isHealing && !unit->isHealingLeft, "a healed part frees its hand");
	unit->updateMedikitHealing(*state, TICKS_PER_MEDIKIT_HEAL);
	check(unit->fatalWounds[BodyPart::Body] == 0 && health == 60, "health stays at the maximum");
	check(!unit->isHealingPart(), "nothing left to heal");

	// A hand without a medikit stops healing
	unit->fatalWounds[BodyPart::Body] = 1;
	unit->useMedikit(*state, BodyPart::Body, true);
	emptyHands(*state, *unit);
	unit->updateMedikitHealing(*state, TICKS_PER_MEDIKIT_HEAL);
	check(unit->fatalWounds[BodyPart::Body] == 1 && !unit->isHealing,
	      "the medikit must stay in the hand");

	// Turn based: one wound for the time units, no health
	unit->agent->addEquipmentByType(*state, medikit, EquipmentSlotType::RightHand, false);
	state->current_battle->mode = Battle::Mode::TurnBased;
	health = 40;
	unit->agent->modified_stats.time_units = unit->initialTU;
	check(unit->useMedikit(*state, BodyPart::Body, true), "turn-based healing");
	check(unit->fatalWounds[BodyPart::Body] == 0 && health == 40,
	      format("turn-based healing gives no health ({0})", health));
	check(unit->agent->modified_stats.time_units == unit->initialTU - unit->getMedikitCost(),
	      "turn-based healing costs time units");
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

	checkBleeding();
	checkMedikit();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_wounds passed");
	return EXIT_SUCCESS;
}
