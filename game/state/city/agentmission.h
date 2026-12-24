#pragma once

#include "game/state/stateobject.h"
#include "game/state/tilemap/tilemap.h"
#include "library/strings.h"
#include "library/vec.h"
#include <list>

namespace OpenApoc
{

static const int SUBWAY_HEIGHT_AGENT = 1;
static const int PICKUP_TIMEOUT = 3 * TICKS_PER_HOUR;

class Agent;
class Tile;
class TileMap;
class Building;
class SceneryTileType;
class City;

class AgentTileHelper : public CanEnterTileHelper
{
  private:
	TileMap &map;

  public:
	AgentTileHelper(TileMap &map);

	bool canEnterTile(Tile *from, Tile *to, bool ignoreStaticUnits = false,
	                  bool ignoreMovingUnits = true, bool ignoreAllUnits = false) const override;

	float pathOverheadAlloawnce() const override;

	// Support 'from' being nullptr for if a vehicle is being spawned in the map
	bool canEnterTile(Tile *from, Tile *to, bool, bool &, float &cost, bool &, bool, bool,
	                  bool) const override;

	float getDistance(Vec3<float> from, Vec3<float> to) const override;

	float getDistance(Vec3<float> from, Vec3<float> toStart, Vec3<float> toEnd) const override;

	// Convert vector direction into index for tube array
	int convertDirection(Vec3<int> dir) const;

	bool isMoveAllowed(Scenery &scenery, int dir) const;
};

class AgentMission
{
  private:
	bool isFinishedInternal(GameState &state, Agent &a);

	bool teleportCheck(GameState &state, Agent &a);

  public:
	AgentMission() = default;

	// Methods used in pathfinding etc.
	bool getNextDestination(GameState &state, Agent &a, Vec3<float> &destPos);
	void update(GameState &state, Agent &a, unsigned int ticks, bool finished = false);
	bool isFinished(GameState &state, Agent &a, bool callUpdateIfFinished = true);
	void start(GameState &state, Agent &a);
	void setPathTo(GameState &state, Agent &a, StateRef<Building> target);
	bool advanceAlongPath(GameState &state, Agent &a, Vec3<float> &destPos);
	// Waits for a taxi to the target, unless Transtellar refuses (doc/city-rules-spec.md 10)
	void requestTaxi(GameState &state, Agent &a);

	// Transtellar is hostile to the agent's owner, or the owner to Transtellar
	static bool taxiRefused(GameState &state, const Agent &a);
	// Sends a Transtellar taxi for an agent waiting in a building; false when none can come now
	static bool callTaxi(GameState &state, Agent &a);

	// Methods to create new missions

	// With no building goes home; everyone walks first (allowTaxi: wait for a taxi at once)
	static AgentMission gotoBuilding(GameState &state, Agent &a,
	                                 StateRef<Building> target = nullptr,
	                                 bool allowTeleporter = false, bool allowTaxi = false);
	static AgentMission awaitPickup(GameState &state, Agent &a, StateRef<Building> target);
	static AgentMission snooze(GameState &state, Agent &a, unsigned int ticks);
	static AgentMission restartNextMission(GameState &state, Agent &a);
	static AgentMission teleport(GameState &state, Agent &a, StateRef<Building> b);
	static AgentMission investigateBuilding(GameState &state, Agent &a, StateRef<Building> target,
	                                        bool allowTeleporter = false, bool allowTaxi = false);
	UString getName();

	enum class MissionType
	{
		GotoBuilding,
		AwaitPickup,
		RestartNextMission,
		Snooze,
		Teleport,
		InvestigateBuilding,
	};

	MissionType type = MissionType::GotoBuilding;

	//  GotoBuilding
	bool allowTeleporter = false;
	bool allowTaxi = false;
	// GotoBuilding AttackBuilding Land Infiltrate
	StateRef<Building> targetBuilding;
	// AwaitPickup, Snooze
	unsigned int timeToSnooze = 0;

	bool cancelled = false;
	// Stopped in the tubes with no way on and in no building: waits there until time is skipped
	// (doc/city-rules-spec.md 10)
	bool stuck = false;

	std::list<Vec3<int>> currentPlannedPath;
};
} // namespace OpenApoc
