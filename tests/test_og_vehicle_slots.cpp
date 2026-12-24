// An engine or weapon fits a slot of its type when it is no larger, wherever on the slot it is
// dropped, as in the original (doc/bases-spec.md, "Vehicle equipment")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "library/strings_format.h"
#include <iostream>

using namespace OpenApoc;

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
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		return EXIT_FAILURE;
	}

	// A weapon slot larger than some weapon
	int cases = 0;
	bool failed = false;
	for (auto &vt : state->vehicle_types)
	{
		for (auto &slot : vt.second->equipment_layout_slots)
		{
			if (slot.type != EquipmentSlotType::VehicleWeapon &&
			    slot.type != EquipmentSlotType::VehicleEngine)
			{
				continue;
			}
			for (auto &et : state->vehicle_equipment)
			{
				const auto size = et.second->equipscreen_size;
				const auto slotSize = slot.bounds.size();
				if (et.second->type != slot.type || size.x > slotSize.x || size.y > slotSize.y ||
				    size == slotSize)
				{
					continue;
				}
				auto v = mksp<Vehicle>();
				v->type = {state.get(), vt.first};
				StateRef<VEquipmentType> item{state.get(), et.first};
				// The slot's last cell
				const Vec2<int> corner = slot.bounds.p1 - Vec2<int>{1, 1};
				if (!v->canAddEquipment(corner, item))
				{
					LogError("FAILED: {0} dropped on the corner of a {1}x{2} slot of {3}", et.first,
					         slotSize.x, slotSize.y, vt.first);
					failed = true;
				}
				if (!v->canAddEquipment(slot.bounds.p0, item))
				{
					LogError("FAILED: {0} dropped on the origin of a slot of {1}", et.first,
					         vt.first);
					failed = true;
				}
				cases++;
			}
		}
	}
	if (cases == 0)
	{
		LogError("FAILED: no slot larger than an item of its type");
		failed = true;
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_vehicle_slots passed ({0} cases)", cases);
	return EXIT_SUCCESS;
}
