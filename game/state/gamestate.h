#pragma once

#include "framework/jukebox.h"
#include "game/state/city/economyinfo.h"
#include "game/state/city/research.h"
#include "game/state/gameeventtypes.h"
#include "game/state/gametime.h"
#include "game/state/rules/city/organisationraid.h"
#include "game/state/rules/city/vehicleaiprofile.h"
#include "game/state/shared/agent.h"
#include "game/state/stateobject.h"
#include "library/sp.h"
#include "library/strings.h"
#include "library/xorshift.h"
#include <cstdint>
#include <list>
#include <map>
#include <mutex>

namespace OpenApoc
{

class SerializationArchive;
class City;
class Base;
class GameEvent;
class AEquipmentType;
class VehicleType;
class FacilityType;
class DoodadType;
class VEquipmentType;
class VAmmoType;
class BaseLayout;
class HazardType;
class UFOGrowth;
class UFOIncursion;
class Vehicle;
class UfopaediaCategory;
class UfopaediaEntry;
class SceneryTileType;
class BattleMap;
class EquipmentSet;
class Battle;
class CityCommonImageList;
class CityCommonSampleList;
class BattleCommonImageList;
class BattleCommonSampleList;
class BattleMapPartType;
class EventMessage;
class DamageType;
class Building;
class BuildingFunction;
class UFOMissionPreference;

// The original's message log holds 120 lines (doc/game-sequence-spec.md 6)
static const int MAX_MESSAGES = 120;
// The weekly check ends the game when X-COM's balance is below this (bad debts)
static const int BAD_DEBTS_LIMIT = -5000;
static const unsigned ORIGINAL_TICKS = 36;
static const bool UPDATE_EVERY_TICK = false;
// The original game's organisation takeover cycle runs through these slots
static const unsigned FIRST_TAKEOVER_SLOT = 2;
static const unsigned LAST_TAKEOVER_SLOT = 61;

class GameScore
{
  public:
	int tacticalMissions = 0;
	int researchCompleted = 0;
	int alienIncidents = 0;
	int craftShotDownUFO = 0;
	int craftShotDownXCom = 0;
	int incursions = 0;
	int cityDamage = 0;
	int alienBuildingsDestroyed = 0;

	int getTotal() const;
	void reset();
	//	UString getText();
};

class GameState : public std::enable_shared_from_this<GameState>
{
  public:
	StateRefMap<VehicleType> vehicle_types;
	StateRefMap<Organisation> organisations;
	StateRefMap<FacilityType> facility_types;
	StateRefMap<DoodadType> doodad_types;
	StateRefMap<VEquipmentType> vehicle_equipment;
	StateRefMap<VAmmoType> vehicle_ammo;
	StateRefMap<BaseLayout> base_layouts;
	StateRefMap<UFOGrowth> ufo_growth_lists;
	StateRefMap<UFOMissionPreference> ufo_mission_preference;
	StateRefMap<UFOIncursion> ufo_incursions;
	StateRefMap<Base> player_bases;
	// buildings must be declared before cities so that buildings outlive
	// the City::buildings vector<StateRef<Building>> cached sp<> pointers
	// during GameState destruction (members are destroyed in reverse order).
	StateRefMap<Building> buildings;
	StateRefMap<City> cities;
	StateRefMap<SceneryTileType> scenery_tile_types;
	StateRefMap<Vehicle> vehicles;
	std::set<UString> vehiclesDeathNote;
	StateRefMap<UfopaediaCategory> ufopaedia;
	StateRefMap<UfopaediaEntry> ufopaedia_entries;
	ResearchState research;
	StateRefMap<BattleMap> battle_maps;
	StateRefMap<HazardType> hazard_types;
	StateRefMap<DamageModifier> damage_modifiers;
	StateRefMap<DamageType> damage_types;
	StateRefMap<AEquipmentType> agent_equipment;
	StateRefMap<EquipmentSet> equipment_sets;
	StateRefMap<BuildingFunction> building_functions;
	sp<Battle> current_battle;

	// The original's battle AI learning data (doc/battle-ai-spec.md, sections 1 and 7):
	// graded experiences as text records "net inputs class values...;", whether the model is
	// rebuilt from them (otherwise BRAIN0.DAT is used), and the two weapon-effectiveness tables by
	// damage type (armour class x target class). Not saved with the game: as in the original, it
	// is kept in files (the battle AI directory option) across games, loaded when a battle starts
	// and written when it ends
	UString battleAIExperience;
	bool battleAIModelRebuilt = false;
	std::map<UString, std::vector<int>> battleAIWeaponTableAttacker;
	std::map<UString, std::vector<int>> battleAIWeaponTableVictim;
	sp<CityCommonImageList> city_common_image_list;
	sp<CityCommonSampleList> city_common_sample_list;
	sp<BattleCommonImageList> battle_common_image_list;
	sp<BattleCommonSampleList> battle_common_sample_list;

	// Loaded temporarily for the duration of the battle
	StateRefMap<BattleUnitImagePack> battle_unit_image_packs;
	StateRefMap<BattleUnitAnimationPack> battle_unit_animation_packs;
	StateRefMap<BattleMapPartType> battleMapTiles;

	std::list<EventMessage> messages;
	std::list<EventMessage> cityMessages;

	int baseIndex = 1;
	int difficulty = 0;
	bool fundingTerminated = false;
	// The weekly funding screen has shown why funding stopped (it shows nothing afterwards)
	bool fundingTerminationShown = false;
	// Unused since detection follows the original game; kept so old saves load
	bool firstDetection = false;
	uint64_t nextInvasion = 0;
	// Set by winning the Control Chamber: the next incursion is the aliens' all-out attack
	// (doc/organisations-spec.md 10.1)
	bool alienAllOutAttack = false;
	// The attack building chosen for each gate of the human city when the last wave with an
	// attack slot came (`0xD5072`, saved as in the original; doc/wave-targets-spec.md 3.1)
	std::vector<StateRef<Building>> alienGateTargets;
	// Engines hold fuel in points, 1000 to a unit of stores (doc/city-rules-spec.md 1); older
	// saves held units and are converted on load
	bool fuelInPoints = false;
	// Serial number of the next vehicle made, shared by every owner (doc/city-rules-spec.md 14)
	unsigned vehicleSerial = 0;
	// Index of the next human-city building the alien detection examines
	unsigned detectionCursor = 0;
	// Slot of the original's organisation cycle the next takeover check looks at
	unsigned takeOverCheckSlot = FIRST_TAKEOVER_SLOT;

	StateRefMap<AgentType> agent_types;
	StateRefMap<AgentBodyType> agent_body_types;
	StateRefMap<AgentEquipmentLayout> agent_equipment_layouts;
	StateRefMap<Agent> agents;
	std::set<UString> agentsDeathNote;

	// The original's battle briefings and their titles, by briefing index
	// (doc/briefings-and-front-end-spec.md 1)
	std::vector<UString> briefingTexts;
	std::vector<UString> briefingTitles;
	AgentGenerator agent_generator;
	OrganisationRaid organisation_raid_rules;
	// The original's 15 city vehicle behaviour profiles, indexed by Vehicle::aiProfile
	std::vector<VehicleAIProfile> vehicle_ai_profiles;

	std::vector<std::pair<int, int>> weekly_rating_rules;
	std::map<AgentType::Role, int> agent_salary;
	std::map<AgentType::Role, int> agent_fired_penalty;

	std::map<AgentType::Role, unsigned> initial_agents;
	std::map<UString, unsigned> initial_facilities;
	std::list<std::list<StateRef<AEquipmentType>>> initial_agent_equipment;
	std::list<std::pair<StateRef<VehicleType>, std::list<StateRef<VEquipmentType>>>>
	    initial_vehicles;
	std::list<std::pair<StateRef<VEquipmentType>, int>> initial_vehicle_equipment;
	std::list<std::pair<StateRef<VAmmoType>, int>> initial_vehicle_ammo;
	std::map<UString, int> initial_base_agent_equipment;
	std::map<int, std::list<std::pair<StateRef<AgentType>, Vec2<int>>>> initial_aliens;

	std::map<UString, EconomyInfo> economy;

	StateRef<Organisation> player;
	StateRef<Organisation> aliens;
	StateRef<Organisation> government;
	StateRef<Organisation> civilian;

	StateRef<City> current_city;
	StateRef<Base> current_base;

	std::vector<EquipmentTemplate> agentEquipmentTemplates;

	GameScore totalScore = {};
	GameScore weekScore = {};
	int previousWeekIncome = 0;
	// The last assessment's change to the grant for the week's score, and whether the
	// government's funds cut the new grant
	int fundingAdjustment = 0;
	bool fundingCut = false;

	// Used to move events from battle to city and remember time

	GameTime gameTimeBeforeBattle = GameTime(0);
	// The map zoom of the city and battle views (an OpenApoc extra), kept while the game runs
	// for the next view of each kind; not saved
	float cityViewZoom = 1.0f;
	float battleViewZoom = 1.0f;
	StateRef<Building> missionLocationBattleBuilding;
	UString eventFromBattleText;
	GameEventType eventFromBattle = GameEventType::None;

	// Used to generate unique names, an incrementing ID for each object type (keyed by StateObject
	// prefix)
	std::mutex objectIdCountLock;
	std::map<UString, uint64_t> objectIdCount;

	GameState();
	~GameState();

	Xorshift128Plus<uint32_t> rng;

	UString getPlayerBalance() const;
	UString formatCurrency(int64_t amount) const;
	StateRef<Organisation> getOrganisation(const UString &orgID);
	const StateRef<Organisation> &getPlayer() const;
	StateRef<Organisation> getPlayer();
	const StateRef<Organisation> &getAliens() const;
	StateRef<Organisation> getAliens();
	const StateRef<Organisation> &getGovernment() const;
	StateRef<Organisation> getGovernment();
	const StateRef<Organisation> &getCivilian() const;
	StateRef<Organisation> getCivilian();

	// The time from game start in ticks
	GameTime gameTime;

	// high level api for loading game
	bool loadGame(const UString &path);

	// high level api for saving game
	// WARNING! Does not save metadata
	bool saveGame(const UString &path, bool pack = true, bool pretty = true);
	bool saveGameDelta(const UString &path, const GameState &reference, bool pack = true,
	                   bool pretty = true);

	// serializes gamestate to archive
	bool serialize(SerializationArchive *archive) const;
	// Serializes gamestate to archive with a reference (IE values the same as the reference are not
	// saved)
	bool serialize(SerializationArchive *archive, const GameState &reference) const;

	// deserializes gamestate from archive
	bool deserialize(SerializationArchive *archive);

	// Called on a newly started Game to setup initial state that isn't serialized in (random
	// vehicle positions etc.) - it is not called
	void startGame();
	// Called after serializing in to hook up 'secondary' data (stuff that is derived from stuff
	// that is serialized but not serialized itself). This should also be called on starting a new
	// game after startGame()
	void initState();
	// Stub until we have actual mods
	// Older saves: fill in the vehicle AI profiles, the vehicle types' AI indices and every
	// vehicle's profile
	void backfillVehicleAIRules();
	// The game data as a new game would load it (the mods' states)
	static sp<GameState> loadGameData();
	void backfillVehicleAIProfileTable();
	void applyMods();

	void setCurrentCity(StateRef<City> city);
	// Each visit to the alien dimension meets its fleet at full strength in new places
	// (doc/city-rules-spec.md 11)
	void remakeAlienFleet();

	// Validates gamestate, sanity checks for all the possible fuck-ups
	void validate();
	void validateResearch();
	void validateScenery();
	void validateAgentEquipment();

	void fillOrgStartingProperty();
	// Fills out initial player property
	void fillPlayerStartingProperty();
	// Seeds the first infested building, as the original's new game does
	void seedFirstAliens();

	void invasion();
	// Chooses the wave and sends its UFOs to the gates
	void chooseIncursion(StateRef<City> invadedCity);
	// Launches the all-out attack after the Control Chamber; false when it is called off
	bool allOutAttack(StateRef<City> invadedCity, StateRef<City> invadingCity,
	                  StateRef<Organisation> invadingOrg);
	// The building an attack UFO from the gate at this position goes for
	// (doc/wave-targets-spec.md 3.1)
	StateRef<Building> scoreAlienAttackTarget(const City &city, Vec2<int> gate);
	// The building an attack UFO that left this gate of the human city goes for
	StateRef<Building> alienAttackTarget(const City &city, unsigned gate);
	// An organisation's raid on an X-COM base starts as a base defence at the next minute
	// (doc/organisations-spec.md 1.2, `0x9A420`)
	void queueBaseRaid(StateRef<Building> building, StateRef<Organisation> attacker);

	// Returns true if we can go at max speed (IE push all update loops to 5 minute intervals -
	// causes insta-completion of all routes etc.
	// Cannot be done if:
	// - there are any enemy units on the current map
	// - there are any projectiles on the current map
	bool canTurbo() const;

	// Remakes every organisation's list of buildings from the buildings' owners, in the order
	// City::initCity makes it when a game is loaded; call it after a building changes hands
	void updateOrganisationBuildings();
	// Immediately remove all dead objects.
	void cleanUpDeathNote();
	// Update progress
	void update(unsigned int ticks);
	// updateTurbo progresses 5 minutes at a time - can only be called if canTurbo() returns true.
	// canTurbo() must be re-tested after each call to see if we should drop down to normal speed
	// (e.g. enemy appeared, other user action required)
	void updateTurbo();
	// this moves non-aggressive vehicles around for some more ticks so that when time is paused
	// after turbo city appears more alive
	void updateAfterTurbo();

	void updateBeforeBattle();
	void updateAfterBattle();

	void updateEndOfSecond();
	void updateEndOfFiveMinutes();
	void updateAlienDetection();
	void updateTakeOverCheck();
	void updateAgentRearm();
	void updateAgentFacilities();
	void updateDiplomacyCheck();
	void updatePoliceReplacement();
	void updateApplicants();
	// The items that come on the market this week
	std::vector<UString> getMarketAnnouncement();
	void addApplicant(const UString &typeId, const UString &orgId);
	// The agent and scientist types X-COM recruits
	static bool isApplicantType(const StateRef<AgentType> &type);

	// The original's city music: the alien group in the alien dimension, otherwise by the alien
	// UFOs in the human city: none the calm group, 1 to 5 the tense one, more the action one
	// (doc/music-spec.md 1)
	JukeBox::PlayList getCityMusic();
	// Megapol police lost from the city and not yet replaced (doc/organisations-spec.md 7)
	int policeHovercarsPending = 0;
	int policeCarsPending = 0;
	// The organisation the next hourly diplomacy check looks at
	unsigned diplomacyCheckIndex = 0;
	void updateEndOfHour();
	void updateEndOfDay();
	void updateEndOfWeek();
	void updateUfoGrowth();
	void updateItemMarket();
	void updateOrgFinances();
	void weeklyPlayerUpdate();
	int calculateFundingModifier() const;
	// X-COM's balance is below the bad debts limit
	bool hasBadDebts() const;
	// Sets the clock when the view switches city: the alien dimension plays part of a date first,
	// then the human city plays the whole date (doc/game-sequence-spec.md 4)
	void setCityClock(bool toAlienDimension, bool dayEnded);

	// Adds an event's text to the message log, split into lines; returns the lines added
	std::vector<EventMessage> logEvent(GameEvent *ev);
	std::vector<EventMessage> logMessage(const UString &text, Vec3<int> location,
	                                     const UString &vehicle = "");
	uint64_t lastMessageId = 0;

	// Following members are not serialized
	bool newGame = false;
	// As in the original, not saved (doc/wave-targets-spec.md 2.2, doc/organisations-spec.md): an
	// attack-base UFO of the current wave has taken a known base (`0xF3C80`); the queued raid on
	// a base (`0x127798`)
	bool alienWaveTookKnownBase = false;
	StateRef<Building> queuedBaseRaidBuilding;
	StateRef<Organisation> queuedBaseRaidAttacker;
	uint64_t queuedBaseRaidTicks = 0;
	bool skipTurboCalculations = false;
	// The original plays the alien group in place of the calm one from a visit to the alien
	// dimension until its city program restarts, after a battle or a load (doc/music-spec.md 1)
	bool alienMusicHeld = false;

	// Loads all mods set in the options - note this likely requires the mod data directories to
	// already be added to the filesystem
	void loadMods();
	// appends a GameState package from "submodPath", relative to the currently set data directories
	// Returns true on success, false on failure
	bool appendGameState(const UString &gamestatePath);
};

}; // namespace OpenApoc
