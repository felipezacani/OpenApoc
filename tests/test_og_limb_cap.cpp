// The damage routine's limb cap, wounds from hits, natural armour wear and the own modifier after
// worn armour, as in the original (doc/aim-and-cap-spec.md B, doc/damage-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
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
	else
	{
		LogInfo("ok: {0}", what);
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
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 1},
	                                             {{state.get(), "AGENTTYPE_MULTIWORM"}, 1}};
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

sp<BattleUnit> unitOfType(GameState &state, const UString &type)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->agent->type.id == type && !u.second->isDead())
		{
			return u.second;
		}
	}
	LogError("No unit of type {0}", type);
	exit(EXIT_FAILURE);
}

sp<BattleUnit> soldierOf(GameState &state)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == state.getPlayer() && !u.second->isDead())
		{
			return u.second;
		}
	}
	LogError("No soldier");
	exit(EXIT_FAILURE);
}

void stripArmour(GameState &state, BattleUnit &u)
{
	auto equipment = u.agent->equipment;
	for (auto &e : equipment)
	{
		if (e->type->type == AEquipmentType::Type::Armor ||
		    e->type->type == AEquipmentType::Type::DisruptorShield)
		{
			u.agent->removeEquipment(state, e);
		}
	}
}

// Full health of the given maximum, no wounds, no stun
void heal(BattleUnit &u, int maxHealth)
{
	u.agent->current_stats.health = maxHealth;
	u.agent->modified_stats.health = maxHealth;
	u.stunDamage = 0;
	for (auto part :
	     {BodyPart::Body, BodyPart::Legs, BodyPart::Helmet, BodyPart::LeftArm, BodyPart::RightArm})
	{
		u.fatalWounds[part] = 0;
		u.naturalArmorLoss[part] = 0;
	}
}

// Health the hit took
int hit(GameState &state, BattleUnit &u, int power, const UString &type, BodyPart part,
        DamageSource source)
{
	const int before = u.agent->modified_stats.health;
	u.applyDamage(state, power, {&state, type}, part, source);
	return before - u.agent->modified_stats.health;
}

// B: legs and arms of body kinds 0 and 1 take at most max health / 3 a hit
void checkCap()
{
	auto state = startBattle();
	auto soldier = soldierOf(*state);
	stripArmour(*state, *soldier);
	check(soldier->agent->type->bodyKind == 0, "the soldier is body kind 0");
	for (auto part : {BodyPart::Legs, BodyPart::LeftArm, BodyPart::RightArm})
	{
		heal(*soldier, 90);
		const int got =
		    hit(*state, *soldier, 200, "DAMAGETYPE_LASER_BEAM", part, DamageSource::Impact);
		check(got == 30, format("part {0}: a hit of 100..300 takes max health / 3 = 30 ({1})",
		                        (int)part, got));
		heal(*soldier, 90);
		const int hazard =
		    hit(*state, *soldier, 60, "DAMAGETYPE_EXPLOSIVE", part, DamageSource::Hazard);
		check(hazard == 30, format("part {0}: blasts are capped too ({1})", (int)part, hazard));
	}
	for (auto part : {BodyPart::Body, BodyPart::Helmet})
	{
		heal(*soldier, 300);
		const int got =
		    hit(*state, *soldier, 200, "DAMAGETYPE_LASER_BEAM", part, DamageSource::Hazard);
		check(got == 200, format("part {0}: no cap on the body or head ({1})", (int)part, got));
	}
	heal(*soldier, 90);
	soldier->applyDamage(*state, 200, {state.get(), "DAMAGETYPE_STUN"}, BodyPart::Legs,
	                     DamageSource::Hazard);
	check(soldier->stunDamage > 30, format("stun is never capped ({0})", soldier->stunDamage));

	auto anthropod = unitOfType(*state, "AGENTTYPE_ANTHROPOD");
	check(anthropod->agent->type->bodyKind == 1, "the anthropod is body kind 1");
	heal(*anthropod, 90);
	const int a =
	    hit(*state, *anthropod, 200, "DAMAGETYPE_LASER_BEAM", BodyPart::Legs, DamageSource::Hazard);
	check(a == 30, format("body kind 1 is capped ({0})", a));

	auto worm = unitOfType(*state, "AGENTTYPE_MULTIWORM");
	check(worm->agent->type->bodyKind == 2, "the multiworm is body kind 2");
	heal(*worm, 300);
	const int armour = worm->agent->getNaturalArmor(*state, BodyPart::Legs);
	const int w =
	    hit(*state, *worm, 200, "DAMAGETYPE_LASER_BEAM", BodyPart::Legs, DamageSource::Hazard);
	check(w == 200 - armour, format("body kind 2 is not capped ({0})", w));
	state->current_battle.reset();
}

// B.4, D: the wound roll uses the damage before the cap, and a part gets a wound from a hit only
// while it has none
void checkWounds()
{
	auto state = startBattle();
	auto soldier = soldierOf(*state);
	stripArmour(*state, *soldier);
	// 200 against max health 90: a sure wound before the cap, 1 in 3 after it
	int wounded = 0;
	for (int i = 0; i < 20; i++)
	{
		heal(*soldier, 90);
		hit(*state, *soldier, 200, "DAMAGETYPE_LASER_BEAM", BodyPart::Legs, DamageSource::Hazard);
		wounded += soldier->fatalWounds[BodyPart::Legs] > 0 ? 1 : 0;
	}
	check(wounded == 20, format("the roll uses the damage before the cap ({0} of 20)", wounded));

	heal(*soldier, 90);
	soldier->fatalWounds[BodyPart::Legs] = 1;
	hit(*state, *soldier, 200, "DAMAGETYPE_LASER_BEAM", BodyPart::Legs, DamageSource::Hazard);
	check(
	    soldier->fatalWounds[BodyPart::Legs] == 1,
	    format("a wounded part gets no second wound ({0})", soldier->fatalWounds[BodyPart::Legs]));

	// A killing hit gives no wound
	heal(*soldier, 90);
	hit(*state, *soldier, 500, "DAMAGETYPE_LASER_BEAM", BodyPart::Body, DamageSource::Hazard);
	check(soldier->isDead() && soldier->fatalWounds[BodyPart::Body] == 0,
	      "a killing hit gives no wound");
	state->current_battle.reset();
}

// Natural armour wears by D' x 3 / N a hit (damage-spec step 4)
void checkNaturalArmour()
{
	auto state = startBattle();
	auto anthropod = unitOfType(*state, "AGENTTYPE_ANTHROPOD");
	heal(*anthropod, 300);
	const int n = anthropod->agent->getNaturalArmor(*state, BodyPart::Body);
	check(n > 0, format("the anthropod has natural armour on the body ({0})", n));
	const int wear = std::min(n, 20 * 3 / n);
	int got =
	    hit(*state, *anthropod, 20, "DAMAGETYPE_LASER_BEAM", BodyPart::Body, DamageSource::Hazard);
	check(got == 20 - n, format("the first hit is checked against N = {0} ({1})", n, got));
	check(anthropod->naturalArmorLoss[BodyPart::Body] == wear,
	      format("natural armour loses 20 x 3 / N = {0} ({1})", wear,
	             anthropod->naturalArmorLoss[BodyPart::Body]));
	got =
	    hit(*state, *anthropod, 20, "DAMAGETYPE_LASER_BEAM", BodyPart::Body, DamageSource::Hazard);
	check(got == 20 - (n - wear), format("the next hit meets the worn armour ({0})", got));

	// The soldier's natural armour (0, body kind 0) does not wear
	auto soldier = soldierOf(*state);
	stripArmour(*state, *soldier);
	heal(*soldier, 300);
	hit(*state, *soldier, 20, "DAMAGETYPE_LASER_BEAM", BodyPart::Body, DamageSource::Hazard);
	check(soldier->naturalArmorLoss[BodyPart::Body] == 0, "body kind 0 keeps natural armour");
	state->current_battle.reset();
}

// What gets through worn armour is scaled by the unit's own modifier (damage-spec step 3)
void checkOwnModifier()
{
	auto state = startBattle();
	auto soldier = soldierOf(*state);
	stripArmour(*state, *soldier);
	heal(*soldier, 300);
	auto armour = soldier->agent->addEquipmentByType(
	    *state, {state.get(), "AEQUIPMENTTYPE_MEGAPOL_BODY_ARMOR"}, EquipmentSlotType::ArmorBody,
	    false);
	check(armour != nullptr, "the soldier wears body armour");
	if (!armour)
	{
		return;
	}
	const StateRef<DamageType> toxin = {state.get(), "DAMAGETYPE_TOXIN_A"};
	const int a = armour->armor;
	const int through = toxin->dealDamage(200, armour->type->damage_modifier);
	const int want =
	    toxin->dealDamage(through - a, soldier->agent->type->damage_modifier); // 25% for humans
	check(want < through - a, "humans take a quarter of toxin");
	const int got =
	    hit(*state, *soldier, 200, "DAMAGETYPE_TOXIN_A", BodyPart::Body, DamageSource::Hazard);
	check(got == want, format("toxin through armour: ({0} - {1}) x own modifier = {2} ({3})",
	                          through, a, want, got));
	state->current_battle.reset();
}

// battle-rules-spec 8: a fall hits the body with the damage as it is
void checkFall()
{
	auto state = startBattle();
	auto soldier = soldierOf(*state);
	stripArmour(*state, *soldier);
	for (int i = 0; i < 5; i++)
	{
		heal(*soldier, 90);
		soldier->applyFallDamage(*state, 40);
		check(soldier->agent->modified_stats.health == 50,
		      format("a fall of 40 takes 40 from the body ({0} left)",
		             soldier->agent->modified_stats.health));
	}
	state->current_battle.reset();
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

	checkCap();
	checkWounds();
	checkNaturalArmour();
	checkOwnModifier();
	checkFall();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_limb_cap passed");
	return EXIT_SUCCESS;
}
