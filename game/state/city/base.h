#pragma once

#include "game/state/rules/city/facilitytype.h"
#include "game/state/stateobject.h"
#include "library/sp.h"
#include "library/strings.h"
#include "library/vec.h"
#include <map>
#include <vector>

namespace OpenApoc
{

class AgentType;
class Building;
class Facility;
class GameState;
class Organisation;
class Vehicle;

class Base : public StateObject<Base>, public std::enable_shared_from_this<Base>
{
  public:
	std::vector<std::vector<bool>> corridors;
	std::vector<sp<Facility>> facilities;
	// Each base has its own selected lab
	std::weak_ptr<Facility> selectedLab;
	// For ammunition, this is actually the count of bullets, not clips
	std::map<UString, unsigned> inventoryBioEquipment;
	std::map<UString, unsigned> inventoryAgentEquipment;
	std::map<UString, unsigned> inventoryVehicleEquipment;
	std::map<UString, unsigned> inventoryVehicleAmmo;
	UString name;
	StateRef<Building> building;
	// The aliens know about this base: an attack-base UFO can come for it
	// (doc/wave-targets-spec.md 2.1)
	bool knownToAliens = false;
	// The original's base slot, 0..15: a new base takes the lowest free one. The attack-base
	// UFO's search starts at a random slot (doc/wave-targets-spec.md 2.2)
	int slot = -1;

	Base() = default;

	static constexpr int SIZE = 8;
	enum class BuildError
	{
		NoError,
		Occupied,
		OutOfBounds,
		NoMoney,
		Indestructible,
		TooManyLabs,
	};

	Base(GameState &state, StateRef<Building> building);

	// Buying a building for a new base (doc/bases-spec.md, "Buying a base")
	static constexpr int MAX_PLAYER_BASES = 16;
	enum class PurchaseError
	{
		NoError,
		Destroyed,
		NotForSale,
		TooManyBases,
		NoMoney,
	};
	// 2000 for each map column inside an 8x8 window over the building that held a basement tile
	// at the start of the game
	static int getPurchasePrice(const Building &building);
	static PurchaseError canPurchase(GameState &state, const Building &building);

	// The first base: a site at least 4 tiles wide each way whose layout has at least 20 cells
	// (doc/bases-spec.md, "The first base")
	static bool canBeFirstBase(const Building &building);

	// Transfers (doc/bases-spec.md, "Transfers")
	// The transport company when every one is hostile to the player (goods and specimens cannot
	// be transferred), else null
	static StateRef<Organisation> getHostileTransportCompany(GameState &state);
	// Make this base the craft's home and send it here, whatever it is doing
	void transferVehicle(GameState &state, StateRef<Vehicle> vehicle);

	void die(GameState &state, bool collapse);

	// Someone is there to fight a base defence: a person in the building, or an agent in a craft
	// parked there (doc/wave-targets-spec.md 2.3, `0xB3B30`)
	bool hasDefenders() const;
	// An attack on the base (`0xACB00`, kind 5): with nobody to defend it the base is lost at
	// once, otherwise the base defence starts. False when the base was lost
	bool startDefence(GameState &state, StateRef<Organisation> attacker,
	                  const std::map<StateRef<AgentType>, int> &attackers = {});
	// The base slots in use, the lowest free one first given to bases without one
	static std::map<int, StateRef<Base>> slots(GameState &state);

	sp<Facility> getFacility(Vec2<int> pos) const;
	void startingBase(GameState &state);
	BuildError canBuildFacility(StateRef<FacilityType> type, Vec2<int> pos,
	                            bool free = false) const;
	void buildFacility(GameState &state, StateRef<FacilityType> type, Vec2<int> pos,
	                   bool free = false);
	BuildError canDestroyFacility(GameState &state, Vec2<int> pos) const;
	void destroyFacility(GameState &state, Vec2<int> pos);

	// Returns if an Alien Containment module exists at base
	bool alienContainmentExists() const;

	// Returns if Alien Containment capacity is empty at base
	bool alienContainmentIsEmpty(GameState &state);
	// After specimens arrived (already added to the base): if they overfill the containment,
	// ask the player to destroy them or to open the containment screen; true if it asked
	bool checkAlienArrival(GameState &state, const std::map<UString, unsigned> &arrived);
	int getCapacityUsed(GameState &state, FacilityType::Capacity type) const;
	int getCapacityTotal(FacilityType::Capacity type) const;
	float getUsage(GameState &state, const sp<Facility> facility, const int delta = 0) const;
	float getUsage(GameState &state, const FacilityType::Capacity type, const int delta = 0) const;
};

}; // namespace OpenApoc
