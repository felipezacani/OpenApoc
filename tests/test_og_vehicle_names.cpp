// Vehicle numbers and names as in the original (doc/city-rules-spec.md 14)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/research.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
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

void checkNames()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	auto &city = state->current_city;
	StateRef<VehicleType> hawkType = {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"};
	StateRef<VehicleType> policeType = {state.get(), "VEHICLETYPE_POLICE_HOVERCAR"};
	StateRef<VehicleType> probeType = {state.get(), "VEHICLETYPE_ALIEN_PROBE"};
	StateRef<Organisation> megapol = {state.get(), "ORG_MEGAPOL"};

	// X-COM counts its own craft per type
	const unsigned hawks = hawkType->numCreated;
	const unsigned serial = state->vehicleSerial;
	auto hawk = city->createVehicle(*state, hawkType, state->getPlayer());
	check(hawk->name == format("{0} {1}", hawkType->name, hawks + 1), "X-COM's next Hawk number");
	check(state->vehicleSerial == serial + 1, "X-COM's craft use up a serial too");

	// Everyone else takes the shared serial
	auto police = city->createVehicle(*state, policeType, megapol);
	check(police->name == format("{0} {1}", policeType->name, serial + 1),
	      "an organisation's craft is numbered by the serial");
	auto hawk2 = city->createVehicle(*state, hawkType, state->getPlayer());
	check(hawk2->name == format("{0} {1}", hawkType->name, hawks + 2),
	      "X-COM's numbers ignore other owners");

	// An alien craft of a type not researched is "UFO n", and keeps the name
	StateRef<ResearchTopic> ufoTopic = {state.get(), "RESEARCH_UFO_TYPE_1"};
	check(!ufoTopic->isComplete(), "the Probe is not researched at the start");
	const unsigned probeSerial = state->vehicleSerial;
	auto probe = city->createVehicle(*state, probeType, state->getAliens());
	check(probe->name == format("UFO {0}", probeSerial), "an unknown UFO is UFO n");
	ufoTopic->forceComplete();
	auto probe2 = city->createVehicle(*state, probeType, state->getAliens());
	check(probe2->name == format("{0} {1}", probeType->name, probeSerial + 1),
	      "a known UFO has its type name");
	check(probe->name == format("UFO {0}", probeSerial), "a name is fixed when made");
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

	checkNames();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_vehicle_names passed");
	return EXIT_SUCCESS;
}
