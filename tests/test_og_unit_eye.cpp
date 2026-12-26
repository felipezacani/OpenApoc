// The eye a unit sees and fires from, as in the original (doc/battle-vision-spec.md 6.1, 6.2),
// and the way a chrysalis lies (6.3)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleforces.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battleunitanimationpack.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include <glm/glm.hpp>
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

// A new game with a real-time raid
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
		    a.second->owner == state->getPlayer() && !a.second->type->immuneToBrainsuckers)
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
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_BRAINSUCKER"}, 1}};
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

bool near(Vec3<float> a, Vec3<float> b) { return glm::length(a - b) < 0.001f; }

void checkEye(GameState &state)
{
	auto &battle = *state.current_battle;
	sp<BattleUnit> soldier;
	for (auto &e : battle.units)
	{
		if (e.second->owner == state.getPlayer() && !soldier)
		{
			soldier = e.second;
		}
	}
	if (!soldier)
	{
		check(false, "a soldier in the battle");
		return;
	}
	auto &u = *soldier;
	u.missions.clear();
	const auto size = battle.size;
	// Standing, facing north, part of the way up a step (as on stairs): the eye is 4/5 of the
	// standing height above the unit's real height (32: 25 voxels, rounded down)
	const Vec3<float> at = {size.x / 2 + 0.5f, size.y / 2 + 0.5f, 1.3f};
	u.setPosition(state, at);
	u.setBodyState(state, BodyState::Standing);
	u.facing = {0, -1};
	const Vec3<float> plain = at + Vec3<float>{0.0f, 0.0f, 25.0f / 40.0f};
	check(near(u.tileObject->getVoxelCentrePosition(), plain),
	      "the point aimed at: 4/5 up, on stairs");

	arm(state, u, "", "");
	check(near(u.getEyeLocation(), plain), "an empty-handed unit's eye is not shifted");
	check(near(u.getMuzzleLocation(), u.getEyeLocation()), "it fires from its eye");

	// The M4000 (row B): 4 right, 9 ahead, 5 up facing north
	arm(state, u, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN", "");
	check(near(u.getEyeLocation(), plain + Vec3<float>{4.0f / 24, -9.0f / 24, 5.0f / 40}),
	      "an M4000 in the right hand shifts the eye");
	// Facing east: 9 ahead, 4 right
	u.facing = {1, 0};
	check(near(u.getEyeLocation(), plain + Vec3<float>{9.0f / 24, 4.0f / 24, 5.0f / 40}),
	      "and by facing");
	u.facing = {0, -1};

	// A grenade in the right hand is a weapon with no shift: the left hand's gun does not count
	arm(state, u, "AEQUIPMENTTYPE_MEGAPOL_AP_GRENADE", "AEQUIPMENTTYPE_MEGAPOL_LAWPISTOL");
	check(near(u.getEyeLocation(), plain), "a grenade in the right hand: no shift");

	// Nothing that is a weapon in the right hand: the left hand's Lawpistol (row A)
	arm(state, u, "", "AEQUIPMENTTYPE_MEGAPOL_LAWPISTOL");
	check(near(u.getEyeLocation(), plain + Vec3<float>{5.0f / 24, -9.0f / 24, 5.0f / 40}),
	      "a Lawpistol in the left hand shifts the eye");

	// At the map's edge the eye stays inside the map
	u.setPosition(state, {size.x / 2 + 0.5f, 0.1f, 1.0f});
	check(u.getEyeLocation().y >= 0.0f, "the eye is kept inside the map");
}

} // namespace

// A chrysalis lies along x (facing west) with an odd unit number, along y with an even one
void checkChrysalis(GameState &state)
{
	auto &battle = *state.current_battle;
	const StateRef<AgentType> type = {&state, "AGENTTYPE_CHRYSALIS"};
	// A battle loads the animations of the kinds in it at its start; this one had no chrysalis
	for (auto &ap : type->animation_packs)
	{
		const auto name = BattleUnitAnimationPack::getNameFromID(ap.id);
		auto pack = mksp<BattleUnitAnimationPack>();
		check(pack->loadAnimationPack(state,
		                              BattleUnitAnimationPack::getAnimationPackPath() + "/" + name),
		      format("animation pack {0} loads", name));
		state.battle_unit_animation_packs[ap.id] = pack;
	}
	const Vec3<float> where = {battle.size.x / 2 + 0.5f, battle.size.y / 2 + 0.5f, 1.0f};
	for (int i = 0; i < 2; i++)
	{
		auto u = battle.spawnUnit(state, state.getAliens(), type,
		                          where + Vec3<float>{3.0f * i, 0.0f, 0.0f}, {0, 0},
		                          BodyState::Prone, BodyState::Prone);
		// The unit's number is the one in its id (BATTLEUNIT_N)
		const bool odd = (u->id.back() - '0') % 2 == 1;
		check(u->agent->appearance == (odd ? 1 : 0),
		      format("chrysalis {0} has look {1}", u->id, u->agent->appearance));
		check(u->facing == (odd ? Vec2<int>{-1, 0} : Vec2<int>{0, 1}),
		      format("chrysalis {0} faces {1}", u->id, u->facing));
		auto size = u->agent->type->bodyType->size.at(BodyState::Prone).at(u->facing);
		check(odd ? (size.x == 2 && size.y == 1) : (size.x == 1 && size.y == 2),
		      format("chrysalis {0} lies {1}x{2}", u->id, size.x, size.y));
	}
}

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

	auto state = startBattle();
	checkEye(*state);
	checkChrysalis(*state);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_unit_eye passed");
	return EXIT_SUCCESS;
}
