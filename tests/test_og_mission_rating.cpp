// The end-of-battle rating, as in the original (doc/battle-end-spec.md section 5)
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
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

BattleScore makeScore(int combat, int casualties)
{
	BattleScore score;
	score.combatRating = combat;
	score.casualtyPenalty = casualties;
	score.ratingBest = 90;
	score.ratingWorst = {{{}, -40}};
	return score;
}

void checkRating(int combat, int casualties, int total, const UString &rating)
{
	auto score = makeScore(combat, casualties);
	check(score.getTotal() == total, format("total {0} for combat {1}, casualties {2} (got {3})",
	                                        total, combat, casualties, score.getTotal()));
	check(score.getText() == rating,
	      format("rating {0} for a total of {1} (got {2})", rating, total, score.getText()));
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
	auto commonName = config().getString("common");
	auto gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}
	Framework fw("OpenApoc", false);

	// Thresholds: the worst side's stake / 2, 1, best / 3 + 1, best / 3 x 2 + 1; the leadership
	// bonus is never negative
	checkRating(0, -40, -40, "Very Poor");
	checkRating(0, -10, -10, "Poor");
	checkRating(10, 0, 20, "Average");
	checkRating(25, 0, 50, "Good");
	checkRating(40, 0, 80, "Very Good");
	checkRating(50, -40, 10, "Average");

	// The stakes are counted when the battle is entered
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		return EXIT_FAILURE;
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	StateRef<Building> building;
	for (auto &b : state->cities["CITYMAP_HUMAN"]->buildings)
	{
		if (!b->base && b->battle_map && !building)
		{
			building = b;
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
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 3}};
	const int none = 0;
	Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &none, &none, craft,
	                    building);
	Battle::enterBattle(*state);
	auto &score = state->current_battle->score;
	const int anthropod = StateRef<AgentType>(state.get(), "AGENTTYPE_ANTHROPOD")->score;
	check(score.ratingBest >= 2 * 3 * anthropod,
	      format("the best score counts twice the aliens' value ({0})", score.ratingBest));
	check(score.ratingWorst[state->getAliens()] <= -3 * anthropod,
	      format("the aliens' stake is at least their value ({0})",
	             score.ratingWorst[state->getAliens()]));
	state->current_battle.reset();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_mission_rating success");
	return EXIT_SUCCESS;
}
