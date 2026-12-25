#pragma once

#include "framework/stage.h"
#include "game/state/stateobject.h"
#include "library/sp.h"
#include <future>

namespace OpenApoc
{

class GameState;
class GameTime;
class Organisation;
class Form;

class BattleBriefing : public Stage
{
  private:
	sp<Form> menuform;
	std::shared_future<void> loading_task;

	sp<GameState> state;
	// Opened from the battle screen's "Review briefing": one OK button, no loading
	bool review = false;

	void fill(int briefing, const UString &baseName, const GameTime &time);

  public:
	BattleBriefing(sp<GameState> state, StateRef<Organisation> targetOrg, UString location,
	               bool isBuilding, bool isRaid, std::shared_future<void> loadingTask);
	// The briefing of the battle in progress, as the battle screen's "Review briefing" shows it
	// (doc/briefings-and-front-end-spec.md 1)
	explicit BattleBriefing(sp<GameState> state);
	// The original's briefing index for a battle (doc/briefings-and-front-end-spec.md 1)
	static int chooseBriefing(GameState &state, StateRef<Organisation> targetOrg,
	                          const UString &location, bool isBuilding, bool isRaid);
	// The briefing index of the battle in progress
	static int currentBriefing(GameState &state);
	sp<Form> getForm() const { return menuform; }
	// Stage control
	void begin() override;
	void pause() override;
	void resume() override;
	void finish() override;
	void eventOccurred(Event *e) override;
	void update() override;
	void render() override;
	bool isTransition() override;
};

}; // namespace OpenApoc
