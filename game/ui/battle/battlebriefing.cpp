#include "game/ui/battle/battlebriefing.h"
#include "forms/form.h"
#include "forms/graphic.h"
#include "forms/graphicbutton.h"
#include "forms/label.h"
#include "forms/ui.h"
#include "framework/data.h"
#include "framework/event.h"
#include "framework/framework.h"
#include "framework/keycodes.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/gamestate.h"
#include "game/ui/battle/battleprestart.h"
#include "game/ui/tileview/battleview.h"

namespace OpenApoc
{

namespace
{
// The original's briefing pictures by briefing index (doc/briefings-and-front-end-spec.md 1)
const std::vector<UString> briefingPictures = {
    "brief",   "brief2",  "brief4",  "brief4",  "brief5",  "alienm6", "alienm10", "alienm4",
    "alienm1", "alienm9", "alienm8", "alienm3", "alienm2", "alienm7", "alienm5",  "alienm1",
    "alienm5", "alienm1", "alienm5", "brief2",  "brief3",  "brief4",  "brief4"};
// The alien building functions in the original's order: briefing 5 + function
const std::vector<UString> alienFunctions = {
    "Incubator Chamber",   "Spawning Chamber",        "Food Chamber", "Megapod Chamber",
    "Sleeping Chamber",    "Organic Factory",         "Alien Farm",   "Control Chamber",
    "Maintenance Factory", "Dimension Gate Generator"};
constexpr int BRIEFING_INVESTIGATION = 0;
constexpr int BRIEFING_RAID = 1;
constexpr int BRIEFING_ALIEN_BASE_ATTACK = 2;
constexpr int BRIEFING_ALIEN_LAST_BASE_ATTACK = 3;
constexpr int BRIEFING_ALIEN_BUILDING = 5;
constexpr int BRIEFING_UFO = 20;
constexpr int BRIEFING_HOSTILE_BASE_ATTACK = 21;
constexpr int BRIEFING_HOSTILE_LAST_BASE_ATTACK = 22;

// Base attacks name the base
UString baseNameFor(GameState &state, int briefing, const UString &location)
{
	if (briefing != BRIEFING_ALIEN_BASE_ATTACK && briefing != BRIEFING_ALIEN_LAST_BASE_ATTACK &&
	    briefing != BRIEFING_HOSTILE_BASE_ATTACK && briefing != BRIEFING_HOSTILE_LAST_BASE_ATTACK)
	{
		return "";
	}
	auto building = StateRef<Building>(&state, location);
	return building->base ? building->base->name : UString();
}
} // namespace

int BattleBriefing::chooseBriefing(GameState &state, StateRef<Organisation> targetOrg,
                                   const UString &location, bool isBuilding, bool isRaid)
{
	if (!isBuilding)
	{
		return BRIEFING_UFO;
	}
	auto building = StateRef<Building>(&state, location);
	if (building->base && building->owner == state.getPlayer())
	{
		const bool lastBase = state.player_bases.size() == 1;
		if (targetOrg == state.getAliens())
		{
			return lastBase ? BRIEFING_ALIEN_LAST_BASE_ATTACK : BRIEFING_ALIEN_BASE_ATTACK;
		}
		return lastBase ? BRIEFING_HOSTILE_LAST_BASE_ATTACK : BRIEFING_HOSTILE_BASE_ATTACK;
	}
	if (building->city.id == "CITYMAP_ALIEN")
	{
		auto it = std::find(alienFunctions.begin(), alienFunctions.end(), building->function->name);
		if (it == alienFunctions.end())
		{
			LogWarning("Unknown alien building function \"{0}\"", building->function->name);
			return BRIEFING_ALIEN_BUILDING;
		}
		return BRIEFING_ALIEN_BUILDING + (int)(it - alienFunctions.begin());
	}
	return isRaid ? BRIEFING_RAID : BRIEFING_INVESTIGATION;
}

int BattleBriefing::currentBriefing(GameState &state)
{
	// The original keeps the index in the scenario; OpenApoc chooses it again from the battle.
	// Only a base defence needs the attacker: the Aliens if they take part, else the first other
	// side
	auto &battle = *state.current_battle;
	StateRef<Organisation> attacker;
	for (auto &o : battle.participants)
	{
		if (o == state.getPlayer() || o == state.getCivilian())
		{
			continue;
		}
		if (!attacker || o == state.getAliens())
		{
			attacker = o;
		}
	}
	const bool isBuilding = (bool)battle.mission_location_building;
	return chooseBriefing(state, attacker,
	                      isBuilding ? battle.mission_location_building.id : UString(), isBuilding,
	                      battle.mission_type == Battle::MissionType::RaidHumans);
}

BattleBriefing::BattleBriefing(sp<GameState> state, StateRef<Organisation> targetOrg,
                               UString location, bool isBuilding, bool isRaid,
                               std::shared_future<void> gameStateTask)
    : Stage(), menuform(ui().getForm("battle/briefing")), loading_task(std::move(gameStateTask)),
      state(state)
{
	const int briefing = chooseBriefing(*state, targetOrg, location, isBuilding, isRaid);
	fill(briefing, baseNameFor(*state, briefing, location), state->gameTime);

	menuform->findControlTyped<GraphicButton>("BUTTON_REAL_TIME")->setVisible(false);
	menuform->findControlTyped<GraphicButton>("BUTTON_TURN_BASED")->setVisible(false);

	menuform->findControlTyped<GraphicButton>("BUTTON_REAL_TIME")
	    ->addCallback(FormEventType::ButtonClick,
	                  [this](Event *)
	                  {
		                  this->state->current_battle->setMode(Battle::Mode::RealTime);
		                  fw().stageQueueCommand(
		                      {StageCmd::Command::REPLACEALL, mksp<BattlePreStart>(this->state)});
	                  });

	menuform->findControlTyped<GraphicButton>("BUTTON_TURN_BASED")
	    ->addCallback(FormEventType::ButtonClick,
	                  [this](Event *)
	                  {
		                  this->state->current_battle->setMode(Battle::Mode::TurnBased);
		                  fw().stageQueueCommand(
		                      {StageCmd::Command::REPLACEALL, mksp<BattlePreStart>(this->state)});
	                  });
}

BattleBriefing::BattleBriefing(sp<GameState> state)
    : Stage(), menuform(ui().getForm("battle/briefing")), state(state), review(true)
{
	// The date and time the battle was set up (the scenario's, in the original)
	const GameTime time =
	    state->gameTimeBeforeBattle.getTicks() != 0 ? state->gameTimeBeforeBattle : state->gameTime;
	const int briefing = currentBriefing(*state);
	auto &building = state->current_battle->mission_location_building;
	fill(briefing, baseNameFor(*state, briefing, building ? building.id : UString()), time);

	menuform->findControlTyped<GraphicButton>("BUTTON_REAL_TIME")->setVisible(false);
	menuform->findControlTyped<GraphicButton>("BUTTON_TURN_BASED")->setVisible(false);
	auto ok = menuform->findControlTyped<GraphicButton>("BUTTON_OK");
	ok->setVisible(true);
	ok->addCallback(FormEventType::ButtonClick,
	                [](Event *) { fw().stageQueueCommand({StageCmd::Command::POP}); });
}

void BattleBriefing::fill(int briefing, const UString &baseName, const GameTime &time)
{
	menuform->findControlTyped<Label>("TEXT_DATE")
	    ->setText(format("{0}  {1}", time.getLongDateString(), time.getShortTimeString()));

	menuform->findControlTyped<Graphic>("BRIEFING_IMAGE")
	    ->setImage(
	        fw().data->loadImage(format("xcom3/tacdata/{0}.pcx", briefingPictures[briefing])));
	if (briefing < (int)state->briefingTitles.size() && briefing < (int)state->briefingTexts.size())
	{
		menuform->findControlTyped<Label>("TITLE")->setText(state->briefingTitles[briefing]);
		menuform->findControlTyped<Label>("TEXT_BRIEFING")->setText(state->briefingTexts[briefing]);
	}
	else
	{
		LogWarning("No briefing {0} in the game data", briefing);
		menuform->findControlTyped<Label>("TITLE")->setText(tr("MISSION BRIEFING"));
	}
	// Base attacks name the base, and the text starts lower
	if (!baseName.empty())
	{
		menuform->findControlTyped<Label>("TEXT_BASE")->setText(baseName);
		auto text = menuform->findControlTyped<Label>("TEXT_BRIEFING");
		text->Location.y += 32;
	}
}

void BattleBriefing::begin() {}

void BattleBriefing::pause() {}

void BattleBriefing::resume() {}

void BattleBriefing::finish() {}

void BattleBriefing::eventOccurred(Event *e)
{
	menuform->eventOccured(e);
	if (review)
	{
		// The original's OK is bound to ENTER, and ESCAPE closes too
		if (e->type() == EVENT_KEY_DOWN &&
		    (e->keyboard().KeyCode == SDLK_RETURN || e->keyboard().KeyCode == SDLK_KP_ENTER ||
		     e->keyboard().KeyCode == SDLK_ESCAPE))
		{
			menuform->findControl("BUTTON_OK")->click();
		}
		return;
	}
	if (e->type() == EVENT_KEY_DOWN)
	{
		if (e->keyboard().KeyCode == SDLK_RETURN || e->keyboard().KeyCode == SDLK_KP_ENTER)
		{
			menuform->findControl("BUTTON_REAL_TIME")->click();
			return;
		}
		if (e->keyboard().KeyCode == SDLK_SPACE)
		{
			menuform->findControl("BUTTON_TURN_BASED")->click();
			return;
		}
	}
}

void BattleBriefing::update()
{
	menuform->update();
	if (review)
	{
		return;
	}

	auto status = this->loading_task.wait_for(std::chrono::seconds(0));
	switch (status)
	{
		case std::future_status::ready:
		{
			menuform->findControlTyped<GraphicButton>("BUTTON_REAL_TIME")->setVisible(true);
			menuform->findControlTyped<GraphicButton>("BUTTON_TURN_BASED")->setVisible(true);
		}
			return;
		default:
			// Not yet finished
			return;
	}
}

void BattleBriefing::render()
{
	menuform->render();
	// FIXME: Draw "loading" in the bottom ?
}

bool BattleBriefing::isTransition() { return false; }

}; // namespace OpenApoc
