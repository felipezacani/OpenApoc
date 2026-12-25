#include "game/state/city/base.h"
#include "dependencies/magic_enum/include/magic_enum/magic_enum.hpp"
#include "framework/framework.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/facility.h"
#include "game/state/city/research.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gameevent.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/city/baselayout.h"
#include "game/state/rules/city/facilitytype.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/vammotype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "library/strings_format.h"
#include "library/xorshift.h"
#include <algorithm>
#include <climits>

namespace OpenApoc
{

constexpr int Base::SIZE;

template <> sp<Base> StateObject<Base>::get(const GameState &state, const UString &id)
{
	auto it = state.player_bases.find(id);
	if (it == state.player_bases.end())
	{
		LogError("No baseas matching ID \"{0}\"", id);
		return nullptr;
	}
	return it->second;
}

template <> const UString &StateObject<Base>::getPrefix()
{
	static UString prefix = "BASE_";
	return prefix;
}
template <> const UString &StateObject<Base>::getTypeName()
{
	static UString name = "Base";
	return name;
}
template <> const UString &StateObject<Base>::getId(const GameState &state, const sp<Base> ptr)
{
	static const UString emptyString = "";
	for (auto &b : state.player_bases)
	{
		if (b.second == ptr)
			return b.first;
	}
	LogError("No base matching pointer {0:p}", static_cast<void *>(ptr.get()));
	return emptyString;
}

Base::Base(GameState &state, StateRef<Building> building) : building(building)
{
	// The lowest free slot (`0x67550`)
	const auto used = slots(state);
	slot = 0;
	while (used.find(slot) != used.end())
	{
		slot++;
	}
	corridors = std::vector<std::vector<bool>>(SIZE, std::vector<bool>(SIZE, false));
	for (auto &rect : building->base_layout->baseCorridors)
	{
		for (int x = rect.p0.x; x < rect.p1.x; ++x)
		{
			for (int y = rect.p0.y; y < rect.p1.y; ++y)
			{
				corridors[x][y] = true;
			}
		}
	}
	StateRef<FacilityType> type = {&state, FacilityType::getPrefix() + "ACCESS_LIFT"};
	if (canBuildFacility(type, building->base_layout->baseLift, true) != BuildError::NoError)
	{
		LogError("Building {0} has invalid lift location", building->name);
	}
	else
	{
		buildFacility(state, type, building->base_layout->baseLift, true);
	}
}

void Base::die(GameState &state, bool collapse)
{
	fw().pushEvent(new GameSomethingDiedEvent(
	    GameEventType::BaseDestroyed, name,
	    collapse ? /*by collapsing building*/ "" : "byEnemyForces", building->crewQuarters));

	for (auto &b : building->city->buildings)
	{
		for (auto &c : b->cargo)
		{
			if (c.destination == building)
			{
				c.refund(state, b);
			}
		}
	}
	for (auto &v : state.vehicles)
	{
		for (auto &c : v.second->cargo)
		{
			if (c.destination == building)
			{
				// This is base transfer in progress
				if (c.originalOwner == c.destination->owner)
				{
					// Re-route to another base
					for (auto &b : state.player_bases)
					{
						if (b.second->building == building)
						{
							continue;
						}
						c.destination = b.second->building;
						break;
					}
				}
				else
				{
					c.refund(state, nullptr);
				}
			}
		}
	}
	// The original kills nobody and leaves the building standing: it goes to the Government, and
	// the base's research, manufacturing, craft and people are dealt with below
	// (doc/city-rules-spec.md 3)
	const auto thisId = Base::getId(state, shared_from_this());
	for (auto &f : facilities)
	{
		if (!f->lab)
		{
			continue;
		}
		for (auto &a : f->lab->assigned_agents)
		{
			a->lab_assigned = nullptr;
		}
		f->lab->assigned_agents.clear();
		// Research is unassigned and keeps its progress; manufacturing is cancelled
		if (f->lab->current_project)
		{
			f->lab->current_project->current_lab = "";
			f->lab->current_project = "";
		}
		state.research.labs.erase(f->lab.id);
		f->lab = "";
	}
	auto lostBuilding = building;
	building->base.clear();
	building->owner = state.getGovernment();
	state.updateOrganisationBuildings();
	building.clear();

	state.player_bases.erase(thisId);
	// Craft, then people, whose home was the lost base get the remaining bases' buildings in
	// turn (round robin)
	if (!state.player_bases.empty())
	{
		std::vector<StateRef<Building>> homes;
		for (auto &b : state.player_bases)
		{
			homes.push_back(b.second->building);
		}
		size_t next = 0;
		for (auto &v : state.vehicles)
		{
			if (v.second->owner == state.getPlayer() && v.second->homeBuilding == lostBuilding)
			{
				v.second->homeBuilding = homes[next++ % homes.size()];
			}
		}
		for (auto &a : state.agents)
		{
			if (a.second->owner == state.getPlayer() && a.second->homeBuilding == lostBuilding)
			{
				a.second->homeBuilding = homes[next++ % homes.size()];
			}
		}
	}
	state.current_base.clear();
	if (state.player_bases.empty())
	{
		if (state.current_battle)
		{
			state.eventFromBattle = GameEventType::GameLost;
		}
		else
		{
			fw().pushEvent(new GameEvent(GameEventType::GameLost));
		}
		return;
	}
	else
	{
		state.current_base = {&state, state.player_bases.begin()->first};
	}
}

bool Base::hasDefenders() const
{
	// Anyone in the building, of any role; in a craft parked there, agents only
	if (!building->currentAgents.empty())
	{
		return true;
	}
	for (auto &v : building->currentVehicles)
	{
		for (auto &a : v->currentAgents)
		{
			if (a->type->role == AgentType::Role::Soldier)
			{
				return true;
			}
		}
	}
	return false;
}

bool Base::startDefence(GameState &state, StateRef<Organisation> attacker,
                        const std::map<StateRef<AgentType>, int> &attackers)
{
	if (!hasDefenders())
	{
		die(state, false);
		return false;
	}
	auto event =
	    new GameDefenseEvent(GameEventType::DefendTheBase, {&state, shared_from_this()}, attacker);
	event->attackers = attackers;
	fw().pushEvent(event);
	return true;
}

std::map<int, StateRef<Base>> Base::slots(GameState &state)
{
	std::map<int, StateRef<Base>> used;
	// Bases from saves made before the slots get the lowest free ones in the order they were
	// founded
	std::vector<std::pair<int, StateRef<Base>>> unassigned;
	for (auto &b : state.player_bases)
	{
		if (b.second->slot >= 0)
		{
			used[b.second->slot] = {&state, b.first};
			continue;
		}
		const auto number = b.first.substr(getPrefix().size());
		unassigned.emplace_back(Strings::isInteger(number) ? Strings::toInteger(number) : INT_MAX,
		                        StateRef<Base>{&state, b.first});
	}
	std::stable_sort(unassigned.begin(), unassigned.end(),
	                 [](const auto &a, const auto &b) { return a.first < b.first; });
	int next = 0;
	for (auto &b : unassigned)
	{
		while (used.find(next) != used.end())
		{
			next++;
		}
		b.second->slot = next;
		used[next] = b.second;
	}
	return used;
}

int Base::getPurchasePrice(const Building &building)
{
	// Bounds are inclusive in the original: x1 = p1.x - 1
	const int x0 = building.bounds.p0.x, x1 = building.bounds.p1.x - 1;
	const int y0 = building.bounds.p0.y, y1 = building.bounds.p1.y - 1;
	const int startX = std::max(x0, (x0 + x1) / 2 - 3);
	const int startY = std::max(y0, (y0 + y1) / 2 - 3);
	const int width = std::min(x1 - startX + 1, 8);
	const int height = std::min(y1 - startY + 1, 8);
	int columns = 0;
	for (int y = startY; y < startY + height; y++)
	{
		for (int x = startX; x < startX + width; x++)
		{
			for (int z = 0; z < 10; z++)
			{
				auto it = building.city->initial_tiles.find({x, y, z});
				if (it != building.city->initial_tiles.end() && it->second->basement)
				{
					columns++;
					break;
				}
			}
		}
	}
	return columns * 2000;
}

Base::PurchaseError Base::canPurchase(GameState &state, const Building &building)
{
	if (!building.isAtLeastTenPercentIntact())
	{
		return PurchaseError::Destroyed;
	}
	if (!building.base_layout || building.owner != state.getGovernment() || building.base)
	{
		return PurchaseError::NotForSale;
	}
	if (state.player_bases.size() >= MAX_PLAYER_BASES)
	{
		return PurchaseError::TooManyBases;
	}
	// The price must be less than the balance
	if (getPurchasePrice(building) >= state.getPlayer()->balance)
	{
		return PurchaseError::NoMoney;
	}
	return PurchaseError::NoError;
}

bool Base::canBeFirstBase(const Building &building)
{
	if (!building.base_layout)
	{
		return false;
	}
	// Bounds are exclusive here: the original's x1 - x0 >= 3 with x1 inclusive
	if (building.bounds.p1.x - building.bounds.p0.x < 4 ||
	    building.bounds.p1.y - building.bounds.p0.y < 4)
	{
		return false;
	}
	int cells = 0;
	for (auto &rect : building.base_layout->baseCorridors)
	{
		cells += rect.size().x * rect.size().y;
	}
	return cells >= 20;
}

StateRef<Organisation> Base::getHostileTransportCompany(GameState &state)
{
	StateRef<Organisation> hostile;
	for (auto &o : state.organisations)
	{
		if (!o.second->providesTransportationServices)
		{
			continue;
		}
		if (o.second->isRelatedTo(state.getPlayer()) != Organisation::Relation::Hostile)
		{
			return nullptr;
		}
		if (!hostile)
		{
			hostile = {&state, o.first};
		}
	}
	return hostile;
}

void Base::transferVehicle(GameState &state, StateRef<Vehicle> vehicle)
{
	if (vehicle->homeBuilding == building)
	{
		return;
	}
	vehicle->homeBuilding = building;
	// A craft already inside its new home is left alone
	if (vehicle->currentBuilding != building)
	{
		vehicle->setMission(state, VehicleMission::gotoBuilding(state, *vehicle));
	}
}

sp<Facility> Base::getFacility(Vec2<int> pos) const
{
	for (auto &facility : facilities)
	{
		if (pos.x >= facility->pos.x && pos.x < facility->pos.x + facility->type->size &&
		    pos.y >= facility->pos.y && pos.y < facility->pos.y + facility->type->size)
		{
			return facility;
		}
	}
	return nullptr;
}

// The original places the starting facilities in this order (UFO2P 0xE3504), the large one
// first, on the still empty layout (doc/bases-spec.md 8)
static const std::vector<UString> STARTING_FACILITY_ORDER = {"FACILITYTYPE_VEHICLE_REPAIR_BAY",
                                                             "FACILITYTYPE_LIVING_QUARTERS",
                                                             "FACILITYTYPE_STORES",
                                                             "FACILITYTYPE_MEDICAL_BAY",
                                                             "FACILITYTYPE_BIOCHEMISTRY_LAB",
                                                             "FACILITYTYPE_QUANTUM_PHYSICS_LAB",
                                                             "FACILITYTYPE_ALIEN_CONTAINMENT",
                                                             "FACILITYTYPE_WORKSHOP",
                                                             "FACILITYTYPE_TRAINING_AREA",
                                                             "FACILITYTYPE_PSI-GYM"};

// A starting facility as the original places it (UFO2P 0x157B0): from a random row down, the
// first free corridor tile right of a random column; a large facility that does not fit there
// tries the next row. After 100 failed tries the facility is left out.
static void placeStartingFacility(GameState &state, Base &base, StateRef<FacilityType> facility)
{
	for (int attempt = 0; attempt < 100; attempt++)
	{
		for (int y = randBoundsInclusive(state.rng, 0, Base::SIZE - 1); y < Base::SIZE; y++)
		{
			for (int x = randBoundsInclusive(state.rng, 0, Base::SIZE - 1); x < Base::SIZE; x++)
			{
				if (!base.corridors[x][y] || base.getFacility({x, y}))
				{
					continue;
				}
				if (base.canBuildFacility(facility, {x, y}, true) == Base::BuildError::NoError)
				{
					base.buildFacility(state, facility, {x, y}, true);
					return;
				}
				break;
			}
		}
	}
	LogInfo("No room for starting facility {0}", facility.id);
}

void Base::startingBase(GameState &state)
{
	for (const auto &id : STARTING_FACILITY_ORDER)
	{
		auto it = state.initial_facilities.find(id);
		if (it == state.initial_facilities.end())
		{
			continue;
		}
		for (unsigned int i = 0; i < it->second; i++)
		{
			placeStartingFacility(state, *this, {&state, id});
		}
	}
	// Any other starting facility (from a mod) after the original's
	for (const auto &f : state.initial_facilities)
	{
		if (std::find(STARTING_FACILITY_ORDER.begin(), STARTING_FACILITY_ORDER.end(), f.first) !=
		    STARTING_FACILITY_ORDER.end())
		{
			continue;
		}
		for (unsigned int i = 0; i < f.second; i++)
		{
			placeStartingFacility(state, *this, {&state, f.first});
		}
	}
}

Base::BuildError Base::canBuildFacility(StateRef<FacilityType> type, Vec2<int> pos, bool free) const
{
	if (pos.x < 0 || pos.y < 0 || pos.x + type->size > SIZE || pos.y + type->size > SIZE)
	{
		return BuildError::OutOfBounds;
	}
	for (int x = pos.x; x < pos.x + type->size; ++x)
	{
		for (int y = pos.y; y < pos.y + type->size; ++y)
		{
			if (!corridors[x][y])
			{
				return BuildError::OutOfBounds;
			}
		}
	}
	for (int x = pos.x; x < pos.x + type->size; ++x)
	{
		for (int y = pos.y; y < pos.y + type->size; ++y)
		{
			if (getFacility({x, y}) != nullptr)
			{
				return BuildError::Occupied;
			}
		}
	}
	if (!free)
	{
		if (!building)
		{
			LogError("Building disappeared");
			return BuildError::OutOfBounds;
		}
		// The cost must be less than the balance (doc/bases-spec.md, "Facilities")
		else if (building->owner->balance <= type->buildCost)
		{
			return BuildError::NoMoney;
		}
		// At most 6 small and 4 large labs and workshops per base, counting those still being
		// built (doc/bases-spec.md, "Facilities")
		if (type->capacityType == FacilityType::Capacity::Chemistry ||
		    type->capacityType == FacilityType::Capacity::Physics ||
		    type->capacityType == FacilityType::Capacity::Workshop)
		{
			int count = 0;
			for (const auto &f : facilities)
			{
				if ((f->type->capacityType == FacilityType::Capacity::Chemistry ||
				     f->type->capacityType == FacilityType::Capacity::Physics ||
				     f->type->capacityType == FacilityType::Capacity::Workshop) &&
				    f->type->size == type->size)
				{
					count++;
				}
			}
			if (count >= (type->size > 1 ? 4 : 6))
			{
				return BuildError::TooManyLabs;
			}
		}
	}
	return BuildError::NoError;
}

void Base::buildFacility(GameState &state, StateRef<FacilityType> type, Vec2<int> pos, bool free)
{
	const auto canBuildFacilityResult = canBuildFacility(type, pos, free);

	if (canBuildFacilityResult != BuildError::NoError)
	{
		const auto canBuildFacilityEnum = magic_enum::enum_name(canBuildFacilityResult);
		const auto logMessage =
		    format("Error when trying to build facility: {0}", canBuildFacilityEnum);
		LogWarning(logMessage);
		return;
	}

	auto facility = mksp<Facility>(type);
	facilities.push_back(facility);
	facility->pos = pos;
	if (!free)
	{
		if (!building)
		{
			LogError("Building disappeared");
		}
		else
		{
			building->owner->balance -= type->buildCost;
		}
		facility->buildTime = type->buildTime;
	}
	if (type->capacityAmount > 0)
	{
		ResearchTopic::LabSize size;
		// FIXME: Make LabSize set-able outside of the facility size?
		if (type->size > 1)
		{
			size = ResearchTopic::LabSize::Large;
		}
		else
		{
			size = ResearchTopic::LabSize::Small;
		}
		switch (type->capacityType)
		{
			case FacilityType::Capacity::Chemistry:
			{
				auto lab = mksp<Lab>();
				lab->size = size;
				lab->type = ResearchTopic::Type::BioChem;
				auto id = Lab::generateObjectID(state);
				state.research.labs[id] = lab;
				facility->lab = {&state, id};
				break;
			}
			case FacilityType::Capacity::Physics:
			{
				auto lab = mksp<Lab>();
				lab->size = size;
				lab->type = ResearchTopic::Type::Physics;
				auto id = Lab::generateObjectID(state);
				state.research.labs[id] = lab;
				facility->lab = {&state, id};
				break;
			}
			case FacilityType::Capacity::Workshop:
			{
				auto lab = mksp<Lab>();
				lab->size = size;
				lab->type = ResearchTopic::Type::Engineering;
				auto id = Lab::generateObjectID(state);
				state.research.labs[id] = lab;
				facility->lab = {&state, id};
				break;
			}
			default:
				// Non-lab modules don't need special handling
				break;
		}
	}
}

Base::BuildError Base::canDestroyFacility(GameState &state, Vec2<int> pos) const
{
	const auto facility = getFacility(pos);

	if (facility == nullptr)
	{
		return BuildError::OutOfBounds;
	}

	if (facility->type->fixed)
	{
		return BuildError::Indestructible;
	}

	if (facility->buildTime > 0)
	{
		return BuildError::NoError;
	}

	switch (facility->type->capacityType)
	{
		case FacilityType::Capacity::Quarters:
		case FacilityType::Capacity::Stores:
		case FacilityType::Capacity::Aliens:
		{
			const auto capacityUsed = getCapacityUsed(state, facility->type->capacityType);
			const auto capacityTotal = getCapacityTotal(facility->type->capacityType);
			const auto capacityAmount = facility->type->capacityAmount;

			if (capacityUsed > capacityTotal - capacityAmount)
			{
				return BuildError::Occupied;
			}
			break;
		}
		case FacilityType::Capacity::Physics:
		case FacilityType::Capacity::Chemistry:
		case FacilityType::Capacity::Workshop:
			if (facility->lab && facility->lab->current_project)
			{
				return BuildError::Occupied;
			}
			break;
		default:
			return BuildError::NoError;
	}
	return BuildError::NoError;
}

void Base::destroyFacility(GameState &state, Vec2<int> pos)
{
	const auto canDestroyFacilityResult = canDestroyFacility(state, pos);

	if (canDestroyFacilityResult != BuildError::NoError)
	{
		const auto canDestroyFacilityEnum = magic_enum::enum_name(canDestroyFacilityResult);
		const auto logMessage =
		    format("Error when trying to destroy facility: {0}", canDestroyFacilityEnum);
		LogWarning(logMessage);
		return;
	}

	const auto facility = getFacility(pos);

	for (auto f = facilities.begin(); f != facilities.end(); ++f)
	{
		if (*f != facility)
			continue;

		if (facility->lab)
		{
			for (auto &a : facility->lab->assigned_agents)
			{
				a->lab_assigned = nullptr;
			}
			facility->lab->assigned_agents.clear();
			if (facility->lab->current_project)
			{
				facility->lab->current_project->current_lab = "";
				facility->lab->current_project = "";
			}
			// Remove the lab before the reference to it is cleared
			state.research.labs.erase(facility->lab.id);
			facility->lab = "";
		}

		if (facility->type->buildTime > 0)
		{
			building->owner->balance +=
			    facility->type->buildCost * facility->buildTime / facility->type->buildTime;
		}

		facilities.erase(f);
		break;
	}
}

bool Base::alienContainmentExists() const
{
	return getCapacityTotal(FacilityType::Capacity::Aliens) > 0;
}

bool Base::alienContainmentIsEmpty(GameState &state)
{
	// No specimens held, whether or not the base has a containment facility
	return getCapacityUsed(state, FacilityType::Capacity::Aliens) == 0;
}

bool Base::checkAlienArrival(GameState &state, const std::map<UString, unsigned> &arrived)
{
	// doc/bases-spec.md, "Alien containment"
	if (arrived.empty() || !alienContainmentExists() ||
	    getCapacityUsed(state, FacilityType::Capacity::Aliens) <=
	        getCapacityTotal(FacilityType::Capacity::Aliens))
	{
		return false;
	}
	fw().pushEvent(new GameAlienArrivalEvent({&state, shared_from_this()}, arrived));
	return true;
}

int Base::getCapacityUsed(GameState &state, FacilityType::Capacity type) const
{
	int total = 0;
	switch (type)
	{
		case FacilityType::Capacity::Repair:
			for (const auto &v : state.vehicles)
			{
				const auto maxHealth = v.second->getMaxHealth();
				const auto health = v.second->getHealth();

				if (v.second->homeBuilding == building && maxHealth > health)
				{
					total += maxHealth - health;
				}
			}
			// Show percentage of repair bay used if it can repair in one hour, or 100% if can't
			if (total > 0)
			{
				const auto max = getCapacityTotal(type);
				return std::min(total, max);
			}
			break;
		case FacilityType::Capacity::Medical:
			for (const auto &a : state.agents)
			{
				if (a.second->homeBuilding == building &&
				    a.second->modified_stats.health < a.second->current_stats.health)
				{
					total++;
				}
			}
			break;
		case FacilityType::Capacity::Training:
			for (const auto &a : state.agents)
			{
				if (a.second->homeBuilding == building &&
				    a.second->trainingAssignment == TrainingAssignment::Physical)
				{
					total++;
				}
			}
			break;
		case FacilityType::Capacity::Psi:
			for (const auto &a : state.agents)
			{
				if (a.second->homeBuilding == building &&
				    a.second->trainingAssignment == TrainingAssignment::Psi)
				{
					total++;
				}
			}
			break;
		case FacilityType::Capacity::Chemistry:
			[[fallthrough]];
		case FacilityType::Capacity::Physics:
			[[fallthrough]];
		case FacilityType::Capacity::Workshop:
			for (const auto &f : facilities)
			{
				if (f->type->capacityType == type && f->lab)
				{
					total += (int)f->lab->assigned_agents.size();
				}
			}
			break;
		case FacilityType::Capacity::Quarters:
			for (const auto &a : state.agents)
			{
				if (a.second->homeBuilding == building)
				{
					total++;
				}
			}
			break;
		case FacilityType::Capacity::Stores:
			for (const auto &e : inventoryAgentEquipment)
			{
				StateRef<AEquipmentType> ae = {&state, e.first};
				// Clips are held as rounds; only full clips take space (doc/bases-spec.md,
				// "Stores")
				total += ae->type == AEquipmentType::Type::Ammo
				             ? ae->store_space * (e.second / ae->max_ammo)
				             : ae->store_space * e.second;
			}
			for (const auto &e : inventoryVehicleEquipment)
			{
				StateRef<VEquipmentType> ve = {&state, e.first};
				total += ve->store_space * e.second;
			}
			for (const auto &e : inventoryVehicleAmmo)
			{
				StateRef<VAmmoType> va = {&state, e.first};
				total += va->store_space * e.second;
			}
			// Goods on their way to this base count too, so purchases and transfers cannot
			// overbook the stores (doc/bases-spec.md, "Stores")
			{
				auto inTransit = [this, &total](const Cargo &c)
				{
					if (c.count > 0 && c.type != Cargo::Type::Bio && c.destination == building)
					{
						total += c.space * (c.count / c.divisor);
					}
				};
				for (const auto &b : state.buildings)
				{
					for (const auto &c : b.second->cargo)
					{
						inTransit(c);
					}
				}
				for (const auto &v : state.vehicles)
				{
					for (const auto &c : v.second->cargo)
					{
						inTransit(c);
					}
				}
			}
			break;
		case FacilityType::Capacity::Aliens:
		{
			for (const auto &e : inventoryBioEquipment)
			{
				if (e.second == 0)
					continue;

				StateRef<AEquipmentType> ae = {&state, e.first};
				total += ae->store_space * e.second;
			}
		}
		break;
		case FacilityType::Capacity::Nothing:
			// Nothing needs to be handled
			break;
	}

	return total;
}

int Base::getCapacityTotal(FacilityType::Capacity type) const
{
	int total = 0;
	for (const auto &f : facilities)
	{
		if (f->type->capacityType == type && f->buildTime == 0)
		{
			total += f->type->capacityAmount;
		}
	}
	return total;
}

float Base::getUsage(GameState &state, const sp<Facility> facility, const int delta) const
{
	if (!facility->lab)
		return getUsage(state, facility->type->capacityType, delta);

	float usage = 0.0f;
	if (delta != 0)
	{
		LogError("Delta is only supposed to be used with stores, alien containment and LQ!");
	}

	if (facility->lab->current_project)
	{
		usage = (float)facility->lab->assigned_agents.size();
		usage /= facility->type->capacityAmount;
	}

	return static_cast<float>(ceilf(usage * 100.0f));
}

float Base::getUsage(GameState &state, const FacilityType::Capacity type, const int delta) const
{
	const auto used = getCapacityUsed(state, type) + delta;
	const auto total = getCapacityTotal(type);
	if (total == 0)
	{
		return used > 0 ? 999 : 0;
	}

	auto usage = (float)used / total * 100;
	usage = std::min(999.f, usage);

	return usage;
}
}; // namespace OpenApoc
