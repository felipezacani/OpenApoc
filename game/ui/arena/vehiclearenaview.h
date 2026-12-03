#pragma once

#include "game/state/stateobject.h"
#include "game/ui/tileview/cityview.h"

namespace OpenApoc
{

class Organisation;

// The city view of the vehicle arena: every vehicle keeps attacking the nearest enemy until one
// side has no vehicle left flying or driving, then the arena ends
class VehicleArenaView : public CityView
{
  private:
	sp<GameState> state;
	StateRef<Organisation> enemy;
	bool aiControlsPlayer;
	bool finished = false;

	void giveOrders();

  public:
	VehicleArenaView(sp<GameState> state, StateRef<Organisation> enemy, bool aiControlsPlayer);
	~VehicleArenaView() override;

	void update() override;
};

} // namespace OpenApoc
