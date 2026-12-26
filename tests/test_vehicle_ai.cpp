// Checks the city vehicle AI against doc/vehicle-ai-spec.md.
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehicleai.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/city/vequipment.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/ufoincursion.h"
#include "game/state/rules/city/vehicleaiprofile.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_vehicle.h"
#include <iostream>
#include <limits>
#include <map>
#include <set>

using namespace OpenApoc;

namespace
{

constexpr int TYPES = VehicleAIProfile::TYPE_COUNT;

// The original's vehicle type numbers used below (spec section 1)
constexpr int PHOENIX = 16, HOVERBIKE = 17, VALKYRIE = 18, HAWK = 19, PROBE = 20, BIOTRANS = 21,
              EXPLORER = 22, RETALIATOR = 23, ANNIHILATOR = 24;

std::vector<int> allTypes(int value) { return std::vector<int>(TYPES, value); }

std::vector<int> typesOnly(const std::map<int, int> &values, int otherwise = 0)
{
	auto list = allTypes(otherwise);
	for (const auto &v : values)
	{
		list[v.first] = v.second;
	}
	return list;
}

struct ExpectedProfile
{
	bool looks;
	std::vector<int> keep;
	bool fires;
	std::vector<int> fireAt;
	bool chases;
	std::vector<int> chaseTypes;
	bool evades;
	std::vector<int> evadeTypes;
	int range;
	int mission;
	int retreat;
};

// Spec section 1, row by row
std::vector<ExpectedProfile> expectedProfiles()
{
	const auto all = allTypes(1);
	const auto none = allTypes(0);
	const auto bigCraft = typesOnly({{EXPLORER, 1}, {RETALIATOR, 1}, {ANNIHILATOR, 1}});
	return {
	    // 0 Evasive
	    {false, allTypes(20), false, none, false, none, true, all, 5, 0, 75},
	    // 1 Defensive
	    {true, allTypes(12), true, all, false, none, true, all, 8, 0, 50},
	    // 2 Standard: chase flag clear, per-type chase entries set
	    {true, allTypes(8), true, all, false, all, true, all, 15, 0, 25},
	    // 3 Aggressive
	    {true, allTypes(4), true, all, false, all, false, none, 40, 0, 15},
	    // 4 unused
	    {false, allTypes(10), true, all, false, none, true, all, 5, 0, 33},
	    // 5 UFO building attack
	    {false, typesOnly({{EXPLORER, 10}, {RETALIATOR, 12}, {ANNIHILATOR, 14}}, 8), true, all,
	     false, none, true, all, 8, 1, 30},
	    // 6 organisation fighters
	    {true, allTypes(5), true, all, true, all, true, all, 15, 0, 10},
	    // 7 UFO infiltration
	    {true,
	     typesOnly({{PHOENIX, 4},
	                {HOVERBIKE, 4},
	                {VALKYRIE, 5},
	                {HAWK, 6},
	                {PROBE, 2},
	                {BIOTRANS, 2},
	                {EXPLORER, 7},
	                {RETALIATOR, 8},
	                {ANNIHILATOR, 9}}),
	     true, all, false, none, true, bigCraft, 7, 3, 30},
	    // 8 UFO X-COM base attack
	    {false, allTypes(5), true, all, false, none, true, all, 7, 2, 20},
	    // 9 unused
	    {true, allTypes(8), true, all, false, none, true, all, 5, 4, 10},
	    // 10 UFO, wave code 10
	    {false, allTypes(10), true, all, false, none, true, all, 5, 5, 25},
	    // 11 UFO escort
	    {true, allTypes(3), true, all, true, all, true, bigCraft, 16, 0, 10},
	    // 12-14 unused
	    {true, allTypes(5), true, all, true, all, true, all, 15, 0, 10},
	    {true, allTypes(5), true, all, true, all, true, all, 15, 0, 10},
	    {true, allTypes(5), true, all, true, all, true, all, 15, 0, 10},
	};
}

bool sameFlags(const std::vector<bool> &actual, const std::vector<int> &expected)
{
	if (actual.size() != expected.size())
	{
		return false;
	}
	for (size_t i = 0; i < actual.size(); i++)
	{
		if (actual[i] != (expected[i] != 0))
		{
			return false;
		}
	}
	return true;
}

bool testProfiles(const GameState &state)
{
	const auto expected = expectedProfiles();
	if (state.vehicle_ai_profiles.size() != expected.size())
	{
		LogError("Expected {0} vehicle AI profiles, found {1}", expected.size(),
		         state.vehicle_ai_profiles.size());
		return false;
	}
	bool ok = true;
	for (size_t p = 0; p < expected.size(); p++)
	{
		const auto &a = state.vehicle_ai_profiles[p];
		const auto &e = expected[p];
		bool same = a.looksForTargets == e.looks && a.keepsDistance && a.keepDistance == e.keep &&
		            a.mayFire == e.fires && sameFlags(a.mayFireAt, e.fireAt) &&
		            a.chases == e.chases && sameFlags(a.mayChase, e.chaseTypes) &&
		            a.evades == e.evades && sameFlags(a.evadesFrom, e.evadeTypes) &&
		            a.detectionRange == e.range && a.missionType == e.mission &&
		            a.retreatPercent == e.retreat;
		if (!same)
		{
			LogError("Vehicle AI profile {0} does not match the spec", p);
			ok = false;
		}
	}
	return ok;
}

// The types' indices are the original's type order (spec section 1)
bool testTypeIndices(const GameState &state)
{
	const std::map<UString, int> expected = {
	    {"VEHICLETYPE_ALIEN_PROBE", 0},        {"VEHICLETYPE_ALIEN_MOTHERSHIP", 9},
	    {"VEHICLETYPE_POLICE_HOVERCAR", 10},   {"VEHICLETYPE_AIRTAXI", 11},
	    {"VEHICLETYPE_AIRTRANS", 14},          {"VEHICLETYPE_PHOENIX_HOVERCAR", 16},
	    {"VEHICLETYPE_HAWK_AIR_WARRIOR", 19},  {"VEHICLETYPE_EXPLORER", 22},
	    {"VEHICLETYPE_RETALIATOR", 23},        {"VEHICLETYPE_ANNIHILATOR", 24},
	    {"VEHICLETYPE_AUTOTAXI", 25},          {"VEHICLETYPE_CIVILIAN_CAR", 28},
	    {"VEHICLETYPE_BLAZER_TURBO_BIKE", 31}, {"VEHICLETYPE_GRIFFON_AFV", 32},
	};
	bool ok = true;
	std::set<int> seen;
	for (const auto &t : state.vehicle_types)
	{
		const int index = t.second->aiTypeIndex;
		if (index < 0 || index >= TYPES || !seen.insert(index).second)
		{
			LogError("Vehicle type {0} has a bad or repeated AI index {1}", t.first, index);
			ok = false;
		}
	}
	for (const auto &e : expected)
	{
		auto it = state.vehicle_types.find(e.first);
		if (it == state.vehicle_types.end() || it->second->aiTypeIndex != e.second)
		{
			LogError("Vehicle type {0} should have AI index {1}", e.first, e.second);
			ok = false;
		}
	}
	// The lookups follow the index
	const auto &explorer = *state.vehicle_types.at("VEHICLETYPE_EXPLORER");
	const auto &phoenix = *state.vehicle_types.at("VEHICLETYPE_PHOENIX_HOVERCAR");
	if (state.vehicle_ai_profiles[5].keepDistanceFrom(explorer) != 10 ||
	    state.vehicle_ai_profiles[7].keepDistanceFrom(phoenix) != 4 ||
	    !state.vehicle_ai_profiles[7].evadesType(explorer) ||
	    state.vehicle_ai_profiles[7].evadesType(phoenix))
	{
		LogError("Vehicle AI profile lookups by type are wrong");
		ok = false;
	}
	return ok;
}

// Every vehicle of a new game has a profile and the retreat threshold that goes with it (spec
// section 1)
bool testVehicleProfiles(GameState &state)
{
	bool ok = true;
	int player = 0, organisation = 0, aliens = 0;
	for (auto &pair : state.vehicles)
	{
		auto &v = *pair.second;
		int expected;
		if (v.owner == state.getPlayer())
		{
			expected = VehicleAIProfile::defaultFor(*v.type);
			player++;
		}
		else if (v.owner == state.getAliens())
		{
			expected = VehicleAIProfile::ORGANISATION_FIGHTER;
			aliens++;
		}
		else if (v.homeBuilding)
		{
			// Bought by the organisation
			expected = VehicleAIProfile::ORGANISATION_FIGHTER;
			organisation++;
		}
		else
		{
			expected = VehicleAIProfile::defaultFor(*v.type);
		}
		const int threshold =
		    state.vehicle_ai_profiles[expected].retreatPercent * v.type->health / 100;
		if (v.aiProfile != expected || v.retreatThreshold != threshold)
		{
			LogError("Vehicle {0} ({1}): profile {2} threshold {3}, expected {4} and {5}", v.name,
			         v.owner.id, v.aiProfile, v.retreatThreshold, expected, threshold);
			ok = false;
		}
	}
	if (player == 0 || organisation == 0)
	{
		LogError("The new game has {0} X-COM and {1} organisation vehicles", player, organisation);
		ok = false;
	}
	LogWarning("Profiles checked: {0} X-COM, {1} organisation, {2} alien vehicles", player,
	           organisation, aliens);

	// The attack-mode buttons set profiles 0-3
	auto &v = *state.vehicles.begin()->second;
	const std::vector<std::pair<Vehicle::AttackMode, int>> modes = {
	    {Vehicle::AttackMode::Evasive, 0},
	    {Vehicle::AttackMode::Defensive, 1},
	    {Vehicle::AttackMode::Standard, 2},
	    {Vehicle::AttackMode::Aggressive, 3}};
	for (const auto &m : modes)
	{
		v.setAttackMode(state, m.first);
		if (v.aiProfile != m.second || v.attackMode != m.first ||
		    v.retreatThreshold !=
		        state.vehicle_ai_profiles[m.second].retreatPercent * v.type->health / 100)
		{
			LogError("Attack mode {0} did not set profile {0}", m.second);
			ok = false;
		}
	}
	// A profile outside 0-3 leaves the attack mode alone
	v.setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	if (v.aiProfile != 6 || v.attackMode != Vehicle::AttackMode::Aggressive)
	{
		LogError("Profile 6 changed the attack mode");
		ok = false;
	}
	return ok;
}

// Decisions come every 18 original ticks whatever the update step, staggered (spec section 3);
// the "fired at" memory lasts 35 original ticks
bool testDecisionCycle(GameState &state)
{
	bool ok = true;
	std::set<uint64_t> firstDecision;
	int checked = 0;
	for (auto &pair : state.vehicles)
	{
		if (checked++ == 40)
		{
			break;
		}
		const auto &v = *pair.second;
		for (unsigned step : {1u, 4u, 16u, 72u})
		{
			GameTime time = state.gameTime;
			int decisions = 0;
			uint64_t first = 0;
			for (unsigned t = 0; t < VehicleAI::DECISION_INTERVAL * 10; t += step)
			{
				if (VehicleAI::decisionDue(state, v, step))
				{
					if (decisions++ == 0)
					{
						first = state.gameTime.getTicks();
					}
				}
				state.gameTime.addTicks(step);
			}
			state.gameTime = time;
			if (decisions != 10)
			{
				LogError("{0} decided {1} times in 10 intervals at step {2}", v.name, decisions,
				         step);
				ok = false;
			}
			if (step == 1)
			{
				firstDecision.insert(first % VehicleAI::DECISION_INTERVAL);
			}
		}
	}
	if (firstDecision.size() < 8)
	{
		LogError("Decisions are not staggered: {0} different slots", firstDecision.size());
		ok = false;
	}

	auto it = state.vehicles.begin();
	auto &target = *it->second;
	auto &attacker = *(++it)->second;
	VehicleAI::recordShot(state, target, attacker);
	const int typeIndex = attacker.type->aiTypeIndex;
	if (target.lastAttacker != StateRef<Vehicle>(&state, it->first) ||
	    !VehicleAI::firedAtByType(target, typeIndex))
	{
		LogError("A shot was not remembered");
		ok = false;
	}
	VehicleAI::updateMemory(target, fromOriginalTicks(34));
	ok &= VehicleAI::firedAtByType(target, typeIndex);
	VehicleAI::updateMemory(target, fromOriginalTicks(1));
	if (VehicleAI::firedAtByType(target, typeIndex))
	{
		LogError("The fired-at memory outlasted 35 original ticks");
		ok = false;
	}
	VehicleAI::forget(state, it->first);
	if (target.lastAttacker)
	{
		LogError("A removed vehicle is still remembered as attacker");
		ok = false;
	}
	return ok;
}

// Nothing out in the city but what a test places
void clearCity(GameState &state)
{
	for (auto &v : state.vehicles)
	{
		if (v.second->tileObject && !v.second->isDead())
		{
			v.second->die(state, true);
		}
	}
	state.cleanUpDeathNote();
}

bool expectTarget(GameState &state, Vehicle &v, const sp<Vehicle> &expected, const UString &what)
{
	VehicleAI::chooseTarget(state, v);
	const bool ok = expected ? v.aiTarget == expected : !v.aiTarget;
	if (!ok)
	{
		LogError("Target choice, {0}: got {1}, expected {2}", what,
		         v.aiTarget ? v.aiTarget->name : UString("none"),
		         expected ? expected->name : UString("none"));
	}
	return ok;
}

// Target choice (spec section 4)
bool testTargetChoice(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	state.current_city = {&state, "CITYMAP_HUMAN"};
	clearCity(state);
	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	player->current_relations[aliens] = -100;
	aliens->current_relations[player] = -100;

	const float z = 8.5f;
	auto at = [z](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, z}; };
	auto place = [&](const UString &type, StateRef<Organisation> owner, Vec3<float> pos)
	{ return city->placeVehicle(state, {&state, type}, owner, pos, 0.0f); };
	auto xcom = place("VEHICLETYPE_HAWK_AIR_WARRIOR", player, at(60, 60));
	auto near = place("VEHICLETYPE_ALIEN_PROBE", aliens, at(65, 60));
	auto far = place("VEHICLETYPE_ALIEN_PROBE", aliens, at(70, 60));
	bool ok = true;

	// Standard looks 15 tiles: the nearer one, unless the farther one is targeting us (+200,
	// 6.25 tiles' worth)
	xcom->setAIProfile(state, VehicleAIProfile::STANDARD);
	ok &= expectTarget(state, *xcom, near, "nearest");
	far->aiTarget = {&state, xcom};
	ok &= expectTarget(state, *xcom, far, "targeting us");
	far->aiTarget.clear();

	// Range: tile distance <= 2 x 15, so 15 tiles straight, 10 diagonally
	near->setPosition(at(75, 60));
	far->setPosition(at(76, 60));
	ok &= expectTarget(state, *xcom, near, "15 tiles straight");
	near->setPosition(at(70, 70));
	far->setPosition(at(71, 71));
	ok &= expectTarget(state, *xcom, near, "10 tiles diagonally");
	near->setPosition(at(76, 61));
	ok &= expectTarget(state, *xcom, nullptr, "out of range");

	// Evasive does not look (range 5): only its last attacker, within range
	near->setPosition(at(64, 60));
	xcom->setAIProfile(state, VehicleAIProfile::EVASIVE);
	ok &= expectTarget(state, *xcom, nullptr, "Evasive, not fired at");
	VehicleAI::recordShot(state, *xcom, *near);
	ok &= expectTarget(state, *xcom, near, "Evasive answers its attacker");
	near->setPosition(at(66, 60));
	ok &= expectTarget(state, *xcom, nullptr, "attacker out of range");
	xcom->lastAttacker.clear();

	// Ordered vehicle: Defensive only takes it when hostile, Standard always
	StateRef<Organisation> neutralOrg = {&state, "ORG_MEGAPOL"};
	player->current_relations[neutralOrg] = 0;
	auto police = place("VEHICLETYPE_POLICE_HOVERCAR", neutralOrg, at(62, 62));
	xcom->setAIProfile(state, VehicleAIProfile::DEFENSIVE);
	xcom->setMission(state, VehicleMission::attackVehicle(state, *xcom, {&state, police}));
	ok &= expectTarget(state, *xcom, near, "Defensive ordered at a neutral");
	xcom->setAIProfile(state, VehicleAIProfile::STANDARD);
	ok &= expectTarget(state, *xcom, police, "Standard ordered at a neutral");
	xcom->clearMissions(state, true);
	police->die(state, true);

	// A Transtellar taxi carrying X-COM agents is spared while Transtellar is not hostile
	near->die(state, true);
	far->die(state, true);
	StateRef<Organisation> transtellar = {&state, "ORG_TRANSTELLAR"};
	player->current_relations[transtellar] = -100;
	transtellar->current_relations[player] = 0;
	auto taxi = place("VEHICLETYPE_AIRTAXI", transtellar, at(63, 60));
	StateRef<Agent> agent;
	for (auto &a : state.agents)
	{
		if (a.second->owner == player)
		{
			agent = {&state, a.first};
			break;
		}
	}
	taxi->currentAgents.insert(agent);
	ok &= expectTarget(state, *xcom, nullptr, "taxi with X-COM agents");
	taxi->currentAgents.clear();
	ok &= expectTarget(state, *xcom, taxi, "empty taxi");
	taxi->die(state, true);

	// A parked organisation fighter takes off when a hostile comes within its range
	StateRef<Building> base;
	for (auto &b : city->buildings)
	{
		if (b->owner == neutralOrg && !b->landingPadLocations.empty())
		{
			base = b;
			break;
		}
	}
	auto fighter =
	    city->placeVehicle(state, {&state, "VEHICLETYPE_POLICE_HOVERCAR"}, neutralOrg, base);
	fighter->setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	neutralOrg->current_relations[aliens] = -100;
	auto pad = *base->landingPadLocations.begin();
	auto ufo = place("VEHICLETYPE_ALIEN_PROBE", aliens, Vec3<float>{pad.x + 5.5f, pad.y + 0.5f, z});
	ok &= expectTarget(state, *fighter, ufo, "parked fighter");
	if (fighter->missions.empty() ||
	    fighter->missions.front().type != VehicleMission::MissionType::TakeOff)
	{
		LogError("The parked fighter did not take off");
		ok = false;
	}
	return ok;
}

// With no orders, a Standard X-COM craft fires at a UFO that comes within its detection range,
// and a UFO on the building-attack profile, which does not look, shoots back
bool testFight(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	clearCity(state);
	auto xcom = city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"}, player,
	                               Vec3<float>{40.5f, 40.5f, 8.5f}, 0.0f);
	auto ufo = city->placeVehicle(state, {&state, "VEHICLETYPE_ALIEN_PROBE"}, aliens,
	                              Vec3<float>{45.5f, 40.5f, 8.5f}, 0.0f);
	xcom->setAIProfile(state, VehicleAIProfile::STANDARD);
	ufo->setAIProfile(state, VehicleAIProfile::UFO_BUILDING_ATTACK);
	const int xcomHealth = xcom->health + xcom->shield, ufoHealth = ufo->health + ufo->shield;
	bool ufoFired = false;
	for (unsigned t = 0; t < TICKS_PER_SECOND * 10 && !ufo->isDead() && !xcom->isDead(); t++)
	{
		state.update(1);
		ufoFired |= ufo->aiTarget == xcom;
	}
	LogWarning("Fight: X-COM {0} -> {1}, UFO {2} -> {3}", xcomHealth, xcom->health + xcom->shield,
	           ufoHealth, ufo->isDead() ? 0 : ufo->health + ufo->shield);
	bool ok = true;
	if (!ufo->isDead() && ufo->health + ufo->shield >= ufoHealth)
	{
		LogError("The X-COM craft did not hit the UFO without orders");
		ok = false;
	}
	if (!ufoFired)
	{
		LogError("The UFO never targeted its attacker");
		ok = false;
	}
	return ok;
}

// The end of an attack order (spec 12): the target's last tile while another UFO flies, home when
// none is left
bool testAttackOrderEnd(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	clearCity(state);
	auto at = [](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, 8.5f}; };
	auto xcom = city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"}, player,
	                               at(30, 30), 0.0f);
	for (auto &b : city->buildings)
	{
		if (b->owner == player && !b->landingPadLocations.empty())
		{
			xcom->homeBuilding = b;
			break;
		}
	}
	xcom->setAIProfile(state, VehicleAIProfile::STANDARD);
	auto first =
	    city->placeVehicle(state, {&state, "VEHICLETYPE_ALIEN_PROBE"}, aliens, at(50, 30), 0.0f);
	auto second =
	    city->placeVehicle(state, {&state, "VEHICLETYPE_ALIEN_PROBE"}, aliens, at(70, 70), 0.0f);
	bool ok = true;
	auto front = [&xcom]()
	{ return xcom->missions.empty() ? UString("none") : xcom->missions.front().getName(); };

	// The first target goes: another UFO still flies, so the craft holds where the target was
	xcom->setMission(state, VehicleMission::attackVehicle(state, *xcom, {&state, first}));
	const auto lastGoal = xcom->missions.front().targetLocation;
	first->die(state, true);
	state.cleanUpDeathNote();
	xcom->popFinishedMissions(state);
	if (xcom->missions.empty() ||
	    xcom->missions.front().type != VehicleMission::MissionType::GotoLocation ||
	    xcom->missions.front().targetLocation != lastGoal)
	{
		LogError("Attack order end: with a UFO left, expected a location order on {0}, got {1}",
		         lastGoal, front());
		ok = false;
	}

	// The last one goes down: home
	xcom->setMission(state, VehicleMission::attackVehicle(state, *xcom, {&state, second}));
	second->health = second->type->crash_health - 1;
	second->die(state, true);
	state.cleanUpDeathNote();
	xcom->popFinishedMissions(state);
	// Going home starts with the route to a pad, in front of the building order
	bool home = false;
	for (auto &m : xcom->missions)
	{
		home = home || (m.type == VehicleMission::MissionType::GotoBuilding &&
		                m.targetBuilding == xcom->homeBuilding);
	}
	if (!home)
	{
		LogError("Attack order end: with no UFO left, expected home, got {0}", front());
		ok = false;
	}
	return ok;
}

bool expectSpeed(GameState &state, Vehicle &v, int expected, const UString &what)
{
	VehicleAI::updateSpeed(state, v);
	if (v.wantedSpeed != expected)
	{
		LogError("Speed, {0}: got {1}, expected {2}", what, v.wantedSpeed, expected);
		return false;
	}
	return true;
}

// Speed control and chasing (spec section 5)
bool testMovementGoalAndSpeed(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	const float z = 8.5f;
	auto at = [z](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, z}; };
	auto place = [&](const UString &type, StateRef<Organisation> owner, Vec3<float> pos)
	{ return city->placeVehicle(state, {&state, type}, owner, pos, 0.0f); };
	bool ok = true;

	auto xcom = place("VEHICLETYPE_HAWK_AIR_WARRIOR", player, at(30, 30));
	auto ufo = place("VEHICLETYPE_ALIEN_PROBE", aliens, at(50, 30));
	xcom->setAIProfile(state, VehicleAIProfile::STANDARD);
	const int top = static_cast<int>(xcom->getSpeed());
	ufo->wantedSpeed = 7;

	ok &= expectSpeed(state, *xcom, top * 2 / 3, "no target: 2/3 cruise");
	xcom->aiTarget = {&state, ufo};
	// Standard keeps 8 tiles: margin 2
	ok &= expectSpeed(state, *xcom, top, "beyond 1.5 x keep");
	ufo->setPosition(at(41, 30));
	ok &= expectSpeed(state, *xcom, 8, "between keep + 2 and 1.5 x keep: target's + 1");
	ufo->setPosition(at(38, 30));
	ok &= expectSpeed(state, *xcom, 7, "at the keep distance: target's");
	ufo->setPosition(at(35, 30));
	ok &= expectSpeed(state, *xcom, top, "closer than keep - 2");
	xcom->aiTarget.clear();

	// Chased by a vehicle we keep away from, with no target of our own: top speed
	StateRef<Organisation> org = {&state, "ORG_MEGAPOL"};
	auto fighter = place("VEHICLETYPE_POLICE_HOVERCAR", org, at(34, 30));
	fighter->setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	fighter->aiTarget = {&state, xcom};
	ok &= expectSpeed(state, *xcom, top, "chased");
	fighter->aiTarget.clear();

	// X-COM profiles never chase; organisation fighters do, on top of their standing order
	player->current_relations[aliens] = -100;
	org->current_relations[aliens] = -100;
	VehicleAI::decide(state, *xcom);
	for (auto &m : xcom->missions)
	{
		if (m.aiChase)
		{
			LogError("An X-COM craft chased on its own");
			ok = false;
		}
	}
	fighter->setMission(state, VehicleMission::gotoLocation(state, *fighter, {10, 10, 8}));
	VehicleAI::decide(state, *fighter);
	if (fighter->aiTarget != ufo || fighter->missions.size() != 2 ||
	    !fighter->missions.front().aiChase || fighter->missions.front().targetVehicle != ufo)
	{
		LogError("The organisation fighter did not chase the UFO above its order");
		ok = false;
	}
	// The chase ends with the target: the standing order is left
	ufo->die(state, true);
	state.cleanUpDeathNote();
	VehicleAI::decide(state, *fighter);
	fighter->popFinishedMissions(state);
	if (fighter->missions.size() != 1 ||
	    fighter->missions.front().type != VehicleMission::MissionType::GotoLocation)
	{
		LogError("The chase did not give way to the standing order");
		ok = false;
	}

	// The chase closes in: a fighter 12 tiles from a UFO gets nearer within 5 seconds
	auto ufo2 = place("VEHICLETYPE_ALIEN_PROBE", aliens, at(46, 30));
	fighter->setPosition(at(34, 30));
	fighter->clearMissions(state, true);
	const int before = VehicleAI::boxDistance(*fighter, *ufo2);
	int closest = before;
	for (unsigned t = 0; t < TICKS_PER_SECOND * 5 && !ufo2->isDead() && !fighter->isDead(); t++)
	{
		state.update(1);
		if (!ufo2->isDead() && !fighter->isDead())
		{
			closest = std::min(closest, VehicleAI::boxDistance(*fighter, *ufo2));
		}
	}
	LogWarning("Chase: {0} tiles, closest {1}", before, closest);
	if (!ufo2->isDead() && closest >= before)
	{
		LogError("The organisation fighter did not close in");
		ok = false;
	}
	return ok;
}

int steps(Vec3<int> a, Vec3<int> b)
{
	const int dx = std::abs(a.x - b.x), dy = std::abs(a.y - b.y);
	return 2 * std::max(dx, dy) + std::min(dx, dy);
}

Vec3<int> tileOf(const Vehicle &v) { return v.tileObject->getOwningTile()->position; }

// Keeping distance (spec section 6)
bool testKeepDistance(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	player->current_relations[aliens] = -100;
	const float z = 8.5f;
	auto at = [z](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, z}; };
	auto place = [&](const UString &type, StateRef<Organisation> owner, Vec3<float> pos)
	{ return city->placeVehicle(state, {&state, type}, owner, pos, 0.0f); };
	bool ok = true;

	auto xcom = place("VEHICLETYPE_HAWK_AIR_WARRIOR", player, at(30, 30));
	xcom->setAIProfile(state, VehicleAIProfile::STANDARD);
	auto ufo = place("VEHICLETYPE_ALIEN_PROBE", aliens, at(33, 30));
	// A UFO holding still is only a threat once its type has fired at us: keep this one busy
	ufo->setMission(state, VehicleMission::snooze(state, *ufo, TICKS_PER_HOUR));

	// Ordered to attack a UFO 3 tiles away: the point is farther from it
	xcom->setMission(state, VehicleMission::attackVehicle(state, *xcom, {&state, ufo}));
	Vec3<int> point;
	if (!VehicleAI::threatNear(state, *xcom) ||
	    !VehicleAI::keepDistancePoint(state, *xcom, tileOf(*ufo), point) ||
	    steps(point, tileOf(*ufo)) <= steps(tileOf(*xcom), tileOf(*ufo)))
	{
		LogError("Keep distance: did not back away from the ordered target");
		ok = false;
	}
	// On the way somewhere past an armed hostile: the point steers clear of it
	xcom->setMission(state, VehicleMission::gotoLocation(state, *xcom, {60, 30, 8}));
	ufo->setPosition(at(34, 32));
	if (!VehicleAI::keepDistancePoint(state, *xcom, {60, 30, 8}, point) ||
	    steps(point, tileOf(*ufo)) <= steps(tileOf(*xcom), tileOf(*ufo)))
	{
		LogError("Keep distance: steered towards a threat");
		ok = false;
	}
	// Nothing within the keep distance (8 tiles for Standard): no re-plan
	ufo->setPosition(at(45, 30));
	if (VehicleAI::threatNear(state, *xcom))
	{
		LogError("Keep distance: a UFO 15 tiles away counted as near");
		ok = false;
	}

	// An attack order on a UFO that outlasts the fight: the craft stops closing in short of it
	// (an attack order alone flies onto the target's tile)
	ufo->setPosition(at(50, 30));
	ufo->health = 100000;
	xcom->setMission(state, VehicleMission::attackVehicle(state, *xcom, {&state, ufo}));
	int closest = std::numeric_limits<int>::max(), last = 0;
	for (unsigned t = 0; t < TICKS_PER_SECOND * 15 && !xcom->isDead(); t++)
	{
		state.update(1);
		if (t > TICKS_PER_SECOND * 5)
		{
			last = VehicleAI::boxDistance(*xcom, *ufo);
			closest = std::min(closest, last);
		}
	}
	LogWarning("Keep distance: closest {0} tiles, last {1}", closest, last);
	if (xcom->isDead() || closest < 4)
	{
		LogError("Keep distance: the craft closed to {0} tiles of its target", closest);
		ok = false;
	}
	ufo->die(state, true);
	xcom->die(state, true);
	state.cleanUpDeathNote();
	return ok;
}

// The re-plan's gate, the damaged-alien flag and road vehicles (spec 6)
bool testKeepDistanceRules(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	player->current_relations[aliens] = -100;
	aliens->current_relations[player] = -100;
	const float z = 8.5f;
	auto at = [z](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, z}; };
	auto place = [&](const UString &type, StateRef<Organisation> owner, Vec3<float> pos)
	{ return city->placeVehicle(state, {&state, type}, owner, pos, 0.0f); };
	bool ok = true;

	// A damaged alien flees from every hostile within tile distance 31
	auto ufo = place("VEHICLETYPE_ALIEN_PROBE", aliens, at(30, 30));
	ufo->setAIProfile(state, VehicleAIProfile::UFO_ESCORT); // looks, keeps 3 tiles
	ufo->setMission(state, VehicleMission::gotoLocation(state, *ufo, {60, 30, 8}));
	auto xcom = place("VEHICLETYPE_HAWK_AIR_WARRIOR", player, at(40, 30));
	xcom->setMission(state, VehicleMission::snooze(state, *xcom, TICKS_PER_HOUR));
	Vec3<int> point;
	if (VehicleAI::keepDistancePoint(state, *ufo, {60, 30, 8}, point))
	{
		LogError("Keep distance: an undamaged escort fled from a craft 10 tiles away");
		ok = false;
	}
	ufo->damageSinceDecision = ufo->health / 10 + 1;
	if (!VehicleAI::damagedAlien(state, *ufo) ||
	    !VehicleAI::keepDistancePoint(state, *ufo, {60, 30, 8}, point))
	{
		LogError("Keep distance: a damaged alien did not flee");
		ok = false;
	}
	ufo->damageSinceDecision = 0;

	// X-COM's weapons that do not bear on its ordered target: no keeping distance until they do
	std::map<UString, Vec2<int>> arcs;
	for (auto &eq : xcom->equipment)
	{
		if (eq->type->type == EquipmentSlotType::VehicleWeapon)
		{
			auto &t = *state.vehicle_equipment[eq->type.id];
			arcs[eq->type.id] = {t.firing_arc_1, t.firing_arc_2};
			t.firing_arc_1 = 2;
			t.firing_arc_2 = 2;
		}
	}
	xcom->setMission(state, VehicleMission::attackVehicle(state, *xcom, {&state, ufo}));
	xcom->direction = VehicleType::Direction::E; // facing away from the UFO, west of it
	if (!VehicleAI::skipsKeepingDistance(state, *xcom))
	{
		LogError("Keep distance: kept with no weapon bearing on the target");
		ok = false;
	}
	xcom->direction = VehicleType::Direction::W;
	if (VehicleAI::skipsKeepingDistance(state, *xcom))
	{
		LogError("Keep distance: skipped with the weapons bearing on the target");
		ok = false;
	}
	for (auto &a : arcs)
	{
		state.vehicle_equipment[a.first]->firing_arc_1 = a.second.x;
		state.vehicle_equipment[a.first]->firing_arc_2 = a.second.y;
	}
	if (arcs.empty())
	{
		LogError("Keep distance: the Hawk has no weapon");
		ok = false;
	}
	// X-COM heading home does not keep distance
	xcom->setMission(state, VehicleMission::gotoBuilding(
	                            state, *xcom, state.player_bases.begin()->second->building));
	if (!VehicleAI::skipsKeepingDistance(state, *xcom))
	{
		LogError("Keep distance: X-COM kept distance on its way home");
		ok = false;
	}
	ufo->die(state, true);
	xcom->die(state, true);
	state.cleanUpDeathNote();

	// A road vehicle keeps distance along the roads
	StateRef<Organisation> megapol = {&state, "ORG_MEGAPOL"};
	StateRef<Organisation> psyke = {&state, "ORG_PSYKE"};
	megapol->current_relations[psyke] = -100;
	Tile *road = nullptr;
	for (int x = 20; x < 80 && !road; x++)
	{
		for (int y = 20; y < 80 && !road; y++)
		{
			auto t = city->map->getTile(x, y, 2);
			if (t->presentScenery &&
			    t->presentScenery->type->tile_type == SceneryTileType::TileType::Road)
			{
				road = t;
			}
		}
	}
	Tile *farRoad = nullptr;
	for (int x = 20; x < 100 && road && !farRoad; x++)
	{
		for (int y = 20; y < 100 && !farRoad; y++)
		{
			auto t = city->map->getTile(x, y, 2);
			if (std::abs(x - road->position.x) + std::abs(y - road->position.y) >= 15 &&
			    t->presentScenery &&
			    t->presentScenery->type->tile_type == SceneryTileType::TileType::Road)
			{
				farRoad = t;
			}
		}
	}
	if (!road || !farRoad)
	{
		LogError("Keep distance: no roads found");
		return false;
	}
	auto car = city->placeVehicle(state, {&state, "VEHICLETYPE_POLICE_CAR"}, megapol,
	                              road->getRestingPosition(), 0.0f);
	car->setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	car->setMission(state, VehicleMission::gotoLocation(state, *car, farRoad->position));
	auto gang = place("VEHICLETYPE_POLICE_HOVERCAR", psyke,
	                  Vec3<float>{road->position} + Vec3<float>{2.5f, 0.5f, 1.5f});
	gang->setMission(state, VehicleMission::snooze(state, *gang, TICKS_PER_HOUR));
	car->stepsSinceReplan = 6;
	Vec3<float> dest;
	const bool stepped = VehicleAI::keepDistanceStep(state, *car, dest);
	bool onRoads = !car->keepDistancePath.empty();
	for (auto &p : car->keepDistancePath)
	{
		auto t = city->map->getTile(p);
		onRoads = onRoads && t->presentScenery &&
		          t->presentScenery->type->tile_type == SceneryTileType::TileType::Road;
	}
	LogWarning("Keep distance: road car at {0} stepped {1}, {2} planned steps", road->position,
	           stepped, car->keepDistancePath.size());
	if (!stepped || !onRoads)
	{
		LogError("Keep distance: the police car did not divert along the roads");
		ok = false;
	}
	car->die(state, true);
	gang->die(state, true);
	state.cleanUpDeathNote();
	return ok;
}

// Evasion under fire (spec section 6)
bool testEvasion(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	auto at = [](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, 8.5f}; };
	auto xcom = city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"}, player,
	                               at(30, 30), 0.0f);
	const int probe = state.vehicle_types["VEHICLETYPE_ALIEN_PROBE"]->aiTypeIndex;
	bool ok = true;

	xcom->setAIProfile(state, VehicleAIProfile::STANDARD);
	if (VehicleAI::evading(state, *xcom))
	{
		LogError("Evasion: evading without being fired at");
		ok = false;
	}
	xcom->firedAtByType[probe] = VehicleAI::FIRED_AT_MEMORY;
	if (!VehicleAI::evading(state, *xcom))
	{
		LogError("Evasion: Standard did not evade a UFO's fire");
		ok = false;
	}
	xcom->setAIProfile(state, VehicleAIProfile::AGGRESSIVE);
	if (VehicleAI::evading(state, *xcom))
	{
		LogError("Evasion: Aggressive evaded");
		ok = false;
	}
	xcom->setAIProfile(state, VehicleAIProfile::STANDARD);

	// The picks: the best step 2 times in 6, the second to fifth once each
	std::map<Vec3<int>, int> picks;
	const int top = static_cast<int>(xcom->getSpeed());
	const int rolls = 1200;
	int noStep = 0;
	for (int i = 0; i < rolls; i++)
	{
		Vec3<float> dest;
		if (!VehicleAI::evasiveStep(state, *xcom, {60, 30, 8}, dest))
		{
			noStep++;
			continue;
		}
		picks[Vec3<int>{dest}]++;
		if (xcom->wantedSpeed < top * 2 / 3 || xcom->wantedSpeed > top)
		{
			LogError("Evasion: speed {0} outside {1}..{2}", xcom->wantedSpeed, top * 2 / 3, top);
			ok = false;
			break;
		}
	}
	const int best = picks[Vec3<int>{31, 30, 8}];
	LogWarning("Evasion: {0} different steps, best {1} of {2}, no step {3}", picks.size(), best,
	           rolls, noStep);
	if (noStep != 0 || picks.size() != 5 || best < rolls / 3 - 80 || best > rolls / 3 + 80)
	{
		LogError("Evasion: picks do not follow random(5) over the 5 best steps");
		ok = false;
	}
	xcom->die(state, true);
	state.cleanUpDeathNote();
	return ok;
}

// Firing (spec section 7)
bool testFiring(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	player->current_relations[aliens] = -100;
	aliens->current_relations[player] = -100;
	auto at = [](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, 8.5f}; };
	auto place = [&](const UString &type, StateRef<Organisation> owner, Vec3<float> pos)
	{ return city->placeVehicle(state, {&state, type}, owner, pos, 0.0f); };
	bool ok = true;

	StateRef<Building> building;
	for (auto &b : city->buildings)
	{
		if (b->buildingParts.size() > 20)
		{
			building = b;
			break;
		}
	}
	auto ufo = place("VEHICLETYPE_ALIEN_PROBE", aliens, at(30, 30));
	auto xcom = place("VEHICLETYPE_HAWK_AIR_WARRIOR", player, at(33, 30));
	ufo->setAIProfile(state, VehicleAIProfile::UFO_BUILDING_ATTACK);
	ufo->setMission(state, VehicleMission::attackBuilding(state, *ufo, building));
	sp<VEquipment> weapon;
	for (auto &eq : ufo->equipment)
	{
		if (eq->type->type == EquipmentSlotType::VehicleWeapon)
		{
			weapon = eq;
		}
	}
	if (!building || !weapon || ufo->missions.empty() ||
	    ufo->missions.front().type != VehicleMission::MissionType::AttackBuilding)
	{
		LogError("Firing: no building attack set up");
		return false;
	}

	// A building mission with no target vehicle always fires at the building
	ufo->aiTarget.clear();
	for (int i = 0; i < 100; i++)
	{
		if (VehicleAI::weaponAim(state, *ufo, *weapon) != VehicleAI::Aim::Building)
		{
			LogError("Firing: a building mission without a target did not fire at the building");
			ok = false;
			break;
		}
	}
	// With a target vehicle, the building in 51 of 101 cases
	ufo->aiTarget = {&state, xcom};
	int atBuilding = 0, atVehicle = 0;
	const int rolls = 2020;
	for (int i = 0; i < rolls; i++)
	{
		const auto aim = VehicleAI::weaponAim(state, *ufo, *weapon);
		atBuilding += aim == VehicleAI::Aim::Building;
		atVehicle += aim == VehicleAI::Aim::Vehicle;
	}
	LogWarning("Firing: building {0}, vehicle {1} of {2}", atBuilding, atVehicle, rolls);
	if (atBuilding + atVehicle != rolls || atBuilding < 920 || atBuilding > 1120)
	{
		LogError("Firing: the building / vehicle split is not 51 / 50");
		ok = false;
	}
	// The Stasis Bomb Launcher never fires at a building
	VEquipment stasis;
	stasis.type = {&state, VehicleAI::STASIS_BOMB_LAUNCHER};
	ufo->aiTarget.clear();
	if (VehicleAI::weaponAim(state, *ufo, stasis) != VehicleAI::Aim::None)
	{
		LogError("Firing: the Stasis Bomb Launcher fired at a building");
		ok = false;
	}
	// The aim point is always a solid part of the building
	for (int i = 0; i < 200; i++)
	{
		Vec3<int> part;
		if (!VehicleAI::buildingAimPoint(state, *building, part) ||
		    building->buildingParts.find(part) == building->buildingParts.end())
		{
			LogError("Firing: aimed at {0}, not a part of {1}", part, building.id);
			ok = false;
			break;
		}
	}

	// Firing arcs: the aliens fire in every direction, X-COM only inside the arcs
	std::map<UString, Vec2<int>> arcs;
	for (auto v : {ufo, xcom})
	{
		for (auto &eq : v->equipment)
		{
			if (eq->type->type == EquipmentSlotType::VehicleWeapon && !arcs.count(eq->type.id))
			{
				auto &t = *state.vehicle_equipment[eq->type.id];
				arcs[eq->type.id] = {t.firing_arc_1, t.firing_arc_2};
				t.firing_arc_1 = 1;
				t.firing_arc_2 = 1;
			}
		}
	}
	ufo->direction = VehicleType::Direction::W;  // the Hawk is east of it
	xcom->direction = VehicleType::Direction::E; // the UFO is west of it
	Vec3<float> behind = xcom->position;
	const bool alienFires = static_cast<bool>(ufo->getFirstFiringWeapon(state, behind));
	behind = ufo->position;
	const bool xcomFires = static_cast<bool>(xcom->getFirstFiringWeapon(state, behind));
	for (auto &a : arcs)
	{
		state.vehicle_equipment[a.first]->firing_arc_1 = a.second.x;
		state.vehicle_equipment[a.first]->firing_arc_2 = a.second.y;
	}
	if (!alienFires || xcomFires)
	{
		LogError("Firing: arcs, alien fires behind {0}, X-COM fires behind {1}", alienFires,
		         xcomFires);
		ok = false;
	}

	// Reload: fire delay / 2 + random(fire delay) steps of two original ticks
	sp<VEquipment> gun;
	for (auto &eq : xcom->equipment)
	{
		if (eq->type->type == EquipmentSlotType::VehicleWeapon && !gun)
		{
			gun = eq;
		}
	}
	const int steps = gun->type->fire_delay / (2 * TICKS_MULTIPLIER);
	const int low = static_cast<int>(fromOriginalTicks(2 * (steps / 2)));
	const int high = static_cast<int>(fromOriginalTicks(2 * (steps / 2 + steps)));
	int minReload = std::numeric_limits<int>::max(), maxReload = 0;
	for (int i = 0; i < 100; i++)
	{
		gun->weaponState = VEquipment::WeaponState::Ready;
		gun->reloadTime = 0;
		gun->ammo = std::max(gun->ammo, 10);
		gun->fire(state, at(34, 30), at(34, 30), nullptr, true);
		minReload = std::min(minReload, gun->reloadTime);
		maxReload = std::max(maxReload, gun->reloadTime);
	}
	city->projectiles.clear();
	LogWarning("Firing: reload {0}..{1} ticks, expected within {2}..{3}", minReload, maxReload, low,
	           high);
	if (minReload < low || maxReload > high || minReload == maxReload)
	{
		LogError("Firing: reload outside the original's range or not random");
		ok = false;
	}
	ufo->die(state, true);
	xcom->die(state, true);
	state.cleanUpDeathNote();
	return ok;
}

// Ammunition (spec section 7)
bool testAmmunition(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto at = [](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, 8.5f}; };
	StateRef<Organisation> megapol = {&state, "ORG_MEGAPOL"};
	bool ok = true;
	auto disarm = [](sp<Vehicle> v)
	{
		v->equipment.remove_if([](const sp<VEquipment> &eq)
		                       { return eq->type->type == EquipmentSlotType::VehicleWeapon; });
	};

	// A chaser with weapons keeps its profile; without, an organisation's turns Evasive
	auto police = city->placeVehicle(state, {&state, "VEHICLETYPE_POLICE_HOVERCAR"}, megapol,
	                                 at(30, 30), 0.0f);
	police->setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	VehicleAI::checkUnarmedChaser(state, *police);
	if (police->aiProfile != VehicleAIProfile::ORGANISATION_FIGHTER)
	{
		LogError("Ammunition: an armed fighter turned Evasive");
		ok = false;
	}
	disarm(police);
	VehicleAI::checkUnarmedChaser(state, *police);
	if (police->aiProfile != VehicleAIProfile::EVASIVE)
	{
		LogError("Ammunition: an unarmed fighter kept chasing");
		ok = false;
	}
	// X-COM never switches by itself
	auto xcom = city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                               state.getPlayer(), at(40, 30), 0.0f);
	xcom->setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	disarm(xcom);
	VehicleAI::checkUnarmedChaser(state, *xcom);
	if (xcom->aiProfile != VehicleAIProfile::ORGANISATION_FIGHTER)
	{
		LogError("Ammunition: X-COM's profile changed by itself");
		ok = false;
	}

	// Every weapon dry: home to one of its own buildings, Evasive
	police->setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	police->setMission(state, VehicleMission::gotoLocation(state, *police, {60, 60, 8}));
	VehicleAI::weaponRanDry(state, *police);
	bool home = false;
	for (auto &m : police->missions)
	{
		home = home || (m.type == VehicleMission::MissionType::GotoBuilding && m.targetBuilding &&
		                m.targetBuilding->owner == megapol);
	}
	if (!home || police->aiProfile != VehicleAIProfile::EVASIVE)
	{
		LogError("Ammunition: a dry fighter did not head home as Evasive");
		ok = false;
	}
	police->die(state, true);
	xcom->die(state, true);
	state.cleanUpDeathNote();
	return ok;
}

// Retreat, legs and the emergency teleport (spec section 8)
bool testRetreat(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto at = [](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, 8.5f}; };
	StateRef<Organisation> megapol = {&state, "ORG_MEGAPOL"};
	bool ok = true;
	auto has = [](const sp<Vehicle> &v, VehicleMission::MissionType type)
	{
		for (auto &m : v->missions)
		{
			if (m.type == type)
			{
				return true;
			}
		}
		return false;
	};
	auto names = [](const sp<Vehicle> &v)
	{
		UString all;
		for (auto &m : v->missions)
		{
			all += m.getName() + "; ";
		}
		return all;
	};

	// The wave table reached the incursions: A1 is wave 20, legs 12 and retreat 30 / 10 / 40
	auto a1 = state.ufo_incursions["UFO_INCURSION_A1"];
	if (a1->legs != std::vector<int>{12, 12, 12} ||
	    a1->retreatPercent != std::vector<int>{30, 10, 40})
	{
		LogError("Retreat: incursion A1 has the wrong slot data");
		ok = false;
	}
	for (auto &inc : state.ufo_incursions)
	{
		const size_t slots = inc.second->primaryList.size() + inc.second->escortList.size() +
		                     inc.second->attackList.size();
		if (inc.second->legs.size() != slots || inc.second->retreatPercent.size() != slots)
		{
			LogError("Retreat: incursion {0} has {1} slots but {2} legs", inc.first, slots,
			         inc.second->legs.size());
			ok = false;
		}
	}

	// X-COM below its threshold: gives up and is ordered home
	auto xcom = city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                               state.getPlayer(), at(30, 30), 0.0f);
	for (auto &b : city->buildings)
	{
		if (b->owner == state.getPlayer() && !b->landingPadLocations.empty())
		{
			xcom->homeBuilding = b;
			break;
		}
	}
	xcom->setAIProfile(state, VehicleAIProfile::STANDARD);
	xcom->setMission(state, VehicleMission::gotoLocation(state, *xcom, {60, 60, 8}));
	xcom->health = std::max(xcom->type->crash_health, xcom->retreatThreshold - 1);
	VehicleAI::decide(state, *xcom);
	if (!xcom->givingUp || !has(xcom, VehicleMission::MissionType::GotoBuilding) ||
	    xcom->wantedSpeed != static_cast<int>(xcom->getSpeed()))
	{
		LogError("Retreat: X-COM below its threshold did not head home at top speed: {0}",
		         names(xcom));
		ok = false;
	}
	// Under the crash threshold it does not give up
	xcom->givingUp = false;
	xcom->health = xcom->type->crash_health - 1;
	VehicleAI::retreatCheck(state, *xcom);
	if (xcom->givingUp)
	{
		LogError("Retreat: a vehicle going down gave up");
		ok = false;
	}

	// An organisation fights on at top speed
	auto police = city->placeVehicle(state, {&state, "VEHICLETYPE_POLICE_HOVERCAR"}, megapol,
	                                 at(40, 30), 0.0f);
	police->setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	police->setMission(state, VehicleMission::gotoLocation(state, *police, {60, 60, 8}));
	police->health = std::max(police->type->crash_health, police->retreatThreshold - 1);
	VehicleAI::decide(state, *police);
	if (!police->givingUp || has(police, VehicleMission::MissionType::GotoBuilding) ||
	    police->wantedSpeed != static_cast<int>(police->getSpeed()))
	{
		LogError("Retreat: an organisation that gave up changed its order or speed");
		ok = false;
	}

	// An alien that gives up heads for a gate
	auto ufo = city->placeVehicle(state, {&state, "VEHICLETYPE_ALIEN_BOMBER"}, state.getAliens(),
	                              at(50, 50), 0.0f);
	ufo->setAIProfile(state, VehicleAIProfile::UFO_BUILDING_ATTACK);
	ufo->setMission(state, VehicleMission::gotoLocation(state, *ufo, {60, 60, 8}));
	ufo->givingUp = true;
	VehicleAI::decide(state, *ufo);
	if (!has(ufo, VehicleMission::MissionType::GotoPortal))
	{
		LogError("Retreat: an alien giving up did not head for a gate: {0}", names(ufo));
		ok = false;
	}

	// Legs: attack UFOs count arrivals and give up at zero; escorts and infiltrators do not
	ufo->givingUp = false;
	ufo->legs = 2;
	VehicleAI::arrived(state, *ufo);
	const bool afterOne = ufo->givingUp;
	VehicleAI::arrived(state, *ufo);
	if (afterOne || !ufo->givingUp || ufo->legs != 0)
	{
		LogError("Retreat: an attack UFO with 2 legs did not give up on its second arrival");
		ok = false;
	}
	for (int profile : {VehicleAIProfile::UFO_ESCORT, VehicleAIProfile::UFO_INFILTRATION,
	                    VehicleAIProfile::UFO_BASE_ATTACK, VehicleAIProfile::UFO_OVERSPAWN})
	{
		ufo->setAIProfile(state, profile);
		ufo->legs = 1;
		ufo->givingUp = false;
		VehicleAI::arrived(state, *ufo);
		if (ufo->legs != 1 || ufo->givingUp)
		{
			LogError("Retreat: profile {0} counted a leg", profile);
			ok = false;
		}
	}
	// An organisation raider whose legs run out goes home as Evasive
	police->givingUp = false;
	police->setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
	police->legs = 1;
	VehicleAI::arrived(state, *police);
	VehicleAI::decide(state, *police);
	if (!has(police, VehicleMission::MissionType::GotoBuilding) ||
	    police->aiProfile != VehicleAIProfile::EVASIVE || police->legs != 255)
	{
		LogError("Retreat: a raider out of legs did not go home: {0}", names(police));
		ok = false;
	}
	// The next point of a building attack lies 0-4 tiles outside the footprint
	const auto &target = **city->buildings.begin();
	for (int i = 0; i < 200; i++)
	{
		Vec2<int> p;
		if (!VehicleAI::buildingWaypoint(state, target, p))
		{
			continue;
		}
		const auto &b = target.bounds;
		const bool inX =
		    (p.x <= b.p0.x && p.x >= b.p0.x - 4) || (p.x >= b.p1.x - 1 && p.x <= b.p1.x + 3);
		const bool inY =
		    (p.y <= b.p0.y && p.y >= b.p0.y - 4) || (p.y >= b.p1.y - 1 && p.y <= b.p1.y + 3);
		if (!inX || !inY)
		{
			LogError("Retreat: building point {0} outside the band around {1}", p, b);
			ok = false;
			break;
		}
	}

	// Emergency teleport: more than 15% of the health lost since the last decision
	xcom->health = xcom->type->health;
	xcom->givingUp = false;
	StateRef<VEquipmentType> teleporter;
	for (auto &e : state.vehicle_equipment)
	{
		if (e.second->teleporting)
		{
			teleporter = {&state, e.first};
			break;
		}
	}
	xcom->equipment.remove_if([](const sp<VEquipment> &eq)
	                          { return eq->type->type == EquipmentSlotType::VehicleGeneral; });
	xcom->damageSinceDecision = xcom->health * 15 / 100 + 1;
	if (VehicleAI::emergencyTeleport(state, *xcom))
	{
		LogError("Retreat: a vehicle without a teleporter teleported");
		ok = false;
	}
	if (!teleporter)
	{
		LogError("Retreat: no teleporter in the data");
		ok = false;
	}
	else
	{
		xcom->addEquipment(state, teleporter);
		xcom->damageSinceDecision = xcom->health * 15 / 100;
		if (VehicleAI::emergencyTeleport(state, *xcom))
		{
			LogError("Retreat: teleported at exactly 15%");
			ok = false;
		}
		int moved = 0;
		for (int i = 0; i < 20; i++)
		{
			const Vec3<int> before = xcom->position;
			xcom->damageSinceDecision = xcom->health * 15 / 100 + 1;
			if (VehicleAI::emergencyTeleport(state, *xcom))
			{
				const Vec3<int> after = xcom->position;
				if (std::abs(after.x - before.x) > 25 || std::abs(after.y - before.y) > 25 ||
				    after.z < 1 || after.z > 9)
				{
					LogError("Retreat: teleported from {0} to {1}", before, after);
					ok = false;
				}
				moved++;
			}
		}
		if (moved == 0)
		{
			LogError("Retreat: the emergency teleport never found a spot");
			ok = false;
		}
	}
	xcom->die(state, true);
	police->die(state, true);
	ufo->die(state, true);
	state.cleanUpDeathNote();
	return ok;
}

// Building defence and raids (spec sections 10, 8)
// The default flight (spec section 8, `0x3BA20`)
bool testDefaultFlight(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	bool ok = true;
	const int off = VehicleAI::ORIGINAL_MAP_OFFSET_XY;

	// The wave table's radius and area reached the incursions: I6 is wave 5, radius 10 and areas
	// 0 / 0 / 2; every incursion has them for each slot
	auto i6 = state.ufo_incursions["UFO_INCURSION_I6"];
	if (i6->flightRadius != std::vector<int>{10, 10, 10} ||
	    i6->flightArea != std::vector<int>{0, 0, 2})
	{
		LogError("Default flight: incursion I6 has the wrong slot data");
		ok = false;
	}
	for (auto &inc : state.ufo_incursions)
	{
		if (inc.second->flightRadius.size() != inc.second->legs.size() ||
		    inc.second->flightArea.size() != inc.second->legs.size())
		{
			LogError("Default flight: incursion {0} lacks radius or area per slot", inc.first);
			ok = false;
		}
	}

	// Each area keeps its points where the spec puts them (original map coordinates)
	auto ufo = city->placeVehicle(state, {&state, "VEHICLETYPE_ALIEN_SCOUT"}, state.getAliens(),
	                              Vec3<float>{off + 50.5f, off + 50.5f, 8.5f}, 0.0f);
	ufo->flightRadius = 15;
	for (int area = 0; area < 3; area++)
	{
		ufo->flightArea = area;
		for (int i = 0; i < 200; i++)
		{
			const auto p = VehicleAI::defaultFlightPoint(state, *ufo) - Vec2<int>{off, off};
			const bool inMap = p.x >= 0 && p.x <= 100 && p.y >= 0 && p.y <= 100;
			bool good = inMap;
			if (area == 0)
			{
				good = good && !(p.x >= 11 && p.x <= 89 && p.y >= 11 && p.y <= 89);
			}
			else if (area == 1)
			{
				good = good && p.x >= 10 && p.x <= 90 && p.y >= 10 && p.y <= 90 &&
				       !(p.x >= 26 && p.x <= 74 && p.y >= 26 && p.y <= 74);
			}
			else
			{
				good = good && p.x >= 25 && p.x <= 75 && p.y >= 25 && p.y <= 75;
			}
			if (!good)
			{
				LogError("Default flight: area {0} gave {1}", area, p);
				ok = false;
				break;
			}
		}
	}
	// Near its current position when that lies in the area
	ufo->flightArea = 2;
	for (int i = 0; i < 50; i++)
	{
		const auto p = VehicleAI::defaultFlightPoint(state, *ufo) - Vec2<int>{off, off};
		if (std::abs(p.x - 50) > 15 || std::abs(p.y - 50) > 15)
		{
			LogError("Default flight: a point {0} beyond the radius 15 of (50, 50)", p);
			ok = false;
			break;
		}
	}

	// An alien with nothing to do takes the flight; each arrival is a leg, the last one gives up
	ufo->clearMissions(state);
	ufo->setAIProfile(state, VehicleAIProfile::UFO_INFILTRATION);
	ufo->legs = 2;
	ufo->givingUp = false;
	ufo->setMission(state, VehicleMission::defaultFlight(state, *ufo));
	auto &flight = ufo->missions.front();
	if (flight.type != VehicleMission::MissionType::Patrol || !flight.isDefaultFlight ||
	    flight.currentPlannedPath.empty() || flight.missionCounter != 1)
	{
		LogError("Default flight: the mission did not plan its first point");
		ok = false;
	}
	flight.currentPlannedPath.clear();
	flight.start(state, *ufo);
	flight.currentPlannedPath.clear();
	flight.start(state, *ufo);
	if (!ufo->givingUp || ufo->legs != 0 || !flight.isFinished(state, *ufo, false))
	{
		LogError("Default flight: two arrivals with 2 legs did not end it (legs {0})", ufo->legs);
		ok = false;
	}

	// In the alien city any point from -10 to 100
	ufo->city = {&state, "CITYMAP_ALIEN"};
	for (int i = 0; i < 200; i++)
	{
		const auto p = VehicleAI::defaultFlightPoint(state, *ufo) - Vec2<int>{off, off};
		if (p.x < -10 || p.x > 100 || p.y < -10 || p.y > 100)
		{
			LogError("Default flight: alien city point {0}", p);
			ok = false;
			break;
		}
	}
	ufo->city = {&state, "CITYMAP_HUMAN"};
	clearCity(state);
	return ok;
}

bool testBuildingDefence(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	bool ok = true;
	StateRef<Organisation> aliens = state.getAliens();
	// An organisation with a building that has a landing pad, other than Megapol (cap 10)
	StateRef<Organisation> org;
	StateRef<Building> home;
	for (auto &b : city->buildings)
	{
		if (b->owner && b->owner != state.getPlayer() && b->owner != aliens &&
		    b->owner.id != VehicleAI::SCRAMBLING_ORGANISATION && !b->landingPadLocations.empty())
		{
			org = b->owner;
			home = b;
			break;
		}
	}
	int buildings = 0;
	for (auto &b : org->buildings)
	{
		buildings += b->city == city ? 1 : 0;
	}
	// Give it a fleet of police hovercars on top of what it has
	std::vector<sp<Vehicle>> added;
	for (int i = 0; i < 3 * buildings + 1; i++)
	{
		auto v = city->placeVehicle(state, {&state, "VEHICLETYPE_POLICE_HOVERCAR"}, org, home);
		v->setAIProfile(state, VehicleAIProfile::EVASIVE);
		added.push_back(v);
	}
	auto parked = [&](const UString &type)
	{
		int n = 0;
		for (auto &b : org->buildings)
		{
			for (auto &v : b->currentVehicles)
			{
				n += (b->city == city && v->owner == org && v->type.id == type &&
				      v->missions.empty())
				         ? 1
				         : 0;
			}
		}
		return n;
	};
	const int police = parked("VEHICLETYPE_POLICE_HOVERCAR");
	const int expected = std::min(5, (police + buildings - 1) / buildings);

	// Not hostile: nobody takes off
	org->current_relations[aliens] = 0;
	VehicleAI::defendBuilding(state, home, aliens);
	auto launched = [&]()
	{
		int n = 0, total = 0;
		for (auto &pair : state.vehicles)
		{
			auto &v = *pair.second;
			if (v.owner != org || v.missions.empty())
			{
				continue;
			}
			total++;
			if (v.type.id != "VEHICLETYPE_POLICE_HOVERCAR")
			{
				continue;
			}
			n++;
			bool back = false;
			for (auto &m : v.missions)
			{
				back = back || (m.type == VehicleMission::MissionType::GotoBuilding &&
				                m.targetBuilding == home);
			}
			if (v.aiProfile != VehicleAIProfile::ORGANISATION_FIGHTER || !back)
			{
				LogError("Defence: {0} launched without profile 6 or the way back", v.name);
				ok = false;
			}
		}
		return std::make_pair(n, total);
	};
	if (launched().second != 0)
	{
		LogError("Defence: a building launched against a non-hostile");
		ok = false;
	}
	org->current_relations[aliens] = -100;
	VehicleAI::defendBuilding(state, home, aliens);
	const auto got = launched();
	LogWarning("Defence: {0} of {1} police hovercars launched over {2} buildings ({3} in all)",
	           got.first, police, buildings, got.second);
	if (got.second > 10 || (got.second < 10 && got.first != expected))
	{
		LogError("Defence: {0} police hovercars of {1} parked over {2} buildings launched "
		         "({3} vehicles in all), expected {4}",
		         got.first, police, buildings, got.second, expected);
		ok = false;
	}
	// X-COM's buildings never launch
	StateRef<Building> xcomBuilding;
	for (auto &b : city->buildings)
	{
		if (b->owner == state.getPlayer())
		{
			xcomBuilding = b;
			break;
		}
	}
	if (xcomBuilding)
	{
		auto hawk = city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"},
		                               state.getPlayer(), xcomBuilding);
		VehicleAI::defendBuilding(state, xcomBuilding, aliens);
		if (!hawk->missions.empty())
		{
			LogError("Defence: an X-COM craft took off by itself");
			ok = false;
		}
		hawk->die(state, true);
	}

	// A raid: two armed flyers with 10 legs, the organisation keeping at least one of the type
	for (auto &pair : state.vehicles)
	{
		if (pair.second->owner == org)
		{
			pair.second->clearMissions(state, true);
		}
	}
	StateRef<Building> target;
	for (auto &b : city->buildings)
	{
		if (b->owner != org)
		{
			target = b;
			break;
		}
	}
	auto first = VehicleAI::raidBuilding(state, org, target);
	int raiders = 0;
	for (auto &pair : state.vehicles)
	{
		auto &v = *pair.second;
		bool raiding = false;
		for (auto &m : v.missions)
		{
			raiding = raiding || (m.type == VehicleMission::MissionType::AttackBuilding &&
			                      m.targetBuilding == target);
		}
		if (v.owner == org && raiding)
		{
			raiders++;
			if (v.legs != VehicleAI::RAID_LEGS || v.type->isGround() || v.type->aggressiveness <= 0)
			{
				LogError("Raid: {0} sent with {1} legs", v.name, v.legs);
				ok = false;
			}
		}
	}
	if (!first || raiders != 2)
	{
		LogError("Raid: {0} raiders sent, expected 2", raiders);
		ok = false;
	}
	for (auto &v : added)
	{
		v->die(state, true);
	}
	state.cleanUpDeathNote();
	return ok;
}

// Accuracy (spec section 7, decision 2)
bool testAccuracy(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto xcom = city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                               state.getPlayer(), {30.5f, 30.5f, 8.5f}, 0.0f);
	bool ok = true;
	sp<VEquipment> gun;
	for (auto &eq : xcom->equipment)
	{
		if (eq->type->type == EquipmentSlotType::VehicleWeapon && !gun)
		{
			gun = eq;
		}
	}
	const int base = 100 - gun->type->accuracy;
	const int bonus = xcom->getAccuracy();
	const float top = xcom->getSpeed();
	auto expect = [&](float speed, bool cloaked, int percent, const UString &what)
	{
		xcom->velocity = {speed, 0.0f, 0.0f};
		int s = base * percent / 100;
		if (cloaked)
		{
			s *= 7;
		}
		s = s * (100 - bonus) / 100;
		const int got = VehicleAI::spread(*xcom, *gun->type, cloaked);
		if (got != s)
		{
			LogError("Accuracy, {0}: spread {1}, expected {2}", what, got, s);
			ok = false;
		}
	};
	expect(0.0f, false, 75, "stopped");
	expect(top * 0.5f, false, 85, "below 3/5 of top speed");
	expect(top * 0.62f, false, 100, "between 3/5 and 2/3");
	expect(top, false, 115, "top speed");
	expect(0.0f, true, 75, "cloaked target");
	xcom->velocity = {0.0f, 0.0f, 0.0f};

	// Modules combine from the largest as p1 + p2 / 2 + p3 / 3
	std::vector<sp<VEquipmentType>> modules;
	for (int field : {80, 50, 70})
	{
		for (auto &e : state.vehicle_equipment)
		{
			if (e.second->type == EquipmentSlotType::VehicleGeneral &&
			    e.second->accuracy_modifier == field)
			{
				modules.push_back(e.second);
				break;
			}
		}
	}
	const int combined = xcom->type->getAccuracy(modules.begin(), modules.end());
	if (modules.size() != 3 || combined != 50 + 30 / 2 + 20 / 3)
	{
		LogError("Accuracy: {0} modules combine to {1}, expected 71", modules.size(), combined);
		ok = false;
	}
	xcom->die(state, true);
	state.cleanUpDeathNote();
	return ok;
}

// Point defence (spec section 7)
bool testPointDefence(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	player->current_relations[aliens] = -100;
	aliens->current_relations[player] = -100;
	bool ok = true;
	StateRef<VEquipmentType> pdType, missileType;
	for (auto &e : state.vehicle_equipment)
	{
		if (e.second->type != EquipmentSlotType::VehicleWeapon)
		{
			continue;
		}
		if (e.second->point_defence && !pdType)
		{
			pdType = {&state, e.first};
		}
		if (e.second->guided && !e.second->point_defence && e.second->turn_rate > 0 && !missileType)
		{
			missileType = {&state, e.first};
		}
	}
	if (!pdType || !missileType)
	{
		LogError("Point defence: no point-defence or guided weapon type in the data");
		return false;
	}
	auto place = [&](const UString &type, StateRef<Organisation> owner, float x)
	{ return city->placeVehicle(state, {&state, type}, owner, {x + 0.5f, 30.5f, 8.5f}, 0.0f); };
	auto defender = place("VEHICLETYPE_HAWK_AIR_WARRIOR", player, 30);
	auto friendly = place("VEHICLETYPE_HAWK_AIR_WARRIOR", player, 26);
	auto ufo = place("VEHICLETYPE_ALIEN_PROBE", aliens, 38);
	auto weaponOf = [&](const sp<Vehicle> &v)
	{
		for (auto &eq : v->equipment)
		{
			if (eq->type->type == EquipmentSlotType::VehicleWeapon)
			{
				return eq;
			}
		}
		return sp<VEquipment>();
	};
	auto pd = weaponOf(defender);
	pd->type = pdType;
	pd->ammo = std::max(pd->ammo, pdType->max_ammo);
	// A missile from each, both heading past the defender
	auto launch = [&](const sp<Vehicle> &firer, Vec3<float> towards)
	{
		auto eq = weaponOf(firer);
		eq->type = missileType;
		eq->ammo = std::max(eq->ammo, 10);
		eq->weaponState = VEquipment::WeaponState::Ready;
		eq->reloadTime = 0;
		const auto before = city->projectiles.size();
		eq->fire(state, towards, towards, nullptr, true);
		sp<Projectile> fired;
		for (auto &proj : city->projectiles)
		{
			if (proj->firerVehicle == firer)
			{
				fired = proj;
			}
		}
		if (city->projectiles.size() != before + 1 || !fired)
		{
			LogError("Point defence: {0} could not launch a missile", firer->name);
			ok = false;
		}
		return fired;
	};
	auto own = launch(friendly, {40.5f, 34.5f, 8.5f});
	auto enemy = launch(ufo, {20.5f, 34.5f, 8.5f});
	if (!own || !enemy)
	{
		return false;
	}
	// The friendly missile is the nearer one, but only a hostile firer's counts (decision 2)
	own->position = defender->position + Vec3<float>{0.0f, 1.0f, 0.0f};
	enemy->position = defender->position + Vec3<float>{3.0f, 1.0f, 0.0f};
	VehicleAI::choosePointDefenceTarget(state, *defender);
	if (defender->pointDefenceTarget.lock() != enemy)
	{
		LogError("Point defence: did not choose the hostile missile");
		ok = false;
	}
	// The firer must still exist
	ufo->health = 0;
	VehicleAI::choosePointDefenceTarget(state, *defender);
	if (defender->pointDefenceTarget.lock())
	{
		LogError("Point defence: chose a missile whose firer is dead");
		ok = false;
	}
	ufo->health = ufo->getMaxHealth();
	// Fire: one more projectile, from the defender
	VehicleAI::choosePointDefenceTarget(state, *defender);
	defender->direction = VehicleType::Direction::E;
	pd->weaponState = VEquipment::WeaponState::Ready;
	pd->reloadTime = 0;
	if (!VehicleAI::firePointDefence(state, *defender, pd))
	{
		LogError("Point defence: did not fire at the missile");
		ok = false;
	}
	bool fromDefender = false;
	for (auto &proj : city->projectiles)
	{
		fromDefender = fromDefender || proj->firerVehicle == defender;
	}
	if (!fromDefender)
	{
		LogError("Point defence: no shot from the defender");
		ok = false;
	}

	// The coarse scatter: k = r + 10 - s (at least 1) when r < s, else r + 50 - s; E = k x
	// distance / 200; x and y within E / 2, height within E / 8
	const Vec3<float> from{0.0f, 0.0f, 0.0f}, to{640.0f, 320.0f, 0.0f};
	const int distance = ((640 + 320) / 2 * 2) / 2; // the original's estimate: 480
	const int spread = 30;
	const int widest = (100 + 50 - spread) * distance / 200;
	float maxX = 0.0f, maxZ = 0.0f;
	int tight = 0;
	for (int i = 0; i < 4000; i++)
	{
		Vec3<float> aim = to;
		VehicleAI::pointDefenceScatter(state, spread, from, aim);
		maxX = std::max({maxX, std::abs(aim.x - to.x), std::abs(aim.y - to.y)});
		maxZ = std::max(maxZ, std::abs(aim.z - to.z));
		tight += std::abs(aim.x - to.x) <= (spread + 10) * distance / 400;
	}
	LogWarning("Point defence scatter: up to {0} across, {1} high, {2} of 4000 tight", maxX, maxZ,
	           tight);
	if (maxX > widest / 2 + 1 || maxZ > widest / 8 + 1 || maxX < widest / 4 || tight == 0)
	{
		LogError("Point defence: scatter outside the original's box");
		ok = false;
	}
	city->projectiles.clear();
	for (auto v : {defender, friendly, ufo})
	{
		v->die(state, true);
	}
	state.cleanUpDeathNote();
	return ok;
}

// Turbo ignores fights between organisations that involve neither X-COM nor the aliens
bool testTurbo(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	clearCity(state);
	auto at = [](float x, float y) { return Vec3<float>{x + 0.5f, y + 0.5f, 8.5f}; };
	StateRef<Organisation> megapol = {&state, "ORG_MEGAPOL"};
	StateRef<Organisation> psyke = {&state, "ORG_PSYKE"};
	auto police = city->placeVehicle(state, {&state, "VEHICLETYPE_POLICE_HOVERCAR"}, megapol,
	                                 at(30, 30), 0.0f);
	auto gang =
	    city->placeVehicle(state, {&state, "VEHICLETYPE_POLICE_HOVERCAR"}, psyke, at(40, 30), 0.0f);
	auto xcom = city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                               state.getPlayer(), at(30, 40), 0.0f);
	// Nothing else may block it: no shots in flight, neither side hostile to X-COM
	city->projectiles.clear();
	megapol->current_relations[state.getPlayer()] = 0;
	psyke->current_relations[state.getPlayer()] = 0;
	bool ok = true;
	if (!state.canTurbo())
	{
		LogError("Turbo blocked before the fight");
		return false;
	}
	police->setMission(state, VehicleMission::attackVehicle(state, *police, {&state, gang}));
	if (!state.canTurbo())
	{
		LogError("Turbo blocked by an organisation-only fight");
		ok = false;
	}
	police->setMission(state, VehicleMission::attackVehicle(state, *police, {&state, xcom}));
	if (state.canTurbo())
	{
		LogError("Turbo allowed while an organisation attacks X-COM");
		ok = false;
	}
	police->clearMissions(state, true);
	return ok;
}

// A save from before the profiles gets them, and the types' indices, from the game data
// The Overspawn (spec 11): its type and animation, where it may stand, walking, smashing and the
// wave that drops it
bool testOverspawn(GameState &state)
{
	auto city = state.cities["CITYMAP_HUMAN"];
	auto &map = *city->map;
	clearCity(state);
	bool ok = true;
	const int off = VehicleAI::ORIGINAL_MAP_OFFSET_XY;

	// The type, with its frames: standing on all 8 facings (8 frames), walking and smashing on
	// the 4 straight ones (10 and 6), each frame the shadow, then two parts
	auto it = state.vehicle_types.find(VehicleAI::OVERSPAWN_TYPE_ID);
	if (it == state.vehicle_types.end())
	{
		LogError("Overspawn: no type");
		return false;
	}
	auto &type = *it->second;
	if (type.type != VehicleType::Type::Walker || type.aiTypeIndex != 33 || type.health != 1800 ||
	    type.size.begin()->second != Vec3<int>{1, 1, 3} || !type.isGround())
	{
		LogError("Overspawn: wrong type record");
		ok = false;
	}
	auto frames = [&type](int key)
	{
		auto f = type.walker_animation.find(key);
		return f == type.walker_animation.end() ? 0 : (int)f->second.size();
	};
	for (int facing = 0; facing < 8; facing++)
	{
		const bool straight = facing % 2 == 0;
		if (frames(facing) != 8 ||
		    frames(VehicleType::WALKER_WALKING * 8 + facing) != (straight ? 10 : 0) ||
		    frames(VehicleType::WALKER_SMASHING * 8 + facing) != (straight ? 6 : 0))
		{
			LogError("Overspawn: facing {0} has {1} / {2} / {3} frames", facing, frames(facing),
			         frames(VehicleType::WALKER_WALKING * 8 + facing),
			         frames(VehicleType::WALKER_SMASHING * 8 + facing));
			ok = false;
		}
	}
	for (auto &a : type.walker_animation)
	{
		// States 1 and 2 (no writer) draw two images
		const size_t images = (a.first / 8 == 1 || a.first / 8 == 2) ? 2 : 3;
		for (auto &frame : a.second)
		{
			if (frame.size() != images || !frame[0] || !frame[1] || !frame.back())
			{
				LogError("Overspawn: animation {0} has a frame of {1} images", a.first,
				         frame.size());
				ok = false;
				break;
			}
		}
	}

	// Where it may stand: outside the original's map only at its level 1; never on the lowest
	// level in open air
	if (!VehicleAI::walkerMayStand(map, {5, 5, 1 + VehicleAI::ORIGINAL_MAP_OFFSET_Z}) ||
	    VehicleAI::walkerMayStand(map, {5, 5, 2 + VehicleAI::ORIGINAL_MAP_OFFSET_Z}))
	{
		LogError("Overspawn: wrong rule outside the map");
		ok = false;
	}
	// A road it walks along, and a building ground floor beside open ground
	Vec3<int> road = {-1, -1, -1};
	Vec3<int> roadEnd = {-1, -1, -1};
	Vec3<int> floor = {-1, -1, -1};
	Vec3<int> beside = {-1, -1, -1};
	for (int x = off + 10; x < off + 90 && (road.x < 0 || floor.x < 0); x++)
	{
		for (int y = off + 10; y < off + 90 && (road.x < 0 || floor.x < 0); y++)
		{
			for (int z = 1; z < 4; z++)
			{
				auto s = map.getTile(x, y, z)->presentScenery;
				if (road.x < 0 && s && s->type->tile_type == SceneryTileType::TileType::Road &&
				    VehicleAI::walkerMayStand(map, {x, y, z}) &&
				    !VehicleAI::walkerObstacle(map, {x, y, z}, {x + 3, y, z}))
				{
					bool line = true;
					for (int i = 1; i <= 3; i++)
					{
						line = line && VehicleAI::walkerMayStand(map, {x + i, y, z});
					}
					if (line)
					{
						road = {x, y, z};
						roadEnd = {x + 3, y, z};
					}
				}
				if (floor.x < 0 && s && s->building &&
				    s->type->walk_mode == SceneryTileType::WalkMode::None &&
				    VehicleAI::walkerMayStand(map, {x, y, z}))
				{
					const Vec3<int> b = {x - 1, y, z};
					if (VehicleAI::walkerMayStand(map, b) && !VehicleAI::walkerObstacle(map, b, b))
					{
						floor = {x, y, z};
						beside = b;
					}
				}
			}
		}
	}
	if (road.x < 0 || floor.x < 0)
	{
		LogError("Overspawn: no road ({0}) or building ground floor ({1}) found", road, floor);
		return false;
	}
	if (VehicleAI::walkerObstacle(map, beside, floor) != map.getTile(floor)->presentScenery)
	{
		LogError("Overspawn: the ground floor at {0} is not in the way from {1}", floor, beside);
		ok = false;
	}

	// It walks along the road, turning before moving, about 2 seconds a tile at speed 4
	auto walker =
	    city->placeVehicle(state, {&state, VehicleAI::OVERSPAWN_TYPE_ID}, state.getAliens(),
	                       map.getTile(road)->getRestingPosition(), (float)M_PI);
	walker->setMission(state, VehicleMission::gotoLocation(state, *walker, roadEnd));
	bool turned = false;
	for (int i = 0; i < 4 * (int)TICKS_PER_SECOND * 3; i++)
	{
		walker->update(state, 1);
		turned = turned || walker->getWalkerFacing() == 2;
		if (walker->getWalkerFacing() != 2 && walker->getWalkerFacing() != 4 &&
		    walker->getWalkerFacing() != 3 && walker->position.x > road.x + 0.6f)
		{
			LogError("Overspawn: moved before it faced east");
			ok = false;
			break;
		}
	}
	if (!turned || walker->tileObject->getOwningTile()->position != roadEnd)
	{
		LogError("Overspawn: did not walk from {0} to {1} (at {2})", road, roadEnd,
		         walker->position);
		ok = false;
	}
	walker->die(state, true);
	state.cleanUpDeathNote();

	// Into the building: it stops and smashes the ground floor, then walks in
	auto scenery = map.getTile(floor)->presentScenery;
	walker = city->placeVehicle(state, {&state, VehicleAI::OVERSPAWN_TYPE_ID}, state.getAliens(),
	                            map.getTile(beside)->getRestingPosition(), (float)M_PI / 2.0f);
	walker->setMission(state, VehicleMission::gotoLocation(state, *walker, floor));
	bool smashed = false;
	bool movedWhileBlocked = false;
	for (int i = 0; i < 4 * (int)TICKS_PER_SECOND * 20 && scenery->tileObject; i++)
	{
		walker->update(state, 1);
		if (walker->walkerState == VehicleType::WALKER_SMASHING)
		{
			smashed = true;
			movedWhileBlocked =
			    movedWhileBlocked || walker->tileObject->getOwningTile()->position != beside;
		}
	}
	if (!smashed || movedWhileBlocked || scenery->tileObject)
	{
		LogError("Overspawn: smashing the ground floor at {0}: smashed {1}, moved {2}, left {3}",
		         floor, smashed, movedWhileBlocked, (bool)scenery->tileObject);
		ok = false;
	}
	walker->die(state, true);
	clearCity(state);

	// The wave: its UFO's goal is above a free spot, 3 + its height higher
	auto ufo =
	    city->placeVehicle(state, {&state, "VEHICLETYPE_ALIEN_TRANSPORTER"}, state.getAliens(),
	                       Vec3<float>{off + 50.5f, off + 50.5f, 9.5f}, 0.0f);
	const int height = ufo->type->size.begin()->second.z;
	Vec3<int> goal;
	if (!VehicleAI::overspawnLandingSpot(state, *ufo, goal))
	{
		LogError("Overspawn: no landing spot");
		return false;
	}
	bool spotBelow = false;
	for (int z = goal.z - 3 - height; z >= 1; z--)
	{
		spotBelow = spotBelow || VehicleAI::overspawnFreeSpot(map, {goal.x, goal.y, z});
	}
	if (!spotBelow)
	{
		LogError("Overspawn: no free spot below the landing goal {0}", goal);
		ok = false;
	}

	// The drop: out to the spot, a 36-tick hold, then the Overspawn and the UFO gives up
	ufo->setPosition(Vec3<float>{goal} + Vec3<float>{0.5f, 0.5f, 0.5f});
	ufo->setAIProfile(state, VehicleAIProfile::UFO_OVERSPAWN);
	ufo->givingUp = false;
	ufo->setMission(state, VehicleMission::overspawnDrop(state, *ufo));
	auto &drop = ufo->missions.front();
	if (!drop.isOverspawnDrop || drop.missionCounter != 1)
	{
		LogError("Overspawn: the drop did not pick its spot");
		ok = false;
	}
	ufo->missions.front().currentPlannedPath.clear();
	ufo->missions.front().start(state, *ufo);
	if (ufo->missions.front().type != VehicleMission::MissionType::Snooze ||
	    ufo->missions.front().timeToSnooze != 36 * TICKS_MULTIPLIER)
	{
		LogError("Overspawn: the drop did not hold for 36 ticks");
		ok = false;
	}
	ufo->missions.pop_front();
	ufo->missions.front().currentPlannedPath.clear();
	ufo->missions.front().start(state, *ufo);
	sp<Vehicle> deployed;
	for (auto &v : state.vehicles)
	{
		if (v.second->type.id == VehicleAI::OVERSPAWN_TYPE_ID && !v.second->isDead())
		{
			deployed = v.second;
		}
	}
	if (!ufo->givingUp || !ufo->missions.front().isFinished(state, *ufo, false))
	{
		LogError("Overspawn: the UFO did not give up after the drop");
		ok = false;
	}
	if (!deployed || deployed->missions.empty() || !deployed->missions.front().isOverspawnWalk)
	{
		LogError("Overspawn: none deployed below {0}", goal);
		return false;
	}
	// It walks to a spot of a building that is not allied with the aliens, at a column of that
	// building with part of it still standing above
	auto &walk = deployed->missions.front();
	auto building = walk.targetBuilding;
	const auto spot = walk.targetLocation;
	if (!building || state.getAliens()->getRelationTo(building->owner) >= 75 ||
	    !building->bounds.within(Vec2<int>{spot.x, spot.y}) ||
	    !VehicleAI::walkerMayStand(map, spot))
	{
		LogError("Overspawn: walks to {0} of {1}", spot, building.id);
		ok = false;
	}
	// Each arrival is a leg (none to start with: it wraps) and a new spot
	walk.currentPlannedPath.clear();
	walk.start(state, *deployed);
	if (deployed->legs != 255 || deployed->isDead())
	{
		LogError("Overspawn: an arrival left {0} legs", deployed->legs);
		ok = false;
	}
	// Giving up does not send it to a gate
	deployed->givingUp = true;
	VehicleAI::giveUpGoal(state, *deployed);
	if (deployed->missions.empty() || !deployed->missions.front().isOverspawnWalk)
	{
		LogError("Overspawn: giving up changed its walk");
		ok = false;
	}
	clearCity(state);
	return ok;
}

bool testOldSaveBackfill(GameState &state)
{
	const auto profiles = state.vehicle_ai_profiles;
	std::map<UString, int> indices;
	for (auto &t : state.vehicle_types)
	{
		indices[t.first] = t.second->aiTypeIndex;
		t.second->aiTypeIndex = -1;
	}
	state.vehicle_ai_profiles.clear();
	// A save from before the Overspawn
	const auto overspawn = state.vehicle_types[VehicleAI::OVERSPAWN_TYPE_ID];
	state.vehicle_types.erase(VehicleAI::OVERSPAWN_TYPE_ID);
	indices.erase(VehicleAI::OVERSPAWN_TYPE_ID);
	// An X-COM vehicle keeps its saved attack mode
	StateRef<Vehicle> xcom;
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getPlayer())
		{
			xcom = {&state, v.first};
		}
		v.second->aiProfile = -1;
	}
	xcom->attackMode = Vehicle::AttackMode::Defensive;
	state.backfillVehicleAIRules();
	bool ok = state.vehicle_ai_profiles.size() == profiles.size();
	for (const auto &t : state.vehicle_types)
	{
		ok &= t.first == VehicleAI::OVERSPAWN_TYPE_ID || t.second->aiTypeIndex == indices[t.first];
	}
	for (const auto &v : state.vehicles)
	{
		ok &= v.second->aiProfile >= 0;
	}
	ok &= xcom->aiProfile == VehicleAIProfile::DEFENSIVE;
	if (!ok)
	{
		LogError("An older save did not get the vehicle AI profiles back");
	}
	auto backfilled = state.vehicle_types.find(VehicleAI::OVERSPAWN_TYPE_ID);
	if (backfilled == state.vehicle_types.end() || backfilled->second->aiTypeIndex != 33 ||
	    backfilled->second->walker_animation.size() != overspawn->walker_animation.size())
	{
		LogError("An older save did not get the Overspawn back");
		ok = false;
	}
	return ok;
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
	auto gamestateName = config().getString("gamestate");
	auto commonName = config().getString("common");
	if (gamestateName.empty() || commonName.empty())
	{
		std::cerr << "Must provide common and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load gamestate");
		return EXIT_FAILURE;
	}

	bool ok = true;
	ok &= testProfiles(*state);
	ok &= testTypeIndices(*state);

	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	ok &= testVehicleProfiles(*state);
	ok &= testDecisionCycle(*state);
	ok &= testTargetChoice(*state);
	ok &= testFight(*state);
	ok &= testAttackOrderEnd(*state);
	ok &= testMovementGoalAndSpeed(*state);
	ok &= testKeepDistance(*state);
	ok &= testKeepDistanceRules(*state);
	ok &= testEvasion(*state);
	ok &= testFiring(*state);
	ok &= testAmmunition(*state);
	ok &= testAccuracy(*state);
	ok &= testPointDefence(*state);
	ok &= testRetreat(*state);
	ok &= testDefaultFlight(*state);
	ok &= testOverspawn(*state);
	ok &= testBuildingDefence(*state);
	ok &= testTurbo(*state);
	ok &= testOldSaveBackfill(*state);
	if (!ok)
	{
		LogError("test_vehicle_ai FAILED");
		return EXIT_FAILURE;
	}
	LogWarning("test_vehicle_ai passed");
	return EXIT_SUCCESS;
}
