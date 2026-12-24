// The personal disruptor shield and stun damage, as in the original (doc/damage-spec.md,
// "Shield" and "Stun")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/research.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/damage.h"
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
	auto equipment = unit.agent->equipment;
	for (auto &e : equipment)
	{
		if (e->equippedSlotType == EquipmentSlotType::LeftHand ||
		    e->equippedSlotType == EquipmentSlotType::RightHand ||
		    e->type->type == AEquipmentType::Type::DisruptorShield)
		{
			unit.agent->removeEquipment(state, e);
		}
	}
}

sp<BattleUnit> shieldedUnit(GameState &state)
{
	auto unit = firstUnit(state, state.getPlayer());
	emptyHands(state, *unit);
	const StateRef<AEquipmentType> shield = {&state, "AEQUIPMENTTYPE_PERSONAL_DISRUPTOR_SHIELD"};
	// The player may use the shield once it is researched
	for (auto &topic : shield->research_dependency.topics)
	{
		state.research.topics[topic.id]->forceComplete();
	}
	// Shields work wherever they are carried
	for (auto slot : {EquipmentSlotType::LeftHand, EquipmentSlotType::General})
	{
		auto e = unit->agent->addEquipmentByType(state, shield, slot, false);
		check(e != nullptr, "a shield is carried");
		if (e)
		{
			e->ammo = 30;
		}
	}
	unit->init(state);
	return unit;
}

void checkShields()
{
	auto state = startBattle();
	auto unit = shieldedUnit(*state);
	check(unit->getShieldPoints(*state) == 200, "shields start a battle full");
	const StateRef<AEquipmentType> shield = {state.get(),
	                                         "AEQUIPMENTTYPE_PERSONAL_DISRUPTOR_SHIELD"};
	check(shield->recharge == 0 && shield->rechargeTB == 0, "the shield item does not recharge");

	// A hit smaller than the shield is taken off the shields in order
	const int health = unit->agent->modified_stats.health;
	const StateRef<DamageType> laser = {state.get(), "DAMAGETYPE_LASER_BEAM"};
	unit->applyDamage(*state, 100, laser, BodyPart::Body, DamageSource::Impact);
	const int points = unit->getShieldPoints(*state);
	check(points >= 200 - 75 && points <= 200 - 25,
	      format("a laser hit of 50 to 150 loses half of it to the shield ({0} left)", points));
	check(unit->agent->modified_stats.health == health, "the shield stops the hit");
	int first = -1;
	for (auto &e : unit->agent->equipment)
	{
		if (e->type->type == AEquipmentType::Type::DisruptorShield)
		{
			first = e->ammo;
			break;
		}
	}
	check(first == points - 100, "the first shield is drained first");

	// One point a second, the first shield that is not full
	unit->regenTicksAccumulated = 0;
	unit->updateRegen(*state, TICKS_PER_SECOND);
	check(unit->getShieldPoints(*state) == points + 1, "the shield regains 1 point a second");

	// A hit at or over the shield breaks every shield and the rest goes on
	unit->agent->modified_stats.health = 10000;
	unit->agent->current_stats.health = 10000;
	unit->applyDamage(*state, 2000, laser, BodyPart::Body, DamageSource::Impact);
	check(unit->getShieldPoints(*state) == 0 && !unit->agent->getFirstShield(*state),
	      "a big hit destroys the shields");
	check(unit->agent->modified_stats.health < 10000, "what is left of a big hit goes on");
}

void checkStun()
{
	auto state = startBattle();
	auto unit = shieldedUnit(*state);
	const StateRef<DamageType> stun = {state.get(), "DAMAGETYPE_STUN"};
	unit->applyDamage(*state, 50, stun, BodyPart::Body, DamageSource::Impact);
	check(unit->getShieldPoints(*state) == 200, "stun does not drain the shield");
	check(unit->stunDamage == 0, "the shield stops stun");
	// Stun goes up to 255
	unit->stunDamage = 0;
	unit->applyDamageDirect(*state, 300, false, BodyPart::Body, 10);
	check(unit->stunDamage == 255, format("stun is capped at 255 ({0})", unit->stunDamage));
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

	checkShields();
	checkStun();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_shields passed");
	return EXIT_SUCCESS;
}
