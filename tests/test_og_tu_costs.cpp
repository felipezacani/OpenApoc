// Time unit costs, as in the original (doc/battle-rules-spec.md 3)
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
	state->current_battle->mode = Battle::Mode::TurnBased;
	state->current_battle->currentActiveOrganisation = state->getPlayer();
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

// A soldier with the given TUs for the turn
Soldier withTU(GameState &state, int tu)
{
	auto s = makeSoldier(state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	s.agent->modified_stats.time_units = tu;
	s.unit->initialTU = tu;
	return s;
}

// Percentage costs are in quarter percent and at least 1 (spec 3.1, 3.2)
void checkPercentages()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	check(s.unit->getPickupCost() == 6, "pick-up is 10%");
	check(s.unit->getMedikitCost() == 22, "medikit is 37.5%");
	check(s.unit->getTeleporterCost() == 33, "teleporter is 55%");
	const int f = s.weapon->getPayloadType()->fire_delay / TICKS_MULTIPLIER;
	check(s.weapon->getFireCost(WeaponAimingMode::Aimed, 60) == std::max(1, 60 * 4 * f / 400),
	      "aimed shot is F%");
	check(s.weapon->getFireCost(WeaponAimingMode::Auto, 60) == std::max(1, 60 * f / 400),
	      "auto shot is F/4 %, in quarter percent");
	auto low = withTU(*state, 5);
	check(low.unit->getPickupCost() == 1, "a percentage cost is at least 1 TU");
	check(low.weapon->getFireCost(WeaponAimingMode::Auto, 5) >= 1, "a shot costs at least 1 TU");
	state->current_battle = nullptr;
}

// A throw costs 20% (spec 3.2)
void checkThrow()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	check(s.unit->getThrowCost() == 12, "a throw costs 20% of the turn's TUs");
	state->current_battle = nullptr;
}

// Each stance step costs 10% (spec 3.3)
void checkStance()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	check(s.unit->getBodyStateChangeCost(BodyState::Standing, BodyState::Kneeling) == 6,
	      "kneeling costs 10%");
	check(s.unit->getBodyStateChangeCost(BodyState::Kneeling, BodyState::Prone) == 6,
	      "kneeling to prone costs 10%");
	check(s.unit->getBodyStateChangeCost(BodyState::Prone, BodyState::Standing) == 12,
	      "prone to standing is two steps");
	check(s.unit->getBodyStateChangeCost(BodyState::Standing, BodyState::Flying) == 0,
	      "taking off is no stance change");
	auto strong = withTU(*state, 120);
	check(strong.unit->getBodyStateChangeCost(BodyState::Standing, BodyState::Kneeling) == 12,
	      "the stance cost grows with the turn's TUs");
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

	checkPercentages();
	checkThrow();
	checkStance();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_tu_costs passed");
	return EXIT_SUCCESS;
}
