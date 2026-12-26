#include "game/ui/arena/vehiclearenaview.h"
#include "framework/framework.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/shared/organisation.h"
#include "game/ui/general/mainmenu.h"
#include "game/ui/general/messagebox.h"
#include <glm/glm.hpp>
#include <limits>

namespace OpenApoc
{

namespace
{

// Still in the fight: not destroyed, downed or falling, and out in the arena
bool fighting(const Vehicle &v, const StateRef<City> &city)
{
	return !v.isDead() && !v.crashed && !v.falling && !v.sliding && v.tileObject && v.city == city;
}

} // namespace

VehicleArenaView::VehicleArenaView(sp<GameState> state, StateRef<Organisation> enemy,
                                   bool aiControlsPlayer)
    : CityView(state), state(state), enemy(enemy), aiControlsPlayer(aiControlsPlayer)
{
	// The city view starts paused: the arena fights straight away, and never stops for events
	setUpdateSpeed(CityUpdateSpeed::Speed1);
	arena = true;
}

VehicleArenaView::~VehicleArenaView() = default;

void VehicleArenaView::giveOrders()
{
	const auto &city = state->current_city;
	std::vector<sp<Vehicle>> playerSide, enemySide;
	for (auto &pair : state->vehicles)
	{
		auto &v = pair.second;
		if (!fighting(*v, city))
		{
			continue;
		}
		if (v->owner == state->getPlayer())
		{
			playerSide.push_back(v);
		}
		else if (v->owner == enemy)
		{
			enemySide.push_back(v);
		}
	}

	if (playerSide.empty() || enemySide.empty())
	{
		finished = true;
		UString message = playerSide.empty()
		                      ? (enemySide.empty() ? "No vehicle is left." : "The enemy side wins.")
		                      : "The player side wins.";
		fw().stageQueueCommand(
		    {StageCmd::Command::PUSH,
		     mksp<MessageBox>(
		         "Vehicle arena", message, MessageBox::ButtonOptions::Ok, []
		         { fw().stageQueueCommand({StageCmd::Command::REPLACEALL, mksp<MainMenu>()}); })});
		return;
	}

	// A vehicle without a live target attacks the nearest enemy
	auto order = [this, &city](const sp<Vehicle> &v, const std::vector<sp<Vehicle>> &targets)
	{
		for (auto &m : v->missions)
		{
			if (m.type != VehicleMission::MissionType::AttackVehicle)
			{
				continue;
			}
			auto it = state->vehicles.find(m.targetVehicle.id);
			if (it != state->vehicles.end() && fighting(*it->second, city))
			{
				return;
			}
		}
		sp<Vehicle> nearest;
		float nearestDistance = std::numeric_limits<float>::max();
		for (auto &t : targets)
		{
			const float distance = glm::length(t->position - v->position);
			if (distance < nearestDistance)
			{
				nearestDistance = distance;
				nearest = t;
			}
		}
		v->setMission(*state, VehicleMission::attackVehicle(*state, *v, {state.get(), nearest}));
	};
	if (aiControlsPlayer)
	{
		for (auto &v : playerSide)
		{
			order(v, enemySide);
		}
	}
	for (auto &v : enemySide)
	{
		order(v, playerSide);
	}
}

void VehicleArenaView::update()
{
	CityView::update();
	if (!finished)
	{
		giveOrders();
	}
}

} // namespace OpenApoc
