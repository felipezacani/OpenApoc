// A second base from start to finish, with the city running: buy a site, build stores, living
// quarters and a workshop (paid at once, ready after their build days), move an engineer there,
// buy goods delivered there, make two units there, and ship them to the first base. Each part
// has its own test against the original's rules (test_og_base_purchase, test_og_transfers,
// test_og_purchase_delivery, test_og_workshop_storage); this one checks that they work together
// at a base other than the first, with no errors logged (doc/bases-spec.md).
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/facility.h"
#include "game/state/city/research.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/gametime.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/city/baselayout.h"
#include "game/state/rules/city/facilitytype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include <functional>
#include <iostream>

using namespace OpenApoc;

namespace
{

bool failed = false;
int errorsLogged = 0;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

// Runs the city until done() or the time is up; false if the time ran out
bool runUntil(GameState &state, uint64_t ticks, const std::function<bool()> &done)
{
	const uint64_t end = state.gameTime.getTicks() + ticks;
	while (!done())
	{
		if (state.gameTime.getTicks() >= end)
		{
			return false;
		}
		if (state.canTurbo())
		{
			state.updateTurbo();
		}
		else
		{
			state.update(TICKS_PER_SECOND);
		}
	}
	return true;
}

// Builds a facility where it fits; null if it fits nowhere
sp<Facility> build(GameState &state, Base &base, const UString &type)
{
	StateRef<FacilityType> facilityType{&state, type};
	for (int x = 0; x < Base::SIZE; x++)
	{
		for (int y = 0; y < Base::SIZE; y++)
		{
			if (base.canBuildFacility(facilityType, {x, y}) == Base::BuildError::NoError)
			{
				base.buildFacility(state, facilityType, {x, y});
				return base.getFacility({x, y});
			}
		}
	}
	return nullptr;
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
	auto commonName = config().getString("common");
	auto gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto forward = getLogCallback();
	setLogCallback(
	    [forward](LogLevel level, UString prefix, const UString &text)
	    {
		    if (level == LogLevel::Error && text.find("FAILED:") != 0)
		    {
			    errorsLogged++;
		    }
		    forward(level, prefix, text);
	    });

	// A fixed seed: with one from the clock, aliens take the new base in some of the runs
	config().set("OpenApoc.NewFeature.SeedRng", false);
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		return EXIT_FAILURE;
	}
	state->rng.seed(2001);
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	auto player = state->getPlayer();
	player->balance = 1000000;
	auto firstBase = state->player_bases.begin()->second;

	// 1. Buy a site, as the base buying screen does
	sp<Building> site;
	for (auto &b : state->current_city->buildings)
	{
		if (b->base_layout && !b->base &&
		    Base::canPurchase(*state, *b) == Base::PurchaseError::NoError)
		{
			site = b;
			break;
		}
	}
	check(!!site, "a site for sale");
	if (!site)
	{
		return EXIT_FAILURE;
	}
	const int price = Base::getPurchasePrice(*site);
	player->balance -= price;
	site->owner = player;
	state->updateOrganisationBuildings();
	state->baseIndex += 1;
	auto base = mksp<Base>(*state, StateRef<Building>{state.get(), site});
	base->name = "Base " + Strings::fromInteger(state->baseIndex);
	state->player_bases[Base::getPrefix() + Strings::fromInteger(state->baseIndex)] = base;
	site->base = {state.get(), base};
	check(state->player_bases.size() == 2, "two bases");
	check(!base->facilities.empty(), "the new base has its access lift");

	// 2. Stores, living quarters and a workshop: paid at once, ready after their build days
	int balance = player->balance;
	auto stores = build(*state, *base, "FACILITYTYPE_STORES");
	auto quarters = build(*state, *base, "FACILITYTYPE_LIVING_QUARTERS");
	auto workshop = build(*state, *base, "FACILITYTYPE_WORKSHOP");
	check(stores && quarters && workshop, "the three facilities fit");
	if (!stores || !quarters || !workshop)
	{
		return EXIT_FAILURE;
	}
	check(player->balance == balance - stores->type->buildCost - quarters->type->buildCost -
	                             workshop->type->buildCost,
	      "the facilities are paid when ordered");
	check(stores->buildTime == stores->type->buildTime && workshop->buildTime > 0,
	      "the facilities start with their build days");
	check(base->getCapacityTotal(FacilityType::Capacity::Stores) == 0,
	      "stores under construction hold nothing");
	check(runUntil(*state, TICKS_PER_DAY * 10,
	               [&]() { return stores->buildTime == 0 && workshop->buildTime == 0; }),
	      "the facilities are finished within 10 days");
	check(!!base->building, "the new base still stands");
	if (!base->building)
	{
		return EXIT_FAILURE;
	}
	check(base->getCapacityTotal(FacilityType::Capacity::Stores) > 0, "the stores hold goods");
	check(!!workshop->lab, "the workshop has its lab");

	// 3. An engineer moves to the new base
	StateRef<Agent> engineer;
	for (auto &a : state->agents)
	{
		if (a.second->owner == player && a.second->type->role == AgentType::Role::Engineer &&
		    a.second->homeBuilding == firstBase->building)
		{
			engineer = {state.get(), a.first};
			break;
		}
	}
	check(!!engineer, "an engineer at the first base");
	if (!engineer)
	{
		return EXIT_FAILURE;
	}
	engineer->transfer(*state, base->building);
	check(runUntil(*state, TICKS_PER_DAY,
	               [&]() { return engineer->currentBuilding == base->building; }),
	      "the engineer arrives within a day");

	// 4. Goods bought for the new base are delivered there
	StateRef<AEquipmentType> goods;
	for (auto &e : state->agent_equipment)
	{
		if (!e.second->bioStorage && e.second->manufacturer && e.second->manufacturer != player &&
		    e.second->store_space > 0 && e.second->type != AEquipmentType::Type::Ammo &&
		    e.second->manufacturer->getPurchaseBuilding(*state, base->building))
		{
			goods = {state.get(), e.first};
			break;
		}
	}
	check(!!goods, "goods for sale");
	if (!goods)
	{
		return EXIT_FAILURE;
	}
	const int held = base->inventoryAgentEquipment[goods.id];
	check(goods->manufacturer->purchase(*state, base->building, goods, 2), "the goods are bought");
	check(runUntil(*state, TICKS_PER_DAY,
	               [&]() { return base->inventoryAgentEquipment[goods.id] == held + 2; }),
	      "the goods reach the new base within a day");

	// 5. Two units made at the new base
	StateRef<Lab> lab = workshop->lab;
	engineer->lab_assigned = lab;
	lab->assigned_agents.push_back(engineer);
	StateRef<ResearchTopic> topic{state.get(), "MANUFACTURE_BOOMEROID"};
	StateRef<AEquipmentType> product{state.get(), topic->itemId};
	const int firstStock = firstBase->inventoryAgentEquipment[product.id];
	balance = player->balance;
	Lab::setResearch(lab, topic, state);
	Lab::setQuantity(lab, 2);
	check(lab->current_project == topic, "the order is placed");
	check(runUntil(*state, TICKS_PER_DAY * 30, [&]() { return !lab->current_project; }),
	      "the order is finished within 30 days");
	check(base->inventoryAgentEquipment[product.id] == 2,
	      "both units are in the new base's stores");
	check(firstBase->inventoryAgentEquipment[product.id] == firstStock,
	      "none went to the first base");
	LogInfo("Paid for the units and a week's costs: {0}", balance - player->balance);

	// 6. Shipped to the first base, as the transfer screen does
	base->building->cargo.emplace_back(*state, product, 2, 0, player, firstBase->building);
	base->inventoryAgentEquipment[product.id] -= 2;
	check(runUntil(*state, TICKS_PER_DAY, [&]()
	               { return firstBase->inventoryAgentEquipment[product.id] == firstStock + 2; }),
	      "the units reach the first base within a day");

	check(errorsLogged == 0, format("{0} errors logged", errorsLogged));
	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_second_base passed");
	return EXIT_SUCCESS;
}
