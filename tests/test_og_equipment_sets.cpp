// Score-based equipment sets: one of ten rows at random for the weapon, the grenades and the
// equipment, and an empty row gives nothing (doc/extracted-data-spec.md section 4)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include <cmath>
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

bool isEquipment(const AEquipmentType *t)
{
	return t->type != AEquipmentType::Type::Weapon && t->type != AEquipmentType::Type::Ammo &&
	       t->type != AEquipmentType::Type::Grenade && t->type != AEquipmentType::Type::Armor;
}

// Chances in tenths: the number of rows of the original's table that are not empty for the tier
void checkSet(GameState &state, const UString &id, int grenadeRows, int equipmentRows)
{
	auto &set = state.equipment_sets[id];
	check(set->weapons.size() == 10 && set->grenades.size() == 10 && set->equipment.size() == 10,
	      format("{0}: rows {1} {2} {3}, expected 10 each", id, set->weapons.size(),
	             set->grenades.size(), set->equipment.size()));
	const int tries = 4000;
	int withGrenade = 0, withEquipment = 0, withWeapon = 0;
	for (int i = 0; i < tries; i++)
	{
		bool grenade = false, equipment = false, weapon = false;
		for (auto *t : set->generateEquipmentList(state))
		{
			grenade = grenade || t->type == AEquipmentType::Type::Grenade;
			weapon = weapon || t->type == AEquipmentType::Type::Weapon;
			equipment = equipment || isEquipment(t);
		}
		withGrenade += grenade ? 1 : 0;
		withEquipment += equipment ? 1 : 0;
		withWeapon += weapon ? 1 : 0;
	}
	const float grenadeChance = (float)withGrenade / tries;
	const float equipmentChance = (float)withEquipment / tries;
	check(withWeapon == tries,
	      format("{0}: {1} of {2} without a weapon", id, tries - withWeapon, tries));
	check(std::abs(grenadeChance - grenadeRows / 10.0f) < 0.04f,
	      format("{0}: grenades {1}, expected {2}", id, grenadeChance, grenadeRows / 10.0f));
	check(std::abs(equipmentChance - equipmentRows / 10.0f) < 0.04f,
	      format("{0}: equipment {1}, expected {2}", id, equipmentChance, equipmentRows / 10.0f));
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
	const UString commonName = config().getString("common");
	const UString gamestateName = config().getString("gamestate");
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

	// Alien tiers 0, 1 and 4; human tiers 0 and 8 (sets are numbered from 1)
	checkSet(*state, "EQUIPMENTSET_ALIEN_1", 0, 0);
	checkSet(*state, "EQUIPMENTSET_ALIEN_2", 3, 0);
	checkSet(*state, "EQUIPMENTSET_ALIEN_5", 10, 7);
	checkSet(*state, "EQUIPMENTSET_HUMAN_1", 3, 0);
	checkSet(*state, "EQUIPMENTSET_HUMAN_9", 8, 2);

	// A cell with a clip type and a count of 0 gives the gun and no clip, as in the original:
	// human tier 4, row 10
	int zeroCount = 0;
	for (auto &es : state->equipment_sets)
	{
		for (size_t row = 0; row < es.second->weapons.size(); row++)
		{
			auto &w = es.second->weapons[row];
			if (w.clip && w.clip_amount == 0)
			{
				zeroCount++;
				LogInfo("{0} row {1}: {2} with no {3}", es.first, row, w.weapon.id, w.clip.id);
			}
		}
	}
	check(zeroCount == 1 && state->equipment_sets["EQUIPMENTSET_HUMAN_5"]->weapons[9].clip &&
	          state->equipment_sets["EQUIPMENTSET_HUMAN_5"]->weapons[9].clip_amount == 0,
	      format("{0} cells with a clip type and no clips, expected human tier 4 row 10 only",
	             zeroCount));

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_equipment_sets passed");
	return EXIT_SUCCESS;
}
