// Combat experience, as in the original (doc/combat-experience-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/ai/unitaibehavior.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battleunit.h"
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

sp<BattleUnit> unitOf(GameState &state, StateRef<Organisation> owner, int index)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == owner && !u.second->isDead() && index-- == 0)
		{
			return u.second;
		}
	}
	LogError("No unit of {0}", owner.id);
	exit(EXIT_FAILURE);
}

// Empties both hands and puts the given items in them (empty id: nothing)
void arm(GameState &state, BattleUnit &u, const UString &right, const UString &left)
{
	for (auto slot : {EquipmentSlotType::RightHand, EquipmentSlotType::LeftHand})
	{
		while (auto item = u.agent->getFirstItemInSlot(slot))
		{
			u.agent->removeEquipment(state, item);
		}
	}
	if (!right.empty())
	{
		u.agent->addEquipmentByType(state, {&state, right}, EquipmentSlotType::RightHand, false);
	}
	if (!left.empty())
	{
		u.agent->addEquipmentByType(state, {&state, left}, EquipmentSlotType::LeftHand, false);
	}
}

// End of battle gains (0xB2510)
void checkGains()
{
	auto state = startBattle();
	auto soldier = unitOf(*state, state->getPlayer(), 0);
	auto &stats = soldier->agent->current_stats;
	auto reset = [&]()
	{
		soldier->experience = BattleUnitExperience();
		stats.accuracy = 60;
		stats.reactions = 50;
		stats.speed = 60;
		stats.stamina = 1000;
		stats.health = 50;
		stats.bravery = 50;
		soldier->agent->modified_stats = stats;
	};

	// Accuracy: the counter is capped at 40 when the gains are made, not when it grows
	reset();
	soldier->experience.accuracyHits = 48;
	soldier->processExperience(*state);
	check(stats.accuracy == 64, format("accuracy 60 with 48 points gains ceil(36 x 10 / 100) = 4, "
	                                   "got {0}",
	                                   stats.accuracy));
	reset();
	stats.accuracy = 98;
	soldier->processExperience(*state);
	check(stats.accuracy == 96, "accuracy above 96 comes back to 96");

	// Bravery: gains 10 when kill score / (bravery / 10) is over 5
	reset();
	soldier->experience.killScore = 29;
	soldier->processExperience(*state);
	check(stats.bravery == 50,
	      format("bravery 50 with kill score 29 does not gain, got {0}", stats.bravery));
	check(stats.health == 51, "kill score 29 gives 1 health");
	reset();
	soldier->experience.killScore = 30;
	soldier->processExperience(*state);
	check(stats.bravery == 60, "bravery 50 with kill score 30 gains 10");
	check(stats.health == 52 && soldier->agent->modified_stats.health == 52,
	      "kill score 30 gives 2 health and maximum health");
	reset();
	stats.bravery = 0;
	soldier->experience.killScore = 100;
	soldier->processExperience(*state);
	check(stats.bravery == 0, "bravery 0 never gains");

	// Stamina and speed: g = experience / maximum stamina on the original's scale (/ 10)
	reset();
	soldier->experience.staminaSpent = 5000;
	soldier->processExperience(*state);
	check(stats.stamina == 1050,
	      format("500 points at maximum 100 give 5 stamina, got {0}", stats.stamina));
	check(stats.speed == 62, format("and min(5 / 2, 5) = 2 speed, got {0}", stats.speed));
	reset();
	stats.stamina = 1010;
	soldier->agent->modified_stats = stats;
	soldier->experience.staminaSpent = 1000;
	soldier->processExperience(*state);
	check(stats.stamina == 1010, "100 points at maximum 101 give nothing");

	// Reactions: min(counter / reactions, 5)
	reset();
	soldier->experience.reactionHits = 120;
	soldier->processExperience(*state);
	check(stats.reactions == 52, "reaction counter 120 at reactions 50 gives 2");

	// Only the player's units train
	reset();
	auto owner = soldier->owner;
	soldier->owner = state->getAliens();
	soldier->experience.accuracyHits = 40;
	soldier->processExperience(*state);
	check(stats.accuracy == 60, "a unit not on the player's side does not train");
	soldier->owner = owner;
}

// Accuracy experience per hit (0x5D90E)
void checkAccrual()
{
	auto state = startBattle();
	auto soldier = unitOf(*state, state->getPlayer(), 0);
	auto alien = unitOf(*state, state->getAliens(), 0);
	auto other = unitOf(*state, state->getAliens(), 1);
	StateRef<DamageType> damageType = {state.get(), "DAMAGETYPE_STUN"};
	auto hit = [&](sp<BattleUnit> target, sp<BattleUnit> trackedUnit, Projectile::Type type,
	               Vec3<float> velocity, float age)
	{
		soldier->experience.accuracyHits = 0;
		auto p = mksp<Projectile>();
		p->type = type;
		p->firerUnit = {state.get(), soldier->id};
		if (trackedUnit)
		{
			p->trackedUnit = {state.get(), trackedUnit->id};
		}
		p->velocity = velocity;
		p->age = age;
		p->damage = 0;
		p->damageType = damageType;
		Collision c;
		c.obj = std::static_pointer_cast<TileObject>(target->tileObject);
		c.projectile = p;
		c.position = target->position + Vec3<float>{0.0f, 0.0f, 0.5f};
		target->handleCollision(*state, c);
		return soldier->experience.accuracyHits;
	};
	// 12 tiles along x is 288 voxels, 576 steps: 576 / 24 / 8 = 3
	check(hit(alien, alien, Projectile::Type::Beam, {1.0f, 0.0f, 0.0f}, 576.0f) == 3,
	      "a hit after 12 tiles gives 3");
	check(hit(alien, alien, Projectile::Type::Beam, {1.0f, 0.0f, 0.0f}, 96.0f) == 1,
	      "a hit after 2 tiles gives 1");
	// 12 tiles diagonally: 288 x 3 = 864 steps, 4
	check(hit(alien, alien, Projectile::Type::Beam, {1.0f, 1.0f, 0.0f}, 864.0f) == 4,
	      "a diagonal hit after 12 tiles gives 4");
	check(hit(alien, alien, Projectile::Type::Missile, {1.0f, 0.0f, 0.0f}, 576.0f) == 1,
	      "a guided projectile gives a quarter, at least 1");
	check(hit(alien, alien, Projectile::Type::Missile, {1.0f, 0.0f, 0.0f}, 1920.0f) == 2,
	      "a guided projectile after 40 tiles gives 10 / 4 = 2");
	check(hit(other, alien, Projectile::Type::Beam, {1.0f, 0.0f, 0.0f}, 576.0f) == 0,
	      "a hit on another unit than the one fired at gives nothing");
	check(hit(alien, nullptr, Projectile::Type::Beam, {1.0f, 0.0f, 0.0f}, 576.0f) == 0,
	      "a shot at a tile gives nothing");
}

// Reaction experience: one per weapon hand for each new target choice (0x68151, 0x681FC)
void checkFlightAge()
{
	// A battle projectile ages by the original's step costs, which its range is compared with: 2 a
	// voxel along an axis, 1 more for the other horizontal axis, 3 more for height, a level being
	// 40 height units (20 OpenApoc voxels)
	auto state = startBattle();
	const auto size = state->current_battle->map->size;
	auto fly = [&](Vec3<float> velocity)
	{
		const Vec3<float> from = {size.x / 2.0f + 0.5f, size.y / 2.0f + 0.5f, size.z - 0.5f};
		auto p =
		    mksp<Projectile>(Projectile::Type::Beam, StateRef<BattleUnit>{}, StateRef<BattleUnit>{},
		                     Vec3<float>{0.0f, 0.0f, 0.0f}, from, velocity, 0, 1000.0f, 0, 0, 0, 0,
		                     std::list<sp<Image>>{}, nullptr, StateRef<DoodadType>{},
		                     StateRef<DamageType>{state.get(), "DAMAGETYPE_STUN"});
		state->current_battle->map->addObjectToMap(p);
		state->current_battle->projectiles.insert(p);
		p->update(*state, TICK_SCALE / 4);
		return p->age;
	};
	auto near = [](float a, float b) { return std::abs(a - b) < 0.01f; };
	// A quarter of the velocity's length each: 6 voxels along x is 12
	float age = fly({24.0f, 0.0f, 0.0f});
	check(near(age, 12.0f), format("6 voxels along x age {0}, expected 12", age));
	// 6 along x and 6 along y: 12 + 6 = 18
	age = fly({24.0f, 24.0f, 0.0f});
	check(near(age, 18.0f), format("6 voxels diagonally age {0}, expected 18", age));
	// 6 along x and 2.5 down (5 height units): 12 + 15 = 27
	age = fly({24.0f, 0.0f, -10.0f});
	check(near(age, 27.0f), format("6 along x and 2.5 down age {0}, expected 27", age));
}

void checkReactionCounter()
{
	auto state = startBattle();
	auto soldier = unitOf(*state, state->getPlayer(), 0);
	auto alien = unitOf(*state, state->getAliens(), 0);
	auto other = unitOf(*state, state->getAliens(), 1);
	const UString gun = "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN";
	const UString grenade = "AEQUIPMENTTYPE_MEGAPOL_AP_GRENADE";
	const UString scanner = "AEQUIPMENTTYPE_MOTION_SCANNER";

	arm(*state, *soldier, gun, "");
	soldier->experience = BattleUnitExperience();
	soldier->autoTarget.clear();
	soldier->setAutoTarget(*state, alien);
	check(soldier->experience.reactionHits == 1, "a new target with a gun in one hand adds 1");
	soldier->setAutoTarget(*state, alien);
	check(soldier->experience.reactionHits == 1, "the same target again adds nothing");
	arm(*state, *soldier, gun, grenade);
	soldier->setAutoTarget(*state, other);
	check(soldier->experience.reactionHits == 3, "a gun and a grenade add 2");
	soldier->setAutoTarget(*state, nullptr);
	check(soldier->experience.reactionHits == 3, "no target adds nothing");
	soldier->setAutoTarget(*state, other);
	check(soldier->experience.reactionHits == 5, "a target after none is new again");
	arm(*state, *soldier, scanner, "");
	soldier->setAutoTarget(*state, alien);
	check(soldier->experience.reactionHits == 5, "a hand without a weapon adds nothing");

	// The engine's target choice counts: place the alien in the open in sight of a soldier
	auto &battle = *state->current_battle;
	bool placed = false;
	for (auto &e : battle.units)
	{
		auto &s = *e.second;
		if (s.owner != state->getPlayer() || s.isDead() || placed)
		{
			continue;
		}
		const Vec3<int> p = s.position;
		for (auto d :
		     {Vec3<int>{1, 0, 0}, Vec3<int>{-1, 0, 0}, Vec3<int>{0, 1, 0}, Vec3<int>{0, -1, 0}})
		{
			for (int n = 2; n <= 5 && !placed; n++)
			{
				const Vec3<int> a = p + d * n;
				if (a.x < 0 || a.y < 0 || a.x >= battle.size.x || a.y >= battle.size.y)
				{
					continue;
				}
				auto tile = battle.map->getTile(a);
				if (!tile->getCanStand() || tile->getUnitIfPresent(true, true))
				{
					continue;
				}
				alien->setPosition(*state, Vec3<float>(a) + Vec3<float>{0.5f, 0.5f, 0.0f});
				if (s.hasLineToUnit(alien, true))
				{
					soldier = e.second;
					placed = true;
				}
			}
		}
	}
	check(placed, "an alien placed in sight of a soldier");
	if (!placed)
	{
		return;
	}
	arm(*state, *soldier, gun, "");
	soldier->experience = BattleUnitExperience();
	soldier->autoTarget.clear();
	soldier->targetUnit.clear();
	soldier->focusUnit.clear();
	battle.visibleUnits[soldier->owner] = {{state.get(), alien->id}};
	auto target = soldier->getLowMoraleTarget(*state);
	check(target == alien, "the alien is the target");
	check(soldier->experience.reactionHits == 1, "the engine's choice of a new target adds 1");
	soldier->getLowMoraleTarget(*state);
	check(soldier->experience.reactionHits == 1, "choosing it again adds nothing");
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

	checkGains();
	checkAccrual();
	checkFlightAge();
	checkReactionCounter();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_combat_experience passed");
	return EXIT_SUCCESS;
}
