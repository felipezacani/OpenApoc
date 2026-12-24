// Throw range, as in the original (doc/battle-rules-spec.md 4)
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

void checkFormula()
{
	// Worked examples of the original's integer formula
	check(AEquipment::getThrowPower(60, 3) == 15, "strength 60, weight 3: power 15");
	check(AEquipment::getThrowRange(15) == 19, "power 15 throws 19 tiles");
	check(AEquipment::getThrowRise(15) == 5, "power 15 rises 5 levels");
	check(AEquipment::getThrowPower(100, 3) == 18, "strength 100, weight 3: power 18");
	check(AEquipment::getThrowRange(18) == 27, "power 18 throws 27 tiles");
	check(AEquipment::getThrowPower(20, 30) == 0, "too heavy to throw");
}

void checkHands()
{
	auto state = prepare();
	auto s = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	while (!s.agent->equipment.empty())
	{
		s.agent->removeEquipment(*state, s.agent->equipment.front());
	}
	s.agent->modified_stats.strength = 60;
	auto grenade =
	    s.agent->addEquipmentByType(*state, {state.get(), "AEQUIPMENTTYPE_MEGAPOL_AP_GRENADE"},
	                                EquipmentSlotType::RightHand, false);
	const int w = grenade->getWeight();
	check(grenade->getThrowPower(*s.unit) == AEquipment::getThrowPower(60, w),
	      "the right hand throws at full strength");
	s.unit->fatalWounds[BodyPart::RightArm] = 1;
	check(grenade->getThrowPower(*s.unit) == AEquipment::getThrowPower(15, w),
	      "a wounded throwing arm has a quarter of the strength");
	s.unit->fatalWounds[BodyPart::RightArm] = 0;
	s.agent->removeEquipment(*state, grenade);
	auto left =
	    s.agent->addEquipmentByType(*state, {state.get(), "AEQUIPMENTTYPE_MEGAPOL_AP_GRENADE"},
	                                EquipmentSlotType::LeftHand, false);
	check(left->getThrowPower(*s.unit) == AEquipment::getThrowPower(54, w),
	      "the left hand throws at 90% strength");
	state->current_battle = nullptr;
}

void checkAccuracy()
{
	auto state = prepare();
	auto s = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	while (!s.agent->equipment.empty())
	{
		s.agent->removeEquipment(*state, s.agent->equipment.front());
	}
	auto grenade =
	    s.agent->addEquipmentByType(*state, {state.get(), "AEQUIPMENTTYPE_MEGAPOL_AP_GRENADE"},
	                                EquipmentSlotType::RightHand, false);
	// Accuracy 60: the throw error is 2 x 40 x 0.8 standing still, 64
	check(grenade->getAccuracy(BodyState::Standing, MovementState::None, WeaponAimingMode::Snap,
	                           true) == 36,
	      "a standing throw has twice the miss figure (x0.8 standing still)");
	check(grenade->getAccuracy(BodyState::Kneeling, MovementState::None, WeaponAimingMode::Snap,
	                           true) == 48,
	      "kneeling is x0.8");
	s.agent->removeEquipment(*state, grenade);
	auto left =
	    s.agent->addEquipmentByType(*state, {state.get(), "AEQUIPMENTTYPE_MEGAPOL_AP_GRENADE"},
	                                EquipmentSlotType::LeftHand, false);
	check(left->getAccuracy(BodyState::Standing, MovementState::None, WeaponAimingMode::Snap,
	                        true) == 29,
	      "the left hand is x1.1");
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

	checkFormula();
	checkHands();
	checkAccuracy();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_throw passed");
	return EXIT_SUCCESS;
}
