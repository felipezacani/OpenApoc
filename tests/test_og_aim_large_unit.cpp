// A Megaspawn or a Psimorph is as easy to hit from the side as from the front: its body is a solid
// disc over its four tiles, and shots aim at its eye (doc/battle-vision-spec.md, "Aiming at a
// unit and the line of fire"; upstream issue #1713)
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
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/agent.h"
#include "game/state/tilemap/collision.h"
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
}

sp<GameState> prepare(unsigned long long seed)
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	config().set("OpenApoc.NewFeature.SeedRng", false);
	state->rng.seed(seed);
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

// A battle in the first building with a battle map, against the given aliens
bool startBattle(GameState &state, const std::map<UString, int> &alienTypes)
{
	StateRef<Building> building;
	for (auto &b : state.current_city->buildings)
	{
		if (!b->base && b->battle_map)
		{
			building = b;
			break;
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state.agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state.getPlayer())
		{
			agents.emplace_back(&state, a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getPlayer() && v.second->getMaxPassengers() > 0 &&
		    !v.second->type->isGround())
		{
			craft = {&state, v.first};
			break;
		}
	}
	std::map<StateRef<AgentType>, int> aliens;
	for (auto &a : alienTypes)
	{
		aliens[{&state, a.first}] = a.second;
	}
	const int guards = 0, civilians = 0;
	Battle::beginBattle(state, false, state.getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state.current_battle)
	{
		return false;
	}
	Battle::enterBattle(state);
	return true;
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
	return nullptr;
}

sp<BattleUnit> playerUnit(GameState &state)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == state.getPlayer() && !u.second->isDead())
		{
			return u.second;
		}
	}
	return nullptr;
}

// Share of shots at the target, with the given accuracy, that meet it before any other unit
int hitPercent(GameState &state, BattleUnit &shooter, BattleUnit &target, int accuracy, int shots)
{
	static const std::set<TileObject::Type> unitOnly = {TileObject::Type::Unit};
	int hits = 0;
	for (int i = 0; i < shots; i++)
	{
		auto muzzle = shooter.getMuzzleLocation();
		auto aim = target.tileObject->getVoxelCentrePosition();
		auto from = muzzle * VELOCITY_SCALE_BATTLE;
		auto to = aim * VELOCITY_SCALE_BATTLE;
		if (accuracy < 100)
		{
			Battle::accuracyAlgorithmBattle(state, from, to, accuracy, false);
		}
		auto end = muzzle + glm::normalize(to - from) * 12.0f;
		auto c =
		    state.current_battle->map->findCollision(muzzle, end, unitOnly, shooter.tileObject);
		if (c && std::static_pointer_cast<TileObjectBattleUnit>(c.obj)->getUnit().get() == &target)
		{
			hits++;
		}
	}
	return hits * 100 / shots;
}

void checkLargeUnits()
{
	auto state = prepare(4242);
	if (!startBattle(*state, {{"AGENTTYPE_MEGASPAWN", 1}, {"AGENTTYPE_PSIMORPH", 1}}))
	{
		check(false, "a battle with a Megaspawn and a Psimorph starts");
		return;
	}
	auto &b = *state->current_battle;
	auto shooter = playerUnit(*state);
	check(shooter != nullptr, "a soldier in the battle");
	if (!shooter)
	{
		return;
	}
	// Every unit out of the way, in a corner of the map; only units collide below
	int park = 0;
	for (auto &u : b.units)
	{
		u.second->setPosition(*state, Vec3<float>{0.5f + (park % 8), 0.5f + (park / 8), 0.0f});
		park++;
	}
	const std::vector<Vec2<int>> directions = {{0, -1}, {1, -1}, {1, 0},  {1, 1},
	                                           {0, 1},  {-1, 1}, {-1, 0}, {-1, -1}};
	for (auto typeId : {"AGENTTYPE_MEGASPAWN", "AGENTTYPE_PSIMORPH"})
	{
		auto target = unitOfType(*state, typeId);
		check(target != nullptr, format("a {0} in the battle", typeId));
		if (!target)
		{
			continue;
		}
		const Vec3<float> where = {b.size.x / 2.0f, b.size.y / 2.0f, 1.0f};
		for (int f = 0; f < 8; f++)
		{
			const auto facing = directions[f];
			target->facing = facing;
			target->goalFacing = facing;
			target->setPosition(*state, where);
			auto aim = target->tileObject->getVoxelCentrePosition();
			check(fabsf(aim.z - (target->position.z + 56.0f / 40.0f)) < 0.001f,
			      format("{0}: aim at its eye, 56 above its feet (got {1})", typeId,
			             (aim.z - target->position.z) * 40.0f));
			int rate[8];
			for (int d = 0; d < 8; d++)
			{
				const auto dir = directions[d];
				Vec3<float> from = {floorf(aim.x + dir.x * 6.0f) + 0.5f,
				                    floorf(aim.y + dir.y * 6.0f) + 0.5f, 1.0f};
				shooter->setPosition(*state, from);
				shooter->facing = {-dir.x, -dir.y};
				// With no spread every shot meets the body
				check(hitPercent(*state, *shooter, *target, 100, 1) == 100,
				      format("{0} facing {1}: an aimed shot from {2} hits", typeId, facing, dir));
				rate[d] = hitPercent(*state, *shooter, *target, 60, 2000);
			}
			// From the side as from the front: the same distance, a quarter turn apart
			const int front = rate[f], side = rate[(f + 2) % 8], back = rate[(f + 4) % 8];
			LogWarning("{0} facing {1}: front {2}% side {3}% back {4}%", typeId, facing, front,
			           side, back);
			check(abs(front - side) <= 5 && abs(front - back) <= 5,
			      format("{0} facing {1}: as easy to hit from the side ({2}%) and the back "
			             "({3}%) as from the front ({4}%)",
			             typeId, facing, side, back, front));
		}
		// Out of the way of the other one
		target->setPosition(*state, Vec3<float>{b.size.x - 1.5f, b.size.y - 1.5f, 0.0f});
	}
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

	checkLargeUnits();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("All large unit aiming checks passed");
	return EXIT_SUCCESS;
}
