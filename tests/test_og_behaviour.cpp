// The original's engine positioning, reactions and target choice (doc/battle-behaviour-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/ai/unitaibehavior.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tilemap.h"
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

// A new game with a real-time raid on the first building with a battle map. The random numbers
// are seeded so that the map does not depend on the clock (OpenApoc.NewFeature.SeedRng)
sp<GameState> startBattle(uint64_t seed = 1)
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	config().set("OpenApoc.NewFeature.SeedRng", false);
	state->startGame();
	state->rng.seed(seed);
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

using B = UnitAIBehavior;

void setUp(BattleUnit &u)
{
	u.moraleState = MoraleState::Normal;
	u.behavior_mode = BattleUnit::BehaviorMode::Normal;
	u.fire_permission_mode = BattleUnit::FirePermissionMode::AtWill;
	u.fire_aiming_mode = WeaponAimingMode::Snap;
	u.movement_mode = MovementMode::Walking;
}

void checkDistances()
{
	check(B::tileDistance({0, 0, 0}, {3, 1, 5}) == 7, "tile distance 2 x 3 + 1");
	check(B::mapDistance({0, 0, 0}, {3, 1, 0}) == 7, "map distance on a level");
	check(B::mapDistance({0, 0, 0}, {1, 0, 3}) == 7, "map distance (2 x 6 + 2) / 2");
	check(B::coverWindow(true, false, 1) == 9, "turn-based window 9");
	check(B::coverWindow(false, true, 20) == 3, "cautious window 3");
	check(B::coverWindow(false, false, 5) == 3 && B::coverWindow(false, false, 6) == 5 &&
	          B::coverWindow(false, false, 9) == 5 && B::coverWindow(false, false, 14) == 7 &&
	          B::coverWindow(false, false, 15) == 9,
	      "window by the nearest enemy");
}

void checkLine()
{
	auto line = B::tileLine({0, 0, 0}, {3, 1, 0});
	check(line.size() == 3 && line[0] == Vec3<int>{1, 0, 0} && line[1] == Vec3<int>{2, 1, 0} &&
	          line[2] == Vec3<int>{3, 1, 0},
	      "horizontal line");
	line = B::tileLine({0, 0, 0}, {1, 0, 3});
	check(line.size() == 3 && line[0] == Vec3<int>{0, 0, 1} && line[1] == Vec3<int>{1, 0, 2} &&
	          line[2] == Vec3<int>{1, 0, 3},
	      "steep line");
}

void checkCover()
{
	std::map<std::tuple<int, int, int>, int> walls;
	std::map<std::pair<int, int>, int> features;
	bool floors = false;
	B::WallHeight wall = [&](Vec3<int> p, int part)
	{
		auto it = walls.find({p.x, p.y, part});
		return it == walls.end() ? 0 : it->second;
	};
	auto feature = [&](Vec3<int> p)
	{
		auto it = features.find({p.x, p.y});
		return it == features.end() ? 0 : it->second;
	};
	auto floor = [&](Vec3<int>) { return floors; };
	// Stepping +x crosses the new tile's x-min wall, -y the old tile's y-min wall
	walls[{5, 5, 1}] = 30;
	check(B::wallBetween({4, 5, 0}, {5, 5, 0}, 0, wall) == 30, "wall stepping +x");
	walls.clear();
	walls[{4, 5, 2}] = 12;
	check(B::wallBetween({4, 5, 0}, {4, 4, 0}, 0, wall) == 12, "wall stepping -y");
	check(B::wallBetween({4, 4, 0}, {4, 5, 0}, 0, wall) == 12, "the same wall stepping +y");
	check(B::wallBetween({4, 5, 0}, {5, 5, 0}, 0, wall) == 0, "not stepping +x");
	walls.clear();

	const Vec3<int> from = {0, 5, 0}, to = {5, 5, 0};
	check(B::coverFrom(from, to, wall, feature, floor) == 0, "open ground: no cover");
	walls[{5, 5, 1}] = 30;
	check(B::coverFrom(from, to, wall, feature, floor) == 30, "a wall right before the tile");
	walls.clear();
	features[{4, 5}] = 20;
	check(B::coverFrom(from, to, wall, feature, floor) == 20, "a feature next to the tile");
	features[{4, 5}] = 7;
	check(B::coverFrom(from, to, wall, feature, floor) == 0, "a feature below 8 is no cover");
	features.clear();
	walls[{2, 5, 1}] = 39;
	check(B::coverFrom(from, to, wall, feature, floor) == -1, "a full wall far off hides it");
	walls[{2, 5, 1}] = 20;
	check(B::coverFrom(from, to, wall, feature, floor) == 0, "a low wall far off is no cover");
	walls.clear();
	floors = true;
	check(B::coverFrom({0, 5, 1}, to, wall, feature, floor) == -1, "a floor between levels");

	check(B::coverScore(20, 32, 2, 3, 1, false) == 40 + 90 + 6 + 56, "cover score");
	check(B::coverScore(35, 32, 2, 3, 1, false) == 78 + 90 + 6 + 56,
	      "cover above the unit's height counts 39");
	check(B::coverScore(20, 32, 2, 3, 1, true) == (40 + 90 + 6 + 56) * 130 / 100,
	      "the tile held gets 30%");
	check(B::coverScore(0, 32, 0, 3, 0, false) == 0, "an exposed tile scores 0");
}

void checkHazard()
{
	const unsigned all = 15;
	check(B::hazardDanger(BattleHazardMap::make(BattleHazard::KIND_SMOKE, 36), all) == 3,
	      "smoke / 12");
	check(B::hazardDanger(BattleHazardMap::make(BattleHazard::KIND_ALIEN_GAS, 6), all) == 2,
	      "gas / 3");
	check(B::hazardDanger(BattleHazardMap::make(BattleHazard::KIND_ALIEN_GAS, 6), 1) == 0,
	      "harmless gas");
	check(B::hazardDanger(BattleHazardMap::make(BattleHazard::KIND_FIRE, 10), all) ==
	          BattleHazardMap::fireIntensity(10) / 2,
	      "fire intensity / 2");
}

void checkChoices()
{
	B::FireLine line;
	line.enemies = 1;
	line.sum = 100;
	check(B::fireLineAllows(0, line), "safe fires with no friend in the way");
	line.friends = 1;
	line.sum = 0;
	check(!B::fireLineAllows(0, line), "safe holds with a friend in the way");
	check(B::fireLineAllows(1, line), "cautious fires when the sum is 0");
	line.friends = 2;
	line.sum = -100;
	check(!B::fireLineAllows(1, line) && B::fireLineAllows(2, line),
	      "two friends stop cautious, not aggressive");
	line.friends = 3;
	line.sum = -200;
	check(!B::fireLineAllows(2, line), "three friends stop aggressive");

	check(B::targetScore(1000, false, false, false, false, false) == 1000, "target score");
	check(B::targetScore(1000, true, false, false, true, false) == 1560,
	      "bonuses for a unit targeting it and the current target");
	check(B::targetScore(1000, false, false, false, false, true) == 1750, "the order's target");

	check(B::coverWorthIt(20, 5, 0) && !B::coverWorthIt(20, 5, 1), "cover worth it");

	check(B::reactionChoice(0, true, true, 50, 10, 10) == 2, "safe moves");
	check(B::reactionChoice(0, true, false, 50, 10, 10) == 0, "safe without cover does nothing");
	check(B::reactionChoice(1, true, true, 10, 8, 4) == 2,
	      "cautious moves when it cannot afford both");
	check(B::reactionChoice(1, true, true, 20, 8, 4) == 1, "cautious fires when it can");
	check(B::reactionChoice(1, false, true, 20, 8, 4) == 2, "cautious moves when it cannot fire");
	check(B::reactionChoice(2, false, true, 20, 8, 4) == 0, "aggressive never moves");
	check(B::reactionChoice(2, true, true, 20, 8, 4) == 1, "aggressive fires");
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

// Two aliens in a row from a soldier, 3 and 6 tiles away in sight of it, with a cover tile for
// the soldier to go to in turn-based play. Not every battle map has such a spot
bool placeAliens(sp<GameState> state, sp<BattleUnit> &soldier, sp<BattleUnit> near,
                 sp<BattleUnit> far)
{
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
		for (int dir : {1, -1})
		{
			const Vec3<int> a = {p.x + 3 * dir, p.y, p.z}, b = {p.x + 6 * dir, p.y, p.z};
			if (placed || !open(*state, a) || !open(*state, b))
			{
				continue;
			}
			near->setPosition(*state, Vec3<float>(a) + Vec3<float>{0.5f, 0.5f, 0.0f});
			far->setPosition(*state, Vec3<float>(b) + Vec3<float>{0.5f, 0.5f, 0.0f});
			if (!s.hasLineToUnit(near, true) || !s.hasLineToUnit(far, true))
			{
				continue;
			}
			// One with a cover tile to go to in turn-based play
			near->facing = {-dir, 0};
			far->facing = {-dir, 0};
			battle.mode = Battle::Mode::TurnBased;
			battle.visibleUnits[s.owner] = {{state.get(), near->id}, {state.get(), far->id}};
			const auto cover = B::findCoverTile(*state, s);
			battle.mode = Battle::Mode::RealTime;
			if (cover.z >= 0 && cover != (Vec3<int>)s.position)
			{
				soldier = e.second;
				placed = true;
			}
		}
	}
	return placed;
}

void checkBattle()
{
	// The first seeded map with a spot for the aliens
	sp<GameState> state;
	sp<BattleUnit> soldier, near, far;
	bool placed = false;
	for (uint64_t seed = 1; seed <= 10 && !placed; seed++)
	{
		state = startBattle(seed);
		soldier = unitOf(*state, state->getPlayer(), 0);
		near = unitOf(*state, state->getAliens(), 0);
		far = unitOf(*state, state->getAliens(), 1);
		placed = placeAliens(state, soldier, near, far);
	}
	check(placed, "two aliens placed in sight of a soldier with a cover tile");
	if (!placed)
	{
		return;
	}
	auto &battle = *state->current_battle;
	setUp(*soldier);
	battle.visibleUnits[soldier->owner].clear();
	soldier->targetUnit.clear();
	soldier->focusUnit.clear();
	soldier->visibleUnits.clear();
	check(B::findCoverTile(*state, *soldier).z < 0, "no cover tile without a known enemy");
	check(!B::chooseTarget(*state, *soldier), "no target without a seen enemy");

	battle.visibleUnits[soldier->owner].insert({state.get(), near->id});
	battle.visibleUnits[soldier->owner].insert({state.get(), far->id});
	auto target = B::chooseTarget(*state, *soldier);
	check(target == near, "the nearer alien is the target");
	check(soldier->getLowMoraleTarget(*state) == target, "units in a state use the same choice");
	soldier->targetUnit = {state.get(), far->id};
	check(B::chooseTarget(*state, *soldier) == far,
	      "the current target 3 tiles further keeps its 30% bonus");
	soldier->targetUnit.clear();

	// The cover tile: in the window, with cover, free
	auto cover = B::findCoverTile(*state, *soldier);
	if (cover.z >= 0)
	{
		const Vec3<int> p = soldier->position;
		check(std::abs(cover.x - p.x) <= 4 && std::abs(cover.y - p.y) <= 4 && cover.z == p.z,
		      "the cover tile is in the 9 x 9 window");
		check(B::tileHasCover(*state, cover), "the cover tile has cover");
	}

	// Real time: a cautious unit standing still stays; a safe one in contact goes to cover and
	// holds it 4 steps
	soldier->visibleUnits.insert({state.get(), near->id});
	soldier->coverStepTicks = 0;
	check(B::positioningDue(*state, *soldier), "the positioning step is due");
	check(soldier->missions.empty() || soldier->coverTimer == 0,
	      "a cautious unit standing still does not move to cover");
	soldier->behavior_mode = BattleUnit::BehaviorMode::Evasive;
	soldier->coverStepTicks = 0;
	B::positioningDue(*state, *soldier);
	if (soldier->coverTarget.z >= 0 && soldier->coverTarget != (Vec3<int>)soldier->position)
	{
		bool toCover = false;
		for (auto &m : soldier->missions)
		{
			toCover = toCover || (m->type == BattleUnitMission::Type::GotoLocation &&
			                      m->targetLocation == soldier->coverTarget);
		}
		check(toCover && soldier->coverTimer == 4, "a safe unit goes to cover and holds 4 steps");
	}
	check(!B::positioningDue(*state, *soldier), "the next step comes 18 original ticks later");
	soldier->missions.clear();
	soldier->coverTimer = 0;
	setUp(*soldier);

	// Turn-based panic: the unit goes to that tile, else its turn is over
	battle.mode = Battle::Mode::TurnBased;
	battle.currentActiveOrganisation = soldier->owner;
	soldier->agent->modified_stats.time_units = soldier->agent->current_stats.time_units;
	soldier->setMoraleState(*state, MoraleState::Panic);
	cover = B::findCoverTile(*state, *soldier);
	soldier->actLowMoraleTurnBased(*state);
	bool going = false;
	for (auto &m : soldier->missions)
	{
		going = going || (m->type == BattleUnitMission::Type::GotoLocation &&
		                  m->targetLocation == soldier->coverTarget);
	}
	check(cover.z >= 0 && going && soldier->coverTarget == cover,
	      "a panicked unit runs to the cover tile");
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

	checkDistances();
	checkLine();
	checkCover();
	checkHazard();
	checkChoices();
	checkBattle();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_behaviour passed");
	return EXIT_SUCCESS;
}
