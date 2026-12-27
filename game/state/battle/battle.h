#pragma once

#include "game/state/battle/ai/tacticalai.h"
#include "game/state/battle/battleforces.h"
#include "game/state/city/base.h"
#include "game/state/gametime.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemapsector.h"
#include "game/state/stateobject.h"
#include "library/sp.h"
#include "library/vec.h"
#include <list>
#include <map>
#include <set>
#include <vector>

namespace OpenApoc
{

class BattleAIOriginal;
#define TILE_X_BATTLE (48)
#define TILE_Y_BATTLE (24)
#define TILE_Z_BATTLE (40)

#define VOXEL_X_BATTLE (24)
#define VOXEL_Y_BATTLE (24)
#define VOXEL_Z_BATTLE (20)

static const int MAX_UNITS_PER_SIDE = 36;
// Aliens from a building or UFO are spawned only while the battle has fewer units than this
static const int MAX_UNITS_IN_BATTLE = 60;
static const float MAX_HEARING_DISTANCE = 10.0f;

static const unsigned TICKS_PER_TURN = TICKS_PER_SECOND * 4;
// Amount of ticks that must pass without any action in order for turn end to trigger
static const unsigned TICKS_END_TURN = TICKS_PER_SECOND * 2;
// Amount of ticks that must pass for interrupt to begin
static const unsigned TICKS_BEGIN_INTERRUPT = TICKS_PER_SECOND / 2;
// If vehicle is this close it can receive loot from UFO crash
static const float VEHICLE_NEARBY_THRESHOLD = 5.0f;

class BattleCommonImageList;
class BattleCommonSampleList;
class GameState;
class TileMap;
class BattleMapPart;
class BattleUnit;
class AEquipment;
class BattleDoor;
class BattleItem;
class BattleExplosion;
class BattleHazard;
class DamageType;
class Projectile;
class Doodad;
class DoodadType;
class BattleMap;
class Vehicle;
class Building;
class BattleScanner;
enum class BattleUnitType;
class Agent;
class BattleUnitTileHelper;

class BattleScore
{
  public:
	int combatRating = 0;
	int casualtyPenalty = 0;
	int getLeadershipBonus();
	int friendlyFire = 0;
	int liveAlienCaptured = 0;
	int equipmentCaptured = 0;
	int equipmentLost = 0;
	// What the player could gain at most, and per side what it could lose at most, in this
	// battle; they set the rating's thresholds (doc/battle-end-spec.md section 5)
	int ratingBest = 0;
	std::map<StateRef<Organisation>, int> ratingWorst;
	int getTotal();
	UString getText();
	// Count a unit, with what it carries, toward ratingBest and ratingWorst
	void addRatingPotential(GameState &state, BattleUnit &unit, bool reinforcement = false);
};

class Battle : public std::enable_shared_from_this<Battle>
{
  public:
	enum class MissionType
	{
		AlienExtermination,
		RaidAliens,
		BaseDefense,
		RaidHumans,
		UfoRecovery,
	};

	enum class Mode
	{
		RealTime,
		TurnBased
	};

	Vec3<int> size;

	StateRef<BattleMap> battle_map;

	std::vector<sp<BattleMapSector::LineOfSightBlock>> losBlocks;
	// Map of vectors of bools, one bool for every tile, denotes visible tiles (same indexing)
	std::map<StateRef<Organisation>, std::vector<bool>> visibleTiles;
	// Map of vectors of bools, one bool for every los block, denotes visible blocks
	std::map<StateRef<Organisation>, std::vector<bool>> visibleBlocks;
	std::map<StateRef<Organisation>, std::set<StateRef<BattleUnit>>> visibleUnits;
	std::map<StateRef<Organisation>, std::set<StateRef<BattleUnit>>> visibleEnemies;

	// Map of vector of flags, whether los block is available for pathfinding for this type
	std::map<BattleUnitType, std::vector<bool>> blockAvailable;
	// Map of vector of positions, those are center positions of a LOS block
	// (for pathfinding calculations) for every kind of unit and every block
	std::map<BattleUnitType, std::vector<Vec3<int>>> blockCenterPos;
	// Vector which contains a 2d array of bools, which denotes whether
	// a connection between two los blocks exists (whether they are adjacent)
	std::vector<bool> linkAvailable;
	// Map of vector which contains a 2d array of ints, which denotes
	// cost of a link (with -1 being no link present)
	std::map<BattleUnitType, std::vector<int>> linkCost;
	// Vector of flags, one for each los block, which denotes whether
	// los block had changed and needs update
	std::vector<bool> blockNeedsUpdate;
	// Vector which contains a 2d array of bools, which denotes whether
	// a connection between two los blocks needs an update
	// Note: technically, this is a 2d array, but we only fill half of it
	// We fill only values for 2nd index which is bigger than 1st
	// Example: If there's a link update required between ids 2 and 3,
	// we will set only [2 + 3 * size] to true
	std::vector<bool> linkNeedsUpdate;

	// Tiles that have something changed inside them and require to re-calculate vision
	// of every soldier who has them in LOS. Triggers include:
	// - Map part changing tiles
	// - Map part dying or getting damaged
	// - Map part which is door opening/closing
	std::set<Vec3<int>> tilesChangedForVision;
	MissionType mission_type = MissionType::AlienExtermination;
	StateRef<Building> mission_location_building;
	StateRef<Vehicle> mission_location_vehicle;
	Mode mode = Mode::RealTime;
	BattleScore score = {};
	unsigned missionEndTimer = 0;
	bool buildingCanBeDisabled = false;
	bool buildingDisabled = false;
	bool playerWon = false;
	StateRef<Organisation> locationOwner;
	bool loserHasRetreated = false;
	bool winnerHasRetreated = false;

	StateRef<Vehicle> player_craft;

	std::list<sp<BattleMapPart>> map_parts;
	std::list<sp<BattleItem>> items;
	StateRefMap<BattleUnit> units;
	StateRefMap<BattleScanner> scanners;
	std::list<sp<Doodad>> doodads;
	std::set<sp<Projectile>> projectiles;
	StateRefMap<BattleDoor> doors;
	std::set<sp<BattleExplosion>> explosions;
	std::set<sp<BattleHazard>> hazards;
	// Hazard map state (doc/explosions-and-hazards-spec.md 3.2): the next row to update, the
	// original ticks since the last once-a-second effect, OpenApoc ticks not yet run, and 1 once
	// the hazards follow the original's model (0 in older saves)
	int hazardRowCursor = 0;
	int hazardTickCounter = 0;
	unsigned int hazardTicksAccumulated = 0;
	int hazardModel = 0;
	// Not serialized: the hazard of each tile, built by BattleHazardMap::init
	std::vector<sp<BattleHazard>> hazardGrid;

	up<TileMap> map;

	std::list<StateRef<Organisation>> participants;
	std::map<StateRef<Organisation>, int> leadershipBonus;

	AIBlockTactical aiBlock;
	// The original's battle AI; its per-battle state is saved as text in originalAIState and
	// taken back by the AI made after loading
	sp<BattleAIOriginal> originalAI;
	UString originalAIState;

	// Current player in control of the interface (will only change if we're going multiplayer)
	StateRef<Organisation> currentPlayer;
	// Who's turn is it
	StateRef<Organisation> currentActiveOrganisation;
	bool hotseat = false;
	// Turn number
	unsigned int currentTurn = 0;
	// Ticks without action in TB
	unsigned int ticksWithoutAction = 0;
	// The clock of the units' sight jobs (doc/battle-vision-spec.md 6.4): the battle time in real
	// time; in turn-based play it stands still while nothing is going on
	uint64_t sightClock = 0;
	// Ticks without action as ween by org
	std::map<StateRef<Organisation>, unsigned> ticksWithoutSeenAction;
	// Last action location seen by org
	std::map<StateRef<Organisation>, Vec3<int>> lastSeenActionLocation;
	// RF interval (how frequently RFs spawn, in ticks)
	int reinforcementsInterval = 0;
	// RF timer
	int ticksUntilNextReinforcement = 0;
	// Map edges closed to the player's entry by the map's layout, as in allow_entrance bits
	// (north 1, east 2, south 4, west 8; doc/battle-maps-spec.md section 6)
	int closedEntrances = 0;

	// Turn end allowed by current org
	bool turnEndAllowed = false;
	// Low morale units were processed at turn start
	bool lowMoraleProcessed = false;
	// Units queued to get interrupt after this update
	std::map<StateRef<BattleUnit>, int> interruptQueue;
	// Units currently interrupting
	std::map<StateRef<BattleUnit>, int> interruptUnits;

	bool skirmish = false;
	// Test arena battle (main menu): ends straight back to the main menu; not saved
	bool arena = false;
	// The AI also plays the player's units (arena battles); not saved
	bool aiControlsPlayer = false;
	std::map<StateRef<Organisation>, float> relationshipsBeforeSkirmish;
	std::map<StateRef<Organisation>, float> longTermRelationshipsBeforeSkirmish;
	int scoreBeforeSkirmish = 0;
	// Map parts damaged or destroyed: what the building's owner pays for
	// (doc/organisations-spec.md 2)
	int mapPartsDamaged = 0;

	// BattleView and BattleTileView settings, saved here so that we can return to them

	// Need separate one because float does not work
	int battleViewZLevel = 0;
	Vec3<float> battleViewScreenCenter;
	bool battleViewGroupMove = false;
	int battleViewSquadIndex = -1;
	std::list<StateRef<BattleUnit>> battleViewSelectedUnits;

	// Methods

	Battle() = default;
	~Battle();

	void initBattle(GameState &state, bool first = false);
	void initMap();
	bool initialMapCheck(GameState &state, std::list<StateRef<Agent>> agents);
	void initialMapPartRemoval(GameState &state);
	void initialMapPartLinkUp();

	// Save and load messages from cityscape
	void saveMessages(GameState &state);
	void loadMessages(GameState &state);

	void initialUnitSpawn(GameState &state);
	// The original's deployment (doc/first-infestation-spec.md section 7, "Battle set-up"); units
	// that find no spot are removed. False (nothing removed) if no X-COM unit could be placed
	bool initialUnitSpawnOriginal(GameState &state);

	void setMode(Mode mode);

	// Queue relevant los blocks for refresh
	void queuePathfindingRefresh(Vec3<int> tile);

	// Move a group of units in formation
	void groupMove(GameState &state, std::list<StateRef<BattleUnit>> &selectedUnits,
	               Vec3<int> targetLocation, int facingDelta = 0, bool demandGiveWay = false,
	               bool useTeleporter = false);

	int getLosBlockID(int x, int y, int z) const;
	bool getVisible(StateRef<Organisation> org, int x, int y, int z) const;
	void setVisible(StateRef<Organisation> org, int x, int y, int z, bool val = true);

	// Queue tile for vision update
	void queueVisionRefresh(Vec3<int> tile);
	// Whether the map is revealed for this side: the player's alone, as in the original (every
	// side in a hotseat battle)
	bool revealsMapFor(GameState &state, StateRef<Organisation> org) const;

	// Notify scanners about movement at position

	// Notify about action happening
	// Whether a unit has the TUs to react (doc/battle-behaviour-spec.md 1)
	static bool canAffordReaction(BattleUnit &u);
	void notifyAction(Vec3<int> location = {-1, -1, -1}, StateRef<BattleUnit> actorUnit = nullptr);

	// Which of the candidates (battle score, rank number) are promoted, in order, given how many
	// soldiers hold each rank (doc/battle-end-spec.md section 9)
	static std::vector<size_t> pickPromotions(const std::vector<std::pair<int, int>> &candidates,
	                                          std::vector<int> rankCounts);
	int killStrandedUnits(GameState &state, StateRef<Organisation> org, bool preview = false);
	void abortMission(GameState &state);
	void checkMissionEnd(GameState &state, bool retreated, bool forceReCheck = false);
	void checkIfBuildingDisabled(GameState &state);
	bool tryDisableBuilding();
	void refreshLeadershipBonus(StateRef<Organisation> org);
	void spawnReinforcements(GameState &state);

	void handleProjectileHit(GameState &state, sp<Projectile> projectile, bool displayDoodad,
	                         bool playSound, bool expired);

	void update(GameState &state, unsigned int ticks);
	void updateTB(GameState &state);
	void updateRT(GameState &state, unsigned int ticks);
	void updateTBBegin(GameState &state);
	void updateTBEnd(GameState &state);

	void updateProjectiles(GameState &state, unsigned int ticks);
	void updateVision(GameState &state);
	// The units' scheduled sight jobs, each unit on its own count (`0x64B60`): the terrain pass
	// every 54 counts, the bodies and items seen every 36 (doc/battle-vision-spec.md 6.5)
	void updateSightJobs(GameState &state, unsigned int ticks);
	void updatePathfinding(GameState &state, unsigned int ticks);

	// Adding objects to battle

	sp<BattleExplosion> addExplosion(GameState &state, Vec3<int> position,
	                                 StateRef<DoodadType> doodadType,
	                                 StateRef<DamageType> damageType, int power, int depletionRate,
	                                 StateRef<Organisation> ownerOrg,
	                                 StateRef<BattleUnit> ownerUnit = nullptr);
	sp<BattleDoor> addDoor(GameState &state);
	sp<Doodad> placeDoodad(StateRef<DoodadType> type, Vec3<float> position);
	sp<BattleUnit> spawnUnit(GameState &state, StateRef<Organisation> owner,
	                         StateRef<AgentType> agentType, Vec3<float> position,
	                         Vec2<int> facing = {0, 0}, BodyState curState = BodyState::Standing,
	                         BodyState tarState = BodyState::Standing);
	sp<BattleUnit> placeUnit(GameState &state, StateRef<Agent> agent);
	sp<BattleUnit> placeUnit(GameState &state, StateRef<Agent> agent, Vec3<float> position);
	sp<BattleItem> placeItem(GameState &state, sp<AEquipment> item, Vec3<float> position);
	// Marks an item that has just left a unit as seen, as the original does
	// (doc/battle-vision-spec.md 6.6): by the unit's side, and with viewers also by every side
	// that has the unit in view (dropped, thrown or let fall; not launched)
	void markItemLeft(GameState &state, BattleItem &item, BattleUnit &unit, bool viewers);
	sp<BattleScanner> addScanner(GameState &state, AEquipment &item);
	void removeScanner(GameState &state, AEquipment &item);

	static void accuracyAlgorithmBattle(GameState &state, Vec3<float> firePosition,
	                                    Vec3<float> &target, int accuracy, bool cloaked,
	                                    bool thrown = false);

	// Turn based functions

	// Begin new org's turn
	void beginTurn(GameState &state);
	// End current org's turn
	void endTurn(GameState &state);
	// Give interrupt chance to hostile units that see this unit
	// Units whose side has seen the giver get a chance, and so does the unit it acts on
	void giveInterruptChanceToUnits(GameState &state, StateRef<BattleUnit> giver, int reactionValue,
	                                StateRef<BattleUnit> target = {});
	// Give interrupt chance to a unit
	void giveInterruptChanceToUnit(GameState &state, StateRef<BattleUnit> giver,
	                               StateRef<BattleUnit> receiver, int reactionValue);

	// Battle Start Functions

	// To be called when battle in a ufo must be created, before showing battle briefing screen
	static void beginBattle(GameState &state, bool hotseat, StateRef<Organisation> opponent,
	                        std::list<StateRef<Agent>> &player_agents,
	                        const std::map<StateRef<AgentType>, int> *aliens,
	                        StateRef<Vehicle> player_craft, StateRef<Vehicle> target_craft);

	// To be called when battle in a building must be created, before showing battle briefing screen
	static void beginBattle(GameState &state, bool hotseat, StateRef<Organisation> opponent,
	                        std::list<StateRef<Agent>> &player_agents,
	                        const std::map<StateRef<AgentType>, int> *aliens, const int *guards,
	                        const int *civilians, StateRef<Vehicle> player_craft,
	                        StateRef<Building> target_building);

	// To be called when a test arena battle must be created on a given map, with no building or
	// craft; the agents of every side are given
	static void beginArenaBattle(GameState &state, StateRef<BattleMap> map,
	                             StateRef<Organisation> opponent,
	                             std::list<StateRef<Agent>> &agents);

	// To be called when battle must be started, after briefing and squad assign screen
	static void enterBattle(GameState &state);

	// Battle End Functions

	// To be called when battle must be finished, before showing score screen
	static void finishBattle(GameState &state);

	// To be called after battle was finished and before returning to cityscape
	static void exitBattle(GameState &state);

	// Get list of player vehicles in battle
	static const std::list<StateRef<Vehicle>> getPlayerVehicles(GameState &state);

	// Check if cargo carrier is present at player vehicles list
	static const bool isCargoCarrierPresent(const std::list<StateRef<Vehicle>> &playerVehicles);

	// Check if bio carrier is present at player vehicles list
	static const bool isBioCarrierPresent(const std::list<StateRef<Vehicle>> &playerVehicles);

	// Pathfinding functions

  public:
	// Find shortest path, using los blocks as a guide if going far
	std::list<Vec3<int>> findShortestPath(Vec3<int> origin, Vec3<int> destination,
	                                      const BattleUnitTileHelper &canEnterTile,
	                                      bool approachOnly = false, bool ignoreStaticUnits = false,
	                                      bool ignoreMovingUnits = true,
	                                      int iterationLimitDirect = 0, bool forceDirect = false,
	                                      bool ignoreAllUnits = false, float *cost = nullptr,
	                                      float maxCost = 0.0f);

	// Find path over the graph of los blocks
	std::list<int> findLosBlockPath(int origin, int destination, BattleUnitType type,
	                                int iterationLimit = 1000);

  private:
	// The part of findShortestPath that uses LBs
	std::list<Vec3<int>> findShortestPathUsingLB(
	    Vec3<int> origin, Vec3<int> destination, const BattleUnitTileHelper &canEnterTile,
	    bool approachOnly = false, bool ignoreStaticUnits = false, bool ignoreMovingUnits = true,
	    bool ignoreAllUnits = false, float *cost = nullptr, float maxCost = 0.0f);

	// Returns defended base if mission is base defense, returns null otherwise
	static sp<Base> getCurrentDefendedBase(GameState &state);

	// Check if mission is base defense and has storage for specified capacity type
	static bool isBaseDefenseWithStorage(GameState &state,
	                                     const FacilityType::Capacity capacityType);

  private:
	void loadResources(GameState &state);
	void unloadResources(GameState &state);

	void loadImagePacks(GameState &state);
	void unloadImagePacks(GameState &state);

	void loadAnimationPacks(GameState &state);
	void unloadAnimationPacks(GameState &state);

	friend class BattleMap;

  public:
	// Following members are not serialized

	// Timestamp when we last saw a hostile unit
	// We are not saving it because when player loads he may have no recollection of which
	// enemies are hiding where, and so we need to pop notifications again for every enemy
	std::map<StateRef<Organisation>, std::map<StateRef<BattleUnit>, uint64_t>> lastVisibleTime;

	// List of locations for priority spawning of specific agent types
	// we cannot save game in briefing screen so this is not saved
	std::map<StateRef<AgentType>, std::list<Vec3<int>>> spawnLocations;

	// We cannot save game in debriefing screen so these debriefing parameters are not saved

	// List of promoted units
	std::list<StateRef<BattleUnit>> unitsPromoted;
	// List of bio-containment loot
	std::map<StateRef<AEquipmentType>, int> bioLoot;
	// List of cargo bay loot
	std::map<StateRef<AEquipmentType>, int> cargoLoot;

	// Following members are not serialized, but rather are set in initBattle method

	std::set<Vec3<int>> exits;

	sp<BattleCommonImageList> common_image_list;
	sp<BattleCommonSampleList> common_sample_list;

	std::map<StateRef<Organisation>, BattleForces> forces;

	// Vector of indexes to los blocks, each block appears multiple times according to its priority
	std::vector<int> losBlockRandomizer;
	// Vector of indexes to los blocks, for each tile (index is like tile's location in tilemap)
	std::vector<int> tileToLosBlock;
};

}; // namespace OpenApoc
