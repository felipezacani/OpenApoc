// An X-COM craft ordered to attack a UFO damages it and brings it down, the UFO lands as a wreck
// ("UFO crash landed"), and a craft sent to it starts the recovery (doc/vehicle-ai-spec.md 7,
// doc/city-rules-spec.md 9). The game is stepped as the city screen steps it at its fastest
// normal speed (6 ticks an update).
#include "framework/configfile.h"
#include "framework/event.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "framework/options.h"
#include "framework/stage.h"
#include "game/state/city/base.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/city/vequipment.h"
#include "game/state/gameevent.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "library/strings_format.h"
#include <functional>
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

// Catches the game's events, as the city screen would receive them
class Recorder : public Stage
{
  public:
	std::list<std::pair<GameEventType, StateRef<Vehicle>>> events;
	void begin() override {}
	void pause() override {}
	void resume() override {}
	void finish() override {}
	void update() override {}
	void render() override {}
	bool isTransition() override { return false; }
	void eventOccurred(Event *e) override
	{
		if (auto ge = dynamic_cast<GameVehicleEvent *>(e))
		{
			events.emplace_back(ge->type, ge->vehicle);
		}
	}
	bool seen(GameEventType type, const sp<Vehicle> &v) const
	{
		for (auto &e : events)
		{
			if (e.first == type && e.second == v)
			{
				return true;
			}
		}
		return false;
	}
};
sp<Recorder> recorder;

// A new game from a fixed seed, so the fight plays out the same way each time
sp<GameState> prepare(uint64_t seed)
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->rng.seed(seed);
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

bool hasMission(const Vehicle &v, VehicleMission::MissionType type)
{
	for (auto &m : v.missions)
	{
		if (m.type == type)
		{
			return true;
		}
	}
	return false;
}

sp<Vehicle> playerCraft(GameState &state, const UString &type)
{
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getPlayer() && v.second->type.id == type)
		{
			return v.second;
		}
	}
	return nullptr;
}

// Runs the city for at most the given game time, until the condition holds
bool runUntil(GameState &state, uint64_t ticks, std::function<bool()> condition)
{
	const uint64_t end = state.gameTime.getTicks() + ticks;
	while (state.gameTime.getTicks() < end)
	{
		state.update(6);
		fw().processEvents();
		if (condition())
		{
			return true;
		}
	}
	return false;
}

void checkIntercept(const UString &craftType, const UString &ufoType, uint64_t seed)
{
	auto state = prepare(seed);
	recorder->events.clear();
	auto craft = playerCraft(*state, craftType);
	auto transport = playerCraft(*state, "VEHICLETYPE_VALKYRIE_INTERCEPTOR");
	check(craft && transport, "the player starts with a " + craftType + " and a Valkyrie");
	if (!craft || !transport)
	{
		return;
	}
	// Soldiers aboard the Valkyrie at the base, as a recovery needs
	for (auto &a : state->agents)
	{
		if (a.second->owner == state->getPlayer() &&
		    a.second->type->role == AgentType::Role::Soldier && transport->currentAgents.size() < 4)
		{
			a.second->enterVehicle(*state, {state.get(), transport});
		}
	}
	// The UFO a little way off the craft's base, at the height UFOs fly
	const Vec3<float> base = craft->position;
	auto ufo =
	    state->current_city->placeVehicle(*state, {state.get(), ufoType}, state->getAliens(),
	                                      Vec3<float>{base.x + 15.0f, base.y + 15.0f, 9.5f}, 0.0f);
	const int startHealth = ufo->health;
	craft->setMission(*state, VehicleMission::attackVehicle(*state, *craft, {state.get(), ufo}));

	const bool down = runUntil(*state, 10 * TICKS_PER_MINUTE,
	                           [&]() { return ufo->crashed || ufo->isDead() || craft->isDead(); });
	check(ufo->health < startHealth, format("{0} damages {1}", craftType, ufoType));
	check(down && ufo->crashed && !ufo->isDead(),
	      format("{0} brings {1} down (health {2} of {3}, crash constitution {4})", craftType,
	             ufoType, ufo->health, startHealth, ufo->type->crash_health));
	if (!ufo->crashed)
	{
		return;
	}
	const bool landed = runUntil(*state, 10 * TICKS_PER_MINUTE, [&]()
	                             { return !hasMission(*ufo, VehicleMission::MissionType::Crash); });
	check(landed && ufo->tileObject && hasMission(*ufo, VehicleMission::MissionType::SelfDestruct),
	      format("{0} lands as a wreck", ufoType));
	check(recorder->seen(GameEventType::UfoCrashed, ufo), "\"UFO crash landed\" is reported");

	// Recovery: the Valkyrie flies there and the recovery begins
	check(VehicleMission::canRecoverVehicle(*state, *transport, *ufo),
	      "the wreck can be recovered");
	transport->setMission(*state,
	                      VehicleMission::recoverVehicle(*state, *transport, {state.get(), ufo}));
	const bool begun = runUntil(*state, 20 * TICKS_PER_MINUTE, [&]()
	                            { return recorder->seen(GameEventType::UfoRecoveryBegin, ufo); });
	check(begun, format("the recovery of {0} begins", ufoType));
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
	recorder = mksp<Recorder>();
	fw.stageQueueCommand({StageCmd::Command::PUSH, recorder});
	fw.processStageCommands();

	// The game seeds its random numbers from the clock unless told not to
	config().set(Options::optionSeedRng.getKey(), false);
	checkIntercept("VEHICLETYPE_PHOENIX_HOVERCAR", "VEHICLETYPE_ALIEN_SCOUT", 1);
	checkIntercept("VEHICLETYPE_VALKYRIE_INTERCEPTOR", "VEHICLETYPE_ALIEN_PROBE", 1);
	config().set(Options::optionSeedRng.getKey(), true);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_ufo_intercept passed");
	return EXIT_SUCCESS;
}
