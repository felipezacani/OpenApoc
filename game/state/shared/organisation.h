#pragma once

#include "game/state/gametime.h"
#include "game/state/rules/city/organisationraid.h"
#include "game/state/stateobject.h"
#include "library/strings.h"
#include <list>
#include <map>
#include <set>
#include <vector>

namespace OpenApoc
{

// Past days of infiltration kept for the graph (doc/city-rules-spec.md 6)
static constexpr size_t INFILTRATION_HISTORY_DAYS = 55;

// Original game checked one org every 5 minutes, which resulted in 125 minutes per check
// We are going to randomize accumulated ticks instead and check every 125 minutes,
// this would provide the same frequency (and thus the same takeover chance) regardless
// of how many orgs there are

class Vehicle;
class VehicleType;
class Building;
class AgentType;
class VEquipmentType;
class City;
class AEquipmentType;
class VAmmoType;
class GameState;
class VehicleType;
class UfopaediaEntry;
class Image;

class Organisation : public StateObject<Organisation>
{
  public:
	enum class PurchaseResult
	{
		OK,
		TranportHostile,
		NoTransportAvailable,
		OrgHostile,
		OrgHasNoBuildings,
	};
	enum class Relation
	{
		Allied = 0,
		Friendly = 1,
		Neutral = 2,
		Unfriendly = 3,
		Hostile = 4
	};
	enum class LootPriority
	{
		A,
		B,
		C
	};
	class MissionPattern
	{
	  public:
		enum class Target
		{
			Owned,
			OwnedOrOther,
			Other,
			ArriveFromSpace,
			DepartToSpace,
		};
		uint64_t minIntervalRepeat = 0;
		uint64_t maxIntervalRepeat = 0;
		unsigned minAmount = 0;
		unsigned maxAmount = 0;
		std::set<StateRef<VehicleType>> allowedTypes;
		Target target = Target::Owned;
		std::set<Relation> relation;

		MissionPattern() = default;
		MissionPattern(uint64_t minIntervalRepeat, uint64_t maxIntervalRepeat, unsigned minAmount,
		               unsigned maxAmount, std::set<StateRef<VehicleType>> allowedTypes,
		               Target target, std::set<Relation> relation = {});
	};
	class RecurringMission
	{
	  public:
		uint64_t time = 0;
		MissionPattern pattern;
		int maxLiners = 16;

		void execute(GameState &state, StateRef<City> city, StateRef<Organisation> owner);

		RecurringMission() = default;
		RecurringMission(uint64_t next, uint64_t minIntervalRepeat, uint64_t maxIntervalRepeat,
		                 unsigned minAmount, unsigned maxAmount,
		                 std::set<StateRef<VehicleType>> allowedTypes,
		                 MissionPattern::Target target, std::set<Relation> relation = {});
	};
	class RaidMission
	{
	  public:
		uint64_t time = 0;
		OrganisationRaid::Type type;
		StateRef<Building> target;

		RaidMission() = default;
		RaidMission(uint64_t when, OrganisationRaid::Type type, StateRef<Building> building);
		void execute(GameState &state, StateRef<City> city, StateRef<Organisation> owner);
	};

	UString id;
	UString name;
	int balance = 0;
	int income = 0;
	unsigned int rebuildingRate = 0;
	int infiltrationValue = 0;
	// Infiltration at the end of each past day, newest first; the original keeps 55 days besides
	// the current value (doc/city-rules-spec.md 6)
	std::list<int> infiltrationHistory;
	// Modified for all infiltration attempts at this org
	int infiltrationSpeed = 0;
	// Unused since takeover checks follow the original game; kept so old saves load
	unsigned int ticksTakeOverAttemptAccumulated = 0;
	bool takenOver = false;
	bool militarized = false;
	bool initiatesDiplomacy = false;
	bool providesTransportationServices = false;
	bool infiltrationSelected = false;

	sp<Image> icon;

	int tech_level = 1;
	int average_guards = 1;
	// What guard types can spawn, supports duplicates to provide variable probability
	std::list<StateRef<AgentType>> guard_types_reinforcements;
	std::list<StateRef<AgentType>> guard_types_human;
	std::list<StateRef<AgentType>> guard_types_alien;

	std::map<LootPriority, std::vector<StateRef<AEquipmentType>>> loot;

	StateRef<UfopaediaEntry> ufopaedia_entry;

	std::map<StateRef<City>, std::list<RaidMission>> raid_missions;
	std::map<StateRef<City>, std::list<RecurringMission>> recurring_missions;
	// Unarmed vehicles kept topped up for free (service vehicles, Transtellar's transport)
	std::map<StateRef<VehicleType>, int> vehiclePark;
	// Percent of funds spent on armed vehicles every hour (doc/organisations-spec.md 6)
	int purchaseShare = 0;
	// Unused since the applicant pool follows the original (GameState::updateApplicants); kept
	// so the data loads
	std::map<StateRef<AgentType>, std::pair<int, int>> hirableAgentTypes;

	Organisation() = default;

	void setRaidMissions(GameState &state, StateRef<City> city);
	void updateMissions(GameState &state);
	void updateInfiltration(GameState &state);
	void updateVehicleAgentPark(GameState &state);
	// The original's hourly purchase of armed vehicles with a share of the funds
	void purchaseVehicles(GameState &state);
	// Places a new vehicle of this organisation at a random building it owns
	sp<Vehicle> addVehicle(GameState &state, StateRef<VehicleType> type);
	void updateDailyInfiltrationHistory();

	int getGuardCount(GameState &state) const;
	StateRef<Building> pickRandomBuilding(GameState &state, StateRef<City> city) const;

	void takeOver(GameState &state, bool forced = false);

	PurchaseResult canPurchaseFrom(GameState &state, const StateRef<Building> &buyer,
	                               bool vehicle) const;
	// The building purchases leave from: the seller's nearest factory, else its nearest building
	// (doc/bases-spec.md, "Deliveries")
	StateRef<Building> getPurchaseBuilding(GameState &state, const StateRef<Building> &buyer) const;
	// False when the seller has no building to deliver from: nothing is bought or paid
	bool purchase(GameState &state, const StateRef<Building> &buyer,
	              StateRef<VEquipmentType> vehicleEquipment, int count);
	bool purchase(GameState &state, const StateRef<Building> &buyer,
	              StateRef<VAmmoType> vehicleAmmo, int count);
	bool purchase(GameState &state, const StateRef<Building> &buyer,
	              StateRef<AEquipmentType> agentEquipment, int count);
	bool purchase(GameState &state, const StateRef<Building> &buyer,
	              StateRef<VehicleType> vehicleType, int count);

	Relation isRelatedTo(const StateRef<Organisation> &other) const;
	bool isPositiveTo(const StateRef<Organisation> &other) const;
	bool isNegativeTo(const StateRef<Organisation> &other) const;
	// The improvement a settlement buys, and its cost
	int settlementStep(const StateRef<Organisation> &other) const;
	int costOfBribeBy(GameState &state, const StateRef<Organisation> &other) const;
	int diplomaticRiftOffer(GameState &state, const StateRef<Organisation> &other) const;
	// The organisation is bribed by other org.
	bool bribedBy(GameState &state, StateRef<Organisation> other, int bribe);
	void signTreatyWith(GameState &state, StateRef<Organisation> other, int bribe,
	                    bool forceAlliance = false);
	float getRelationTo(const StateRef<Organisation> &other) const;
	void adjustRelationTo(GameState &state, StateRef<Organisation> other, float value,
	                      bool applyReputationRipple = false);
	// X-COM's attitudes copy the others' attitudes to X-COM; X-COM and the Aliens stay at -100
	static void mirrorPlayerRelations(GameState &state);
	// X-COM starts a raid on one of this organisation's buildings
	void raidedByPlayer(GameState &state);
	// Drops queued raid missions against the other organisation's buildings
	void cancelRaidsAgainst(GameState &state, StateRef<Organisation> other);
	std::map<StateRef<Organisation>, float> current_relations;
	// The relation at the last check: set at new game, and towards X-COM at each hourly
	// diplomacy check (doc/organisations-spec.md 0, 3.1). The raid planner and the bribe offer
	// read how far the current relation has fallen below it.
	std::map<StateRef<Organisation>, float> long_term_relations;

	// Following members are not serialized, but rather are set in initCity method

	std::vector<StateRef<Building>> buildings;
	int lastClickedBuilding;
};

}; // namespace OpenApoc
