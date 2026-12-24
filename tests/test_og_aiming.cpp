// Aiming error terms, as in the original (doc/battle-rules-spec.md 1)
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

void checkInjury()
{
	auto state = prepare();
	auto s = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	const int payloadAccuracy = s.weapon->getPayloadType()->accuracy;

	for (int health : {40, 20, 10})
	{
		s.agent->modified_stats.health = health;
		// Standing still: the skill term is x0.8 (spec 1)
		const int got =
		    s.weapon->getAccuracy(BodyState::Standing, MovementState::None, WeaponAimingMode::Snap);
		const float skill = (100.0f - 60.0f) * 0.8f;
		const float weapon = (100.0f - payloadAccuracy) / 2.0f;
		const float injury = (40.0f - health) * 100.0f / 40.0f;
		const int want =
		    std::max(0, (int)(100.0f - sqrtf(skill * skill + weapon * weapon + injury * injury)));
		check(std::abs(got - want) <= 1,
		      format("accuracy at health {0}/40 is {1}, the original's {2}", health, got, want));
	}
	// At a quarter health the injury term is 75 (0.75), not 300: some accuracy is left
	s.agent->modified_stats.health = 10;
	check(s.weapon->getAccuracy(BodyState::Standing, MovementState::None, WeaponAimingMode::Snap) >
	          0,
	      "a soldier at a quarter health still has some accuracy");
	state->current_battle = nullptr;
}

// The original's accuracy for a unit at full health, with the skill term multiplied by factor
int expected(const Soldier &s, float factor, float extra = 0.0f)
{
	const float skill = (100.0f - s.agent->modified_stats.accuracy) * factor;
	const float weapon = (100.0f - s.weapon->getPayloadType()->accuracy) / 2.0f;
	return std::max(0, (int)(100.0f - sqrtf(skill * skill + weapon * weapon + extra * extra)));
}

// Walking at full pace counts like running; crawling is x1.0 (spec 1)
void checkMoving()
{
	auto state = prepare();
	auto s = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	auto acc = [&](BodyState b, MovementState m)
	{ return s.weapon->getAccuracy(b, m, WeaponAimingMode::Snap); };
	check(std::abs(acc(BodyState::Standing, MovementState::Normal) - expected(s, 1.25f)) <= 1,
	      "walking is x1.25");
	check(std::abs(acc(BodyState::Standing, MovementState::Running) - expected(s, 1.25f)) <= 1,
	      "running is x1.25");
	check(std::abs(acc(BodyState::Prone, MovementState::Normal) - expected(s, 1.0f * 0.6f)) <= 1,
	      "crawling is x1.0 (and x0.6 prone)");
	check(std::abs(acc(BodyState::Standing, MovementState::None) - expected(s, 0.8f)) <= 1,
	      "standing still is x0.8");
	state->current_battle = nullptr;
}

// Both hands full and either item big: x1.4 (spec 1)
void checkBigItem()
{
	auto state = prepare();
	auto s = makeSoldier(*state, "AEQUIPMENTTYPE_MEGAPOL_LAWPISTOL",
	                     "AEQUIPMENTTYPE_MEGAPOL_LAWPISTOL_CLIP");
	const int alone =
	    s.weapon->getAccuracy(BodyState::Standing, MovementState::None, WeaponAimingMode::Snap);
	s.agent->addEquipmentByType(*state, {state.get(), "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN"},
	                            EquipmentSlotType::LeftHand, false);
	const int withBig =
	    s.weapon->getAccuracy(BodyState::Standing, MovementState::None, WeaponAimingMode::Snap);
	check(std::abs(alone - expected(s, 0.8f)) <= 1, "a pistol alone has no big-item penalty");
	check(std::abs(withBig - expected(s, 0.8f * 1.4f)) <= 1,
	      "a big gun in the other hand makes the pistol x1.4");
	state->current_battle = nullptr;
}

// A brainsucker on the firer adds 1000 (spec 1)
void checkBrainsucker()
{
	auto state = prepare();
	auto s = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	auto other = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                         "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	s.unit->brainSucker = {state.get(), other.unit->id};
	check(s.weapon->getAccuracy(BodyState::Standing, MovementState::None, WeaponAimingMode::Snap) ==
	          expected(s, 0.8f, 1000.0f),
	      "a brainsucker on the head ruins the aim");
	state->current_battle = nullptr;
}

// Wounds count for humanoid kinds only, in the firing arm (spec 1)
void checkWounds()
{
	auto state = prepare();
	auto s = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	auto acc = [&]()
	{
		return s.weapon->getAccuracy(BodyState::Standing, MovementState::None,
		                             WeaponAimingMode::Snap);
	};
	s.unit->fatalWounds[BodyPart::Legs] = 2;
	check(acc() == expected(s, 0.8f), "a leg wound does not spoil the aim");
	s.unit->fatalWounds[BodyPart::RightArm] = 1;
	check(std::abs(acc() - expected(s, 0.8f, 150.0f)) <= 1, "a wound in the firing arm adds 150");
	state->current_battle = nullptr;
}

// A cloaking field in hand cloaks at once (spec 11)
void checkCloak()
{
	auto state = prepare();
	auto s = makeSoldier(*state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	s.unit->updateCloak(*state, 1);
	check(!s.unit->isCloaked(), "no cloak without a cloaking field");
	s.agent->addEquipmentByType(*state, {state.get(), "AEQUIPMENTTYPE_PERSONAL_CLOAKING_FIELD"},
	                            EquipmentSlotType::LeftHand, false);
	s.unit->updateCloak(*state, 1);
	check(s.unit->isCloaked(), "a cloaking field in hand cloaks at once");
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

	checkInjury();
	checkMoving();
	checkBigItem();
	checkBrainsucker();
	checkWounds();
	checkCloak();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_aiming passed");
	return EXIT_SUCCESS;
}
