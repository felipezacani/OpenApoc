// The battle screen's "Review briefing" shows the battle's briefing again, with one OK button, as
// the original does (doc/briefings-and-front-end-spec.md section 1)
#include "forms/form.h"
#include "forms/graphicbutton.h"
#include "forms/label.h"
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/ui/battle/battlebriefing.h"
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

sp<GameState> loadState()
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
	return state;
}

std::list<StateRef<Agent>> soldiers(GameState &state)
{
	std::list<StateRef<Agent>> agents;
	for (auto &a : state.agents)
	{
		if (a.second->owner == state.getPlayer() &&
		    a.second->type->role == AgentType::Role::Soldier)
		{
			agents.emplace_back(&state, a.first);
		}
	}
	return agents;
}

StateRef<Vehicle> craft(GameState &state)
{
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getPlayer())
		{
			return {&state, v.first};
		}
	}
	return {};
}

// Starts a battle at the building against the opponent, then checks that the review shows the
// briefing the battle started with
void checkReview(const UString &what, const UString &cityId, const UString &functionId,
                 bool ownBase, bool raid, int expected)
{
	auto state = loadState();
	StateRef<Building> building;
	for (auto &b : state->cities[cityId]->buildings)
	{
		if (building || !b->battle_map)
		{
			continue;
		}
		if (ownBase ? (b->base && b->owner == state->getPlayer())
		            : (!b->base && b->owner != state->getPlayer() &&
		               (functionId.empty() || b->function.id == functionId)))
		{
			building = b;
		}
	}
	if (!building)
	{
		LogError("No building for {0}", what);
		exit(EXIT_FAILURE);
	}
	auto agents = soldiers(*state);
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 2}};
	const int guards = 2, civilians = 0;
	auto opponent = raid ? building->owner : state->getAliens();
	// What the battle-start briefing chooses, given what the city screens pass to it
	const int start = BattleBriefing::chooseBriefing(*state, opponent, building.id, true, raid);
	check(start == expected, format("{0}: briefing {1}, expected {2}", what, start, expected));
	Battle::beginBattle(*state, false, opponent, agents, raid ? nullptr : &aliens, &guards,
	                    &civilians, ownBase ? StateRef<Vehicle>() : craft(*state), building);
	if (!state->current_battle)
	{
		LogError("The battle for {0} did not start", what);
		exit(EXIT_FAILURE);
	}
	Battle::enterBattle(*state);
	check(BattleBriefing::currentBriefing(*state) == start,
	      format("{0}: review shows briefing {1}, expected {2}", what,
	             BattleBriefing::currentBriefing(*state), start));

	auto review = mksp<BattleBriefing>(state);
	auto form = review->getForm();
	check(form->findControl("BUTTON_OK")->isVisible(), format("{0}: OK button shown", what));
	check(!form->findControl("BUTTON_REAL_TIME")->isVisible() &&
	          !form->findControl("BUTTON_TURN_BASED")->isVisible(),
	      format("{0}: no start buttons", what));
	check(form->findControlTyped<Label>("TEXT_BRIEFING")->getText() == state->briefingTexts[start],
	      format("{0}: briefing text shown", what));
	check(form->findControlTyped<Label>("TITLE")->getText() == state->briefingTitles[start],
	      format("{0}: briefing title shown", what));
	if (ownBase)
	{
		check(form->findControlTyped<Label>("TEXT_BASE")->getText() == building->base->name,
		      format("{0}: base name shown", what));
	}
	const auto date = format("{0}  {1}", state->gameTimeBeforeBattle.getLongDateString(),
	                         state->gameTimeBeforeBattle.getShortTimeString());
	check(form->findControlTyped<Label>("TEXT_DATE")->getText() == date,
	      format("{0}: the date the battle started", what));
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

	checkReview("investigation", "CITYMAP_HUMAN", "", false, false, 0);
	checkReview("raid", "CITYMAP_HUMAN", "", false, true, 1);
	checkReview("Food Chamber", "CITYMAP_ALIEN", "BUILDINGFUNCTION_FOOD_CHAMBER", false, false, 7);
	checkReview("base defence", "CITYMAP_HUMAN", "", true, false, 3);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_review_briefing passed");
	return EXIT_SUCCESS;
}
