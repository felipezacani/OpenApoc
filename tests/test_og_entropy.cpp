// The Entropy enzyme: a hit adds its damage to the unit's counter, which eats armour, natural
// armour and carried items, as in the original (doc/entropy-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battlehazard.h"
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

std::list<sp<AEquipment>> wornArmour(BattleUnit &unit)
{
	std::list<sp<AEquipment>> worn;
	for (auto part :
	     {BodyPart::Body, BodyPart::Legs, BodyPart::Helmet, BodyPart::LeftArm, BodyPart::RightArm})
	{
		if (auto e = unit.agent->getArmor(part))
		{
			worn.push_back(e);
		}
	}
	return worn;
}

int totalDurability(BattleUnit &unit)
{
	int total = 0;
	for (auto &e : unit.agent->equipment)
	{
		total += e->armor;
	}
	return total;
}

void checkHit()
{
	auto state = startBattle();
	auto unit = firstUnit(*state, state->getPlayer());
	unit->enzymeDebuffIntensity = 0;
	unit->applyEntropyHit(*state, 18);
	check(unit->enzymeDebuffIntensity == 18,
	      format("an Entropy hit adds its damage ({0})", unit->enzymeDebuffIntensity));
	unit->enzymeDebuffIntensity = 250;
	unit->applyEntropyHit(*state, 18);
	check(unit->enzymeDebuffIntensity == 255, "at most 255");
}

void checkWornArmour()
{
	auto state = startBattle();
	auto unit = firstUnit(*state, state->getPlayer());
	auto worn = wornArmour(*unit);
	if (worn.empty())
	{
		unit->agent->addEquipmentByType(*state, {state.get(), "AEQUIPMENTTYPE_MEGAPOL_BODY_ARMOR"},
		                                EquipmentSlotType::ArmorBody, false);
		worn = wornArmour(*unit);
	}
	check(!worn.empty(), "the soldier wears armour");
	// Keep one piece so the random pick is known
	while (worn.size() > 1)
	{
		unit->agent->removeEquipment(*state, worn.back());
		worn.pop_back();
	}
	auto piece = worn.front();
	piece->armor = 25;
	const int before = totalDurability(*unit) - piece->armor;
	unit->enzymeDebuffIntensity = 10;
	unit->applyEnzymeEffect(*state);
	check(piece->armor == 15, format("the worn piece loses the counter ({0})", piece->armor));
	check(totalDurability(*unit) - piece->armor == before, "nothing else is eaten");
	check(unit->enzymeDebuffIntensity == 9, "the counter falls by 1");
	// A piece that is eaten through passes the rest to the carried items
	piece->armor = 4;
	unit->applyEnzymeEffect(*state);
	check(wornArmour(*unit).empty(), "the piece is destroyed");
	check(totalDurability(*unit) < before, "the rest eats the carried items");
}

void checkNaturalArmour()
{
	auto state = startBattle();
	auto alien = firstUnit(*state, state->getAliens());
	int parts = 0;
	for (auto &a : alien->agent->type->armor)
	{
		parts += a.second > 0;
	}
	check(parts > 0, "an Anthropod has natural armour");
	alien->naturalArmorLoss.clear();
	alien->enzymeDebuffIntensity = 2 * parts;
	alien->applyEnzymeEffect(*state);
	int loss = 0;
	for (auto &l : alien->naturalArmorLoss)
	{
		loss += l.second;
		check(l.second >= 1, "every part loses natural armour");
	}
	check(loss >= 2 * parts, format("natural armour loses about the counter ({0})", loss));
}

void checkTiming()
{
	auto state = startBattle();
	auto unit = firstUnit(*state, state->getPlayer());
	unit->enzymeDebuffIntensity = 100;
	unit->enzymeDebuffTicksAccumulated = 0;
	unit->updateStateAndStats(*state, 23);
	check(unit->enzymeDebuffIntensity == 100, "no step before 24 ticks");
	unit->updateStateAndStats(*state, 1);
	check(unit->enzymeDebuffIntensity == 99, "a step every 24 ticks");
	state->current_battle->mode = Battle::Mode::TurnBased;
	unit->updateStateAndStats(*state, TICKS_PER_TURN);
	check(unit->enzymeDebuffIntensity == 99 - 66,
	      format("66 steps a turn-based round ({0})", unit->enzymeDebuffIntensity));
}

void checkGas()
{
	auto state = startBattle();
	auto unit = firstUnit(*state, state->getPlayer());
	unit->enzymeDebuffIntensity = 10;
	const Vec3<int> from = unit->position;
	// One tile towards the middle of the map
	const int step = from.x < state->current_battle->size.x / 2 ? 1 : -1;
	const Vec3<int> to = from + Vec3<int>{step, 0, 0};
	check(BattleHazardMap::get(*state, from) == 0 && BattleHazardMap::get(*state, to) == 0,
	      "no gas to begin with");
	unit->setPosition(*state, unit->position + Vec3<float>{(float)step, 0, 0});
	check(BattleHazardMap::get(*state, from) == 0 && BattleHazardMap::get(*state, to) == 0,
	      "moving leaves no Entropy gas");
	unit->applyEnzymeEffect(*state);
	check(BattleHazardMap::get(*state, to) != 0, "an Entropy step places gas on the unit's tile");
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

	checkHit();
	checkWornArmour();
	checkNaturalArmour();
	checkTiming();
	checkGas();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_entropy passed");
	return EXIT_SUCCESS;
}
