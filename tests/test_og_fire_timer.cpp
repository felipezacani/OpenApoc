// The hands' fire timers, "no shot" and the automatic target, as in the original
// (doc/aim-and-cap-spec.md A and C)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/ai/unitaibehavior.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/research.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tilemap.h"
#include <functional>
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
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 1}};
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

bool open(GameState &state, Vec3<int> p)
{
	auto &b = *state.current_battle;
	if (p.x < 0 || p.y < 0 || p.x >= b.size.x || p.y >= b.size.y)
	{
		return false;
	}
	auto tile = b.map->getTile(p);
	return tile->getCanStand() && !tile->getUnitIfPresent(true, true);
}

// An M4000 with a full clip in the right hand and nothing in the left
sp<AEquipment> arm(GameState &state, BattleUnit &u)
{
	auto equipment = u.agent->equipment;
	for (auto &e : equipment)
	{
		if (e->equippedSlotType == EquipmentSlotType::LeftHand ||
		    e->equippedSlotType == EquipmentSlotType::RightHand)
		{
			u.agent->removeEquipment(state, e);
		}
	}
	auto gun =
	    u.agent->addEquipmentByType(state, {&state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN"},
	                                EquipmentSlotType::RightHand, false);
	auto clip = mksp<AEquipment>();
	clip->type = {&state, "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP"};
	clip->ammo = clip->type->max_ammo;
	gun->loadAmmo(state, clip);
	u.updateDisplayedItem(state);
	return gun;
}

struct Rig
{
	sp<GameState> state;
	sp<BattleUnit> soldier;
	sp<BattleUnit> alien;
	sp<AEquipment> gun;
	// F of the M4000 clip in OpenApoc ticks
	unsigned int f = 0;
};

// A soldier and the alien three tiles apart in line of fire, both seen by the other side
Rig makeRig()
{
	Rig r;
	r.state = startBattle();
	auto &state = *r.state;
	auto &battle = *state.current_battle;
	for (auto &e : battle.units)
	{
		if (e.second->owner == state.getAliens() && !e.second->isDead())
		{
			r.alien = e.second;
		}
	}
	for (auto &e : battle.units)
	{
		auto &s = *e.second;
		if (s.owner != state.getPlayer() || s.isDead() || r.soldier || !r.alien)
		{
			continue;
		}
		const Vec3<int> p = s.position;
		for (int dir : {1, -1, 2, -2})
		{
			const Vec3<int> a = abs(dir) == 1 ? Vec3<int>{p.x + 3 * dir, p.y, p.z}
			                                  : Vec3<int>{p.x, p.y + 3 * dir / 2, p.z};
			if (r.soldier || !open(state, a))
			{
				continue;
			}
			r.alien->setPosition(state, Vec3<float>(a) + Vec3<float>{0.5f, 0.5f, 0.0f});
			if (s.hasLineToUnit(r.alien, false) && s.hasLineToUnit(r.alien, true))
			{
				r.soldier = e.second;
			}
		}
	}
	if (!r.soldier)
	{
		LogError("No soldier with a free tile in line of fire");
		exit(EXIT_FAILURE);
	}
	if (!r.alien->hasLineToUnit(r.soldier, false))
	{
		LogError("The alien has no line of fire back");
		exit(EXIT_FAILURE);
	}
	r.gun = arm(state, *r.soldier);
	r.f = r.gun->getPayloadType()->fire_delay;
	for (auto &u : {r.soldier, r.alien})
	{
		u->moraleState = MoraleState::Normal;
		u->agent->modified_stats.morale = 100;
		u->fire_permission_mode = BattleUnit::FirePermissionMode::AtWill;
		u->fire_aiming_mode = WeaponAimingMode::Snap;
		u->agent->modified_stats.time_units = u->agent->current_stats.time_units;
	}
	// The soldier acts on orders only here
	r.soldier->aiList.aiList.clear();
	return r;
}

// Both see each other (the vision update would go by facing)
void see(Rig &r)
{
	auto &state = *r.state;
	auto &battle = *state.current_battle;
	battle.visibleEnemies[r.soldier->owner].insert({&state, r.alien->id});
	battle.visibleUnits[r.soldier->owner].insert({&state, r.alien->id});
	battle.visibleEnemies[r.alien->owner].insert({&state, r.soldier->id});
	battle.visibleUnits[r.alien->owner].insert({&state, r.soldier->id});
	r.soldier->visibleEnemies.insert({&state, r.alien->id});
	r.soldier->visibleUnits.insert({&state, r.alien->id});
	r.alien->visibleEnemies.insert({&state, r.soldier->id});
	r.alien->visibleUnits.insert({&state, r.soldier->id});
}

void reset(Rig &r)
{
	auto &u = *r.soldier;
	u.stopAttacking();
	u.missions.clear();
	u.fireTicksRight = 0;
	u.fireTicksLeft = 0;
	u.autoTarget.clear();
	u.firing_animation_ticks_remaining = 0;
	u.residual_aiming_ticks_remaining = 0;
	u.setHandState(HandState::AtEase);
	u.fire_permission_mode = BattleUnit::FirePermissionMode::AtWill;
	u.fire_aiming_mode = WeaponAimingMode::Snap;
	u.agent->modified_stats.time_units = u.agent->current_stats.time_units;
	r.gun->ammo = r.gun->getPayloadType()->max_ammo;
	r.state->current_battle->mode = Battle::Mode::RealTime;
	see(r);
}

// Run the unit tick by tick and give the ticks at which its gun fired
std::vector<int> run(Rig &r, BattleUnit &u, AEquipment &gun, int ticks,
                     const std::function<void(int)> &each = nullptr)
{
	std::vector<int> shots;
	for (int t = 1; t <= ticks; t++)
	{
		if (each)
		{
			each(t);
		}
		see(r);
		const int before = gun.ammo;
		u.agent->modified_stats.time_units = u.agent->current_stats.time_units;
		u.update(*r.state, 1);
		if (gun.ammo != before)
		{
			shots.push_back(t);
		}
	}
	return shots;
}

// A.1.6: an attack order with the weapon down primes the hand to the interval less 6 units
void checkPriming(Rig &r)
{
	auto &u = *r.soldier;
	const StateRef<BattleUnit> target = {r.state.get(), r.alien->id};
	const std::map<WeaponAimingMode, unsigned int> want = {
	    {WeaponAimingMode::Snap, r.f - 24},
	    {WeaponAimingMode::Auto, r.f / 2 > 24 ? r.f / 2 - 24 : 0},
	    {WeaponAimingMode::Aimed, 2 * r.f - 24}};
	for (auto &m : want)
	{
		reset(r);
		u.fire_aiming_mode = m.first;
		u.fireTicksRight = 500;
		check(u.orderAttack(*r.state, target), "the order is taken");
		check(u.fireTicksRight == m.second,
		      format("mode {0}: an order primes the hand to {1} ticks ({2})", (int)m.first,
		             m.second, u.fireTicksRight));
	}
	// With the weapon up the order leaves the timer alone
	reset(r);
	u.setHandState(HandState::Aiming);
	u.fireTicksRight = 5;
	u.orderAttack(*r.state, target);
	check(u.fireTicksRight == 5, "an order with the weapon up does not prime");
	// A second order while one is pending does not prime again
	reset(r);
	u.orderAttack(*r.state, target);
	u.fireTicksRight = 7;
	u.orderAttack(*r.state, target);
	check(u.fireTicksRight == 7, "a pending order is not primed again");
}

// A.1.2, A.1.4: the timer runs down all the time; a shot sets it from the mode of that shot and
// a mode change does not touch it
void checkModeChange(Rig &r)
{
	auto &u = *r.soldier;
	reset(r);
	u.fire_aiming_mode = WeaponAimingMode::Aimed;
	u.orderAttack(*r.state, {r.state.get(), r.alien->id});
	auto shots = run(r, u, *r.gun, 600);
	check(shots.size() >= 2, format("the soldier fires aimed shots ({0})", shots.size()));
	if (shots.size() >= 2)
	{
		const int gap = shots[1] - shots[0];
		check(gap >= (int)(2 * r.f) && gap <= (int)(2 * r.f) + 4,
		      format("aimed shots come every 2F = {0} ticks ({1})", 2 * r.f, gap));
	}

	// Switch to auto half way through an aimed interval: the next shot still waits the aimed
	// interval (OpenApoc restarted the delay at F / 2 from the change)
	reset(r);
	u.fire_aiming_mode = WeaponAimingMode::Aimed;
	u.orderAttack(*r.state, {r.state.get(), r.alien->id});
	int first = -1;
	shots = run(r, u, *r.gun, 600,
	            [&](int t)
	            {
		            if (first < 0 && r.gun->ammo != r.gun->getPayloadType()->max_ammo)
		            {
			            first = t - 1;
		            }
		            if (first >= 0 && t == first + (int)r.f)
		            {
			            u.fire_aiming_mode = WeaponAimingMode::Auto;
		            }
	            });
	check(shots.size() >= 3, format("the soldier keeps firing ({0})", shots.size()));
	if (shots.size() >= 3)
	{
		const int gap = shots[1] - shots[0];
		check(gap >= (int)(2 * r.f) && gap <= (int)(2 * r.f) + 4,
		      format("a mode change does not restart the timer: {0} ticks, the aimed {1}", gap,
		             2 * r.f));
		const int next = shots[2] - shots[1];
		check(next >= (int)(r.f / 2) && next <= (int)(r.f / 2) + 4,
		      format("the shot after the change sets the auto interval F / 2 = {0} ({1})", r.f / 2,
		             next));
	}

	// Stopping does not reset the timer: it goes on running down
	reset(r);
	u.orderAttack(*r.state, {r.state.get(), r.alien->id});
	shots = run(r, u, *r.gun, 300);
	check(!shots.empty(), "the soldier fires snap shots");
	u.stopAttacking();
	const unsigned int left = u.fireTicksRight;
	run(r, u, *r.gun, 3);
	check(
	    left > 3 && u.fireTicksRight == left - 3,
	    format("after the attack stops the timer runs on ({0} then {1})", left, u.fireTicksRight));
}

// A.1.7: a new automatic target delays each hand holding a weapon
void checkNewTarget(Rig &r)
{
	auto &u = *r.soldier;
	const int reactions = u.agent->modified_stats.reactions;
	const unsigned int d = (100 - reactions) / 3;
	const std::map<WeaponAimingMode, unsigned int> want = {{WeaponAimingMode::Snap, d * 4},
	                                                       {WeaponAimingMode::Auto, d / 2 * 4},
	                                                       {WeaponAimingMode::Aimed, d * 2 * 4}};
	for (auto &m : want)
	{
		reset(r);
		u.fire_aiming_mode = m.first;
		u.fireTicksRight = 1;
		u.setAutoTarget(*r.state, r.alien);
		check(u.fireTicksRight == std::max(1u, m.second),
		      format("mode {0}: a new target sets the timer to {1} ({2})", (int)m.first, m.second,
		             u.fireTicksRight));
		u.fireTicksRight = 1;
		u.setAutoTarget(*r.state, r.alien);
		check(u.fireTicksRight == 1, "the same target again does not delay");
	}
	reset(r);
	u.fireTicksRight = 1000;
	u.setAutoTarget(*r.state, r.alien);
	check(u.fireTicksRight == 1000, "a new target never shortens the timer");
	reset(r);
	u.setAutoTarget(*r.state, r.alien);
	u.setAutoTarget(*r.state, nullptr);
	check(!u.autoTarget, "no target clears the automatic target");
	// A grenade in the other hand is delayed too, and each hand counts for reactions
	reset(r);
	auto grenade =
	    u.agent->addEquipmentByType(*r.state, {r.state.get(), "AEQUIPMENTTYPE_MEGAPOL_AP_GRENADE"},
	                                EquipmentSlotType::LeftHand, false);
	check((bool)grenade, "a grenade in the left hand");
	if (grenade)
	{
		const int before = u.experience.reactionHits;
		u.setAutoTarget(*r.state, r.alien);
		check(u.fireTicksLeft == d * 4 && u.fireTicksRight == d * 4,
		      format("a new target delays the grenade's hand too ({0}, {1})", u.fireTicksLeft,
		             u.fireTicksRight));
		check(u.experience.reactionHits == before + 2,
		      format("a gun and a grenade count two for reactions ({0})",
		             u.experience.reactionHits - before));
		u.agent->removeEquipment(*r.state, grenade);
	}
}

// A.3: "no shot" stops firing at once; the unit keeps its target and weapon up; an order still
// fires once, as a snap shot
void checkNoShot(Rig &r)
{
	auto &u = *r.soldier;
	reset(r);
	u.fire_aiming_mode = WeaponAimingMode::Aimed;
	u.orderAttack(*r.state, {r.state.get(), r.alien->id});
	auto shots = run(r, u, *r.gun, 400);
	check(shots.size() >= 2, "the soldier fires before no shot");
	u.setFirePermissionMode(BattleUnit::FirePermissionMode::CeaseFire);
	shots = run(r, u, *r.gun, 400);
	check(shots.empty(),
	      format("no shot stops a running attack at once ({0} shots)", shots.size()));
	check(u.isAttacking() && u.targetUnit && u.targetUnit->id == r.alien->id,
	      "the unit keeps its target");
	check(u.target_hand_state == HandState::Aiming, "the unit keeps its weapon up");

	// An order fires once
	u.orderAttack(*r.state, {r.state.get(), r.alien->id});
	const int ammo = r.gun->ammo;
	unsigned int after = 0;
	shots = run(r, u, *r.gun, 400,
	            [&](int)
	            {
		            // Read at the start of the tick after the shot
		            if (after == 0 && r.gun->ammo != ammo)
		            {
			            after = u.fireTicksRight;
		            }
	            });
	check(shots.size() == 1, format("an order in no shot fires once ({0})", shots.size()));
	check(after == r.f, format("that shot is timed as a snap shot ({0}, F {1})", after, r.f));
	check(u.getFireMode() == WeaponAimingMode::Snap, "no shot fires and pays as snap");
}

// A.1.3 turn-based: the side whose turn it is waits for its timers; a reaction does not
void checkTurnBased(Rig &r)
{
	auto &u = *r.soldier;
	auto &battle = *r.state->current_battle;
	reset(r);
	battle.mode = Battle::Mode::TurnBased;
	battle.currentActiveOrganisation = u.owner;
	u.fireTicksRight = 1000;
	u.orderAttack(*r.state, {r.state.get(), r.alien->id});
	auto shots = run(r, u, *r.gun, 200);
	check(shots.empty(), "in its own turn a unit waits for its timer");
	reset(r);
	battle.mode = Battle::Mode::TurnBased;
	battle.currentActiveOrganisation = r.alien->owner;
	u.fireTicksRight = 1000;
	u.startAttacking(*r.state, {r.state.get(), r.alien->id});
	shots = run(r, u, *r.gun, 200);
	check(shots.size() == 1, format("a reaction fires at once ({0})", shots.size()));
	battle.mode = Battle::Mode::RealTime;
	battle.currentActiveOrganisation = u.owner;
}

// The first mission's anthropod: an AI unit whose fire mode keeps changing still fires
void checkCyclingAI(Rig &r)
{
	reset(r);
	auto &a = *r.alien;
	auto gun = arm(*r.state, a);
	const std::vector<WeaponAimingMode> modes = {WeaponAimingMode::Aimed, WeaponAimingMode::Snap,
	                                             WeaponAimingMode::Auto};
	// Faster than any of the intervals: OpenApoc's restart never let the timer run out
	const int period = (int)(r.f / 2) - 4;
	size_t next = 0;
	auto shots = run(r, a, *gun, 1200,
	                 [&](int t)
	                 {
		                 if (t % period == 0)
		                 {
			                 a.fire_aiming_mode = modes[next++ % modes.size()];
		                 }
		                 // Keep the soldier standing for the test
		                 r.soldier->agent->modified_stats.health =
		                     r.soldier->agent->current_stats.health;
	                 });
	check(shots.size() >= 3,
	      format("an AI unit whose fire mode changes every {0} ticks fires ({1} shots)", period,
	             shots.size()));
}

// A weapon of the given type with a full load in the right hand and nothing in the left
sp<AEquipment> armWith(GameState &state, BattleUnit &u, const UString &weapon, const UString &ammo)
{
	auto equipment = u.agent->equipment;
	for (auto &e : equipment)
	{
		if (e->equippedSlotType == EquipmentSlotType::LeftHand ||
		    e->equippedSlotType == EquipmentSlotType::RightHand)
		{
			u.agent->removeEquipment(state, e);
		}
	}
	auto gun =
	    u.agent->addEquipmentByType(state, {&state, weapon}, EquipmentSlotType::RightHand, false);
	auto clip = mksp<AEquipment>();
	clip->type = {&state, ammo};
	clip->ammo = clip->type->max_ammo;
	gun->loadAmmo(state, clip);
	return gun;
}

// C: a Brainsucker Launcher takes only units a brainsucker can take, and only in the aliens' hands
void checkLauncher(Rig &r)
{
	reset(r);
	auto &state = *r.state;
	auto launcher = armWith(state, *r.alien, "AEQUIPMENTTYPE_BRAINSUCKER_LAUNCHER",
	                        "AEQUIPMENTTYPE_BRAINSUCKER_POD");
	check(launcher->canFire(state), "the alien can fire the launcher");
	r.alien->autoTarget.clear();
	check(UnitAIBehavior::chooseTarget(state, *r.alien) == r.soldier,
	      "an alien with a launcher takes a human");
	auto type = r.soldier->agent->type;
	const bool immune = type->immuneToBrainsuckers;
	type->immuneToBrainsuckers = true;
	check(!UnitAIBehavior::chooseTarget(state, *r.alien),
	      "an alien with a launcher skips a unit immune to brainsuckers");
	type->immuneToBrainsuckers = immune;

	for (auto &topic : launcher->type->research_dependency.topics)
	{
		state.research.topics[topic.id]->forceComplete();
	}
	auto pod = state.agent_equipment["AEQUIPMENTTYPE_BRAINSUCKER_POD"];
	for (auto &topic : pod->research_dependency.topics)
	{
		state.research.topics[topic.id]->forceComplete();
	}
	auto own = armWith(state, *r.soldier, "AEQUIPMENTTYPE_BRAINSUCKER_LAUNCHER",
	                   "AEQUIPMENTTYPE_BRAINSUCKER_POD");
	check(own->canFire(state), "the soldier can fire the researched launcher");
	r.soldier->autoTarget.clear();
	check(!UnitAIBehavior::chooseTarget(state, *r.soldier),
	      "a launcher in the player's hands takes no automatic target");
	r.gun = arm(state, *r.soldier);
	arm(state, *r.alien);
}

// C: a unit holding cover keeps its automatic target while its side sees it within 25
void checkKeepTarget(Rig &r)
{
	reset(r);
	auto &u = *r.soldier;
	u.autoTarget = {r.state.get(), r.alien->id};
	// Out of the unit's line of sight but seen by its side
	auto saved = r.alien->position;
	bool hidden = false;
	const Vec3<int> p = u.position;
	for (int dx = -12; dx <= 12 && !hidden; dx++)
	{
		for (int dy = -12; dy <= 12 && !hidden; dy++)
		{
			const Vec3<int> q = {p.x + dx, p.y + dy, p.z};
			if (!open(*r.state, q) || UnitAIBehavior::tileDistance(p, q) >= 25)
			{
				continue;
			}
			r.alien->setPosition(*r.state, Vec3<float>(q) + Vec3<float>{0.5f, 0.5f, 0.0f});
			hidden = !u.hasLineToUnit(r.alien, true);
		}
	}
	check(hidden, "the alien is placed out of the soldier's line of sight");
	see(r);
	if (hidden)
	{
		check(!UnitAIBehavior::chooseTarget(*r.state, u),
		      "out of cover the automatic target out of sight is dropped");
		u.coverTarget = u.position;
		u.coverTimer = 2;
		check(UnitAIBehavior::chooseTarget(*r.state, u) == r.alien,
		      "holding cover, the automatic target seen by the side within 25 is kept");
		u.autoTarget.clear();
		check(!UnitAIBehavior::chooseTarget(*r.state, u), "without one there is no target");
		u.coverTimer = 0;
		u.coverTarget = {-1, -1, -1};
	}
	r.alien->setPosition(*r.state, saved);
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

	// No projectile moves without a battle update, so nobody is hit
	auto r = makeRig();
	checkPriming(r);
	checkModeChange(r);
	checkNewTarget(r);
	checkNoShot(r);
	checkTurnBased(r);
	checkCyclingAI(r);
	checkLauncher(r);
	checkKeepTarget(r);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_fire_timer passed");
	return EXIT_SUCCESS;
}
