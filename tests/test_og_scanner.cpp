// The motion scanner, as in the original (doc/battle-rules-spec.md 11.2)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include <cmath>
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

sp<GameState> prepare()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->current_battle = mksp<Battle>();
	state->current_battle->mode = Battle::Mode::TurnBased;
	state->current_battle->currentActiveOrganisation = state->getPlayer();
	state->current_battle->currentPlayer = state->getPlayer();
	return state;
}

// A soldier with fixed stats in a battle of its own, holding the given weapon in the right hand
struct Soldier
{
	sp<BattleUnit> unit;
	sp<Agent> agent;
	sp<AEquipment> weapon;
};

Soldier makeSoldier(GameState &state, const UString &weaponId, const UString &ammoId)
{
	Soldier s;
	auto agentRef =
	    state.agent_generator.createAgent(state, state.getPlayer(), AgentType::Role::Soldier);
	s.agent = agentRef;
	while (!s.agent->equipment.empty())
	{
		s.agent->removeEquipment(state, s.agent->equipment.front());
	}
	s.agent->current_stats.accuracy = 60;
	s.agent->current_stats.health = 40;
	s.agent->modified_stats = s.agent->current_stats;

	s.unit = mksp<BattleUnit>();
	s.unit->id = BattleUnit::generateObjectID(state);
	state.current_battle->units[s.unit->id] = s.unit;
	s.unit->agent = agentRef;
	s.unit->init(state);
	for (auto part :
	     {BodyPart::Body, BodyPart::Legs, BodyPart::Helmet, BodyPart::LeftArm, BodyPart::RightArm})
	{
		s.unit->fatalWounds[part] = 0;
	}

	s.weapon =
	    s.agent->addEquipmentByType(state, {&state, weaponId}, EquipmentSlotType::RightHand, false);
	auto clip = mksp<AEquipment>();
	clip->type = {&state, ammoId};
	clip->ammo = clip->type->max_ammo;
	s.weapon->loadAmmo(state, clip);
	return s;
}

void checkTurnBased()
{
	auto state = prepare();
	auto a = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	auto b = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	auto c = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	a.unit->position = {30.5f, 30.5f, 1.0f};
	b.unit->position = {33.5f, 28.5f, 2.0f};
	c.unit->position = {33.5f, 28.5f, 0.0f};
	a.unit->tilesMoved = 0;
	b.unit->tilesMoved = 9;
	c.unit->tilesMoved = 25;
	auto grid = BattleScanner::getTurnBasedGrid(*state, {30, 30, 1});
	const int half = MOTION_SCANNER_GRID / 2;
	check(grid[(half - 2) * MOTION_SCANNER_GRID + half + 3] == 14,
	      "half the tiles moved per unit, summed per cell on any level, at most 14");
	c.unit->tilesMoved = 0;
	grid = BattleScanner::getTurnBasedGrid(*state, {30, 30, 1});
	check(grid[(half - 2) * MOTION_SCANNER_GRID + half + 3] == 4, "nine tiles show as 4");
	check(grid[half * MOTION_SCANNER_GRID + half] == 0, "a unit that did not move shows nothing");
	b.unit->position = {51.5f, 30.5f, 1.0f};
	b.unit->tilesMoved = 9;
	grid = BattleScanner::getTurnBasedGrid(*state, {30, 30, 1});
	int total = 0;
	for (auto v : grid)
	{
		total += v;
	}
	check(total == 0, "a unit 21 tiles away is out of range");
	state->current_battle = nullptr;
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

	checkTurnBased();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_scanner passed");
	return EXIT_SUCCESS;
}
