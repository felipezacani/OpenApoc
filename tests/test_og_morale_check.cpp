// The morale check: when a unit breaks, which state it enters and how it recovers, as in the
// original (doc/morale-spec.md section 3)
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

void reset(BattleUnit &u, int morale)
{
	u.moraleState = MoraleState::Normal;
	u.agent->modified_stats.morale = morale;
}

void checkRealTime()
{
	auto state = startBattle();
	auto unit = firstUnit(*state, state->getPlayer());
	auto &morale = unit->agent->modified_stats.morale;

	// Above 30 nothing happens; the check comes every 400 ticks
	reset(*unit, 31);
	for (int i = 0; i < 100; i++)
	{
		unit->checkMorale(*state, false);
	}
	check(unit->moraleState == MoraleState::Normal && morale == 31, "morale 31 never breaks");
	reset(*unit, 0);
	unit->moraleTicksAccumulated = 0;
	unit->updateMorale(*state, 399);
	check(unit->moraleState == MoraleState::Normal, "no check before 400 ticks");
	unit->updateMorale(*state, 1);
	check(unit->moraleState != MoraleState::Normal, "the check at 400 ticks breaks morale 0");
	check(morale == 0, "breaking adds no morale in real time");

	// The state roll at morale 0: random(9) >= 6 frozen, >= 3 berserk, >= 1 running, else panic
	std::map<MoraleState, int> count;
	const int trials = 4000;
	for (int i = 0; i < trials; i++)
	{
		reset(*unit, 0);
		unit->checkMorale(*state, false);
		count[unit->moraleState]++;
	}
	auto near = [&](MoraleState s, int tenths)
	{ return std::abs(count[s] - trials * tenths / 10) < trials / 25; };
	check(near(MoraleState::PanicFreeze, 4),
	      format("frozen 4 in 10 ({0})", count[MoraleState::PanicFreeze]));
	check(near(MoraleState::Berserk, 3),
	      format("berserk 3 in 10 ({0})", count[MoraleState::Berserk]));
	check(near(MoraleState::PanicRun, 2),
	      format("running 2 in 10 ({0})", count[MoraleState::PanicRun]));
	check(near(MoraleState::Panic, 1), format("panicked 1 in 10 ({0})", count[MoraleState::Panic]));

	// The chance to break is (31 - morale) / 31
	int broke = 0;
	for (int i = 0; i < trials; i++)
	{
		reset(*unit, 20);
		unit->checkMorale(*state, false);
		broke += unit->moraleState != MoraleState::Normal;
	}
	check(std::abs(broke - trials * 11 / 31) < trials / 25,
	      format("morale 20 breaks 11 in 31 ({0} of {1})", broke, trials));
	// At morale 9 or more the state is always 1
	for (int i = 0; i < 200; i++)
	{
		reset(*unit, 9);
		unit->checkMorale(*state, false);
		check(unit->moraleState == MoraleState::Normal || unit->moraleState == MoraleState::Panic,
		      "morale 9 only panics");
	}

	// In a state: +5 a check, back to normal above 30 with 20 more
	reset(*unit, 10);
	unit->moraleState = MoraleState::PanicRun;
	unit->checkMorale(*state, false);
	check(unit->moraleState == MoraleState::PanicRun && morale == 15, "a state gains 5 a check");
	morale = 26;
	unit->checkMorale(*state, false);
	check(unit->moraleState == MoraleState::Normal && morale == 51,
	      format("over 30 the state ends with 20 more ({0})", morale));

	// Berserk without a loaded weapon in hand becomes frozen
	for (auto slot : {EquipmentSlotType::LeftHand, EquipmentSlotType::RightHand})
	{
		while (auto e = unit->agent->getFirstItemInSlot(slot))
		{
			unit->agent->removeEquipment(*state, e);
		}
	}
	for (int i = 0; i < 500; i++)
	{
		reset(*unit, 0);
		unit->checkMorale(*state, false);
		check(unit->moraleState != MoraleState::Berserk, "no berserk without a weapon");
	}
}

void checkTurnBased()
{
	auto state = startBattle();
	auto unit = firstUnit(*state, state->getPlayer());
	auto &morale = unit->agent->modified_stats.morale;
	// The chance to break is (41 - morale) / 41, and morale +10 every time
	const int trials = 4000;
	int broke = 0;
	for (int i = 0; i < trials; i++)
	{
		reset(*unit, 30);
		unit->checkMorale(*state, true);
		broke += unit->moraleState != MoraleState::Normal;
		check(morale == 40, "a turn-based check adds 10");
	}
	check(std::abs(broke - trials * 11 / 41) < trials / 25,
	      format("morale 30 breaks 11 in 41 ({0} of {1})", broke, trials));
	// In a state: +20 a turn
	reset(*unit, 5);
	unit->moraleState = MoraleState::PanicFreeze;
	unit->checkMorale(*state, true);
	check(unit->moraleState == MoraleState::PanicFreeze && morale == 25, "a state gains 20 a turn");
	unit->checkMorale(*state, true);
	check(unit->moraleState == MoraleState::Normal && morale == 65,
	      format("over 30 the state ends with 20 more ({0})", morale));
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

	checkRealTime();
	checkTurnBased();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_morale_check passed");
	return EXIT_SUCCESS;
}
