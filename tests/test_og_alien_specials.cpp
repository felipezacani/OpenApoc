// Multiworm and Popper deaths, the Popper's own blast and the proximity fuse, as in the
// original (doc/alien-specials-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/ai/battleaioriginal.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleitem.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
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
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_MULTIWORM"}, 1},
	                                             {{state.get(), "AGENTTYPE_POPPER"}, 2}};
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

std::list<sp<BattleUnit>> unitsOfType(GameState &state, const UString &type)
{
	std::list<sp<BattleUnit>> list;
	for (auto &u : state.current_battle->units)
	{
		if (u.second->agent->type.id == type && !u.second->isDead() && !u.second->retreated)
		{
			list.push_back(u.second);
		}
	}
	return list;
}

void checkMultiworm()
{
	auto state = startBattle();
	auto worm = unitsOfType(*state, "AGENTTYPE_MULTIWORM").front();
	const auto before = unitsOfType(*state, "AGENTTYPE_HYPERWORM").size();
	// A laser kill is not "violent" in OpenApoc's data
	worm->applyDamage(*state, 10000, {state.get(), "DAMAGETYPE_LASER_BEAM"}, BodyPart::Body,
	                  DamageSource::Impact);
	check(worm->isDead(), "the Multiworm is dead");
	check(unitsOfType(*state, "AGENTTYPE_HYPERWORM").size() > before,
	      "a Multiworm killed by a laser releases its Hyperworms");
}

void checkPopperDeath()
{
	auto state = startBattle();
	auto poppers = unitsOfType(*state, "AGENTTYPE_POPPER");
	check(poppers.size() == 2, "two Poppers");
	auto explosions = state->current_battle->explosions.size();
	// The second explosive type (original type 15) is not one of the four
	poppers.front()->applyDamage(*state, 10000, {state.get(), "DAMAGETYPE_EXPLOSIVE_1"},
	                             BodyPart::Body, DamageSource::Impact);
	check(poppers.front()->isDead(), "the first Popper is dead");
	check(state->current_battle->explosions.size() == explosions,
	      "a Popper killed by a sparing hit does not blow up");
	poppers.back()->applyDamage(*state, 10000, {state.get(), "DAMAGETYPE_ARMOR_PIERCING"},
	                            BodyPart::Body, DamageSource::Impact);
	check(poppers.back()->isDead(), "the second Popper is dead");
	check(state->current_battle->explosions.size() > explosions,
	      "a Popper killed by armour piercing rounds blows up");
}

void checkPopperBlast()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	auto poppers = unitsOfType(*state, "AGENTTYPE_POPPER");
	auto popper = poppers.front();
	poppers.back()->retreated = true;
	auto soldier = firstUnit(*state, state->getPlayer());
	popper->setPosition(*state, soldier->position + Vec3<float>{1, 0, 0});
	battle.visibleUnits[popper->owner].insert({state.get(), soldier->id});
	battle.mode = Battle::Mode::TurnBased;
	battle.currentActiveOrganisation = popper->owner;
	if (!battle.originalAI)
	{
		battle.originalAI = mksp<BattleAIOriginal>();
	}
	const auto explosions = battle.explosions.size();
	for (int i = 0; i < 10 && !popper->isDead(); i++)
	{
		battle.originalAI->update(*state, BattleAIOriginal::OG_TICK);
	}
	check(popper->isDead(), "a Popper next to a seen enemy blows itself up in its turn");
	check(battle.explosions.size() > explosions, "with its bomb");
}

void checkPlayerPopper()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	auto poppers = unitsOfType(*state, "AGENTTYPE_POPPER");
	auto popper = poppers.front();
	auto alien = poppers.back();
	popper->changeOwner(*state, state->getPlayer());
	popper->setPosition(*state, alien->position + Vec3<float>{1, 0, 0});
	battle.visibleUnits[popper->owner].insert({state.get(), alien->id});
	if (!battle.originalAI)
	{
		battle.originalAI = mksp<BattleAIOriginal>();
	}
	for (int i = 0; i < 50; i++)
	{
		battle.originalAI->update(*state, BattleAIOriginal::OG_TICK);
	}
	check(!popper->isDead(), "a Popper under the player's control does not blow itself up");
	// Set off from the hand: the bomb goes off, without the death's morale effects
	auto soldier = firstUnit(*state, state->getPlayer());
	soldier->agent->modified_stats.morale = 50;
	sp<AEquipment> bombItem;
	for (auto &e : popper->agent->equipment)
	{
		if (e->type->type == AEquipmentType::Type::Popper)
		{
			bombItem = e;
		}
	}
	check((bool)bombItem, "the Popper carries its bomb");
	const auto explosions = battle.explosions.size();
	if (bombItem)
	{
		popper->useItem(*state, bombItem);
	}
	check(popper->isDead() && battle.explosions.size() > explosions, "the player sets it off");
	check(soldier->agent->modified_stats.morale == 50, "nobody's morale changes");
}

void checkProximity()
{
	auto state = startBattle();
	auto soldier = firstUnit(*state, state->getPlayer());
	auto placeMine = [&](Vec3<float> position)
	{
		auto mine = mksp<AEquipment>();
		mine->type = {state.get(), "AEQUIPMENTTYPE_MARSEC_PROXIMITY_MINE"};
		mine->ammo = 1;
		mine->prime(false, 0, 10.0f);
		mine->activated = true;
		auto item = state->current_battle->placeItem(*state, mine, position);
		item->falling = false;
		return item;
	};
	auto above = placeMine(soldier->position + Vec3<float>{0, 0, 1});
	soldier->triggerProximity(*state);
	check(above->proximityFuseTicks == 0 && above->tileObject,
	      "a mine on another level does not react");
	auto mine = placeMine(soldier->position);
	soldier->triggerProximity(*state);
	auto payload = mine->item->getPayloadType();
	const unsigned fuse =
	    4 * (payload->damage / std::max(1, payload->explosion_depletion_rate) / 2 * 2 + 10);
	check(mine->proximityFuseTicks == fuse,
	      format("a mine goes off after a short fuse ({0} ticks)", mine->proximityFuseTicks));
	// The fuse runs in game ticks in turn-based play too
	state->current_battle->mode = Battle::Mode::TurnBased;
	mine->update(*state, fuse - 1);
	check((bool)mine->tileObject, "not before the fuse runs out");
	mine->update(*state, 1);
	check(!mine->tileObject, "then it explodes, in turn-based play as well");
}

void checkBoomeroid()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	std::vector<sp<BattleUnit>> soldiers;
	for (auto &u : battle.units)
	{
		if (u.second->owner == state->getPlayer() && !u.second->isDead())
		{
			soldiers.push_back(u.second);
		}
	}
	check(soldiers.size() >= 2, "two soldiers");
	auto boomeroid = mksp<AEquipment>();
	boomeroid->type = {state.get(), "AEQUIPMENTTYPE_BOOMEROID"};
	boomeroid->ammo = 1;
	boomeroid->prime(false, 0, 1.0f);
	boomeroid->activated = true;
	Vec3<int> at = soldiers[0]->position;
	const int dx = at.x < battle.size.x / 2 ? 8 : -8;
	auto item = battle.placeItem(
	    *state, boomeroid, Vec3<float>{at.x + dx + 0.5f, at.y + 0.5f, soldiers[0]->position.z});
	item->falling = false;
	// 8 tiles straight is 16 in the original's distance; the nearer of two moving units wins
	soldiers[1]->setPosition(
	    *state, Vec3<float>{at.x + dx / 2 + 0.5f, at.y + 0.5f, soldiers[0]->position.z});
	soldiers[0]->triggerProximity(*state);
	check(item->boomeroidTarget == soldiers[0] && item->boomeroidDistance == 16,
	      format("it remembers a unit 8 tiles away ({0})", item->boomeroidDistance));
	soldiers[1]->triggerProximity(*state);
	check(item->boomeroidTarget == soldiers[1] && item->boomeroidDistance == 8,
	      format("and the nearer one ({0})", item->boomeroidDistance));
	soldiers[0]->triggerProximity(*state);
	check(item->boomeroidTarget == soldiers[1], "a farther unit does not take its place");
	item->update(*state, 1);
	check(item->falling && item->boomeroidDistance == 30 && !item->boomeroidTarget,
	      "then it hops and forgets");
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

	checkMultiworm();
	checkPopperDeath();
	checkPopperBlast();
	checkPlayerPopper();
	checkProximity();
	checkBoomeroid();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_alien_specials passed");
	return EXIT_SUCCESS;
}
