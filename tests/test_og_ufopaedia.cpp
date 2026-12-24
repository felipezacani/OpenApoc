// The Ufopaedia's sections, entries and stat pages, and the service record's Improvement, as in
// the original (doc/ufopaedia-spec.md, doc/agent-screens-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/city/ufopaedia.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/agent.h"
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
	state->fillPlayerStartingProperty();
	return state;
}

// Section order (spec section 1)
void checkSections(GameState &state)
{
	const std::vector<UString> expected = {"PAEDIACATEGORY_ORGANISATIONS",
	                                       "PAEDIACATEGORY_VEHICLES",
	                                       "PAEDIACATEGORY_VEHICLE_EQUIPMENT",
	                                       "PAEDIACATEGORY_EQUIPMENT",
	                                       "PAEDIACATEGORY_BASE_FACILITIES",
	                                       "PAEDIACATEGORY_ALIEN_CRAFT",
	                                       "PAEDIACATEGORY_ALIENS",
	                                       "PAEDIACATEGORY_THE_ALIEN_DIMENSION",
	                                       "PAEDIACATEGORY_BUILDINGS"};
	const auto sections = UfopaediaCategory::getSectionOrder(state);
	check(sections.size() == state.ufopaedia.size(), "every section is in the order");
	for (size_t i = 0; i < expected.size() && i < sections.size(); i++)
	{
		check(sections[i] == state.ufopaedia[expected[i]],
		      format("section {0} is {1}", i, expected[i]));
	}
}

std::vector<UString> entriesOf(GameState &state, const UString &category)
{
	std::vector<UString> ids;
	for (const auto &e : state.ufopaedia[category]->entries)
	{
		ids.push_back(e.id);
	}
	return ids;
}

// Entry order within sections (spec section 2)
void checkEntries(GameState &state)
{
	const auto aliens = entriesOf(state, "PAEDIACATEGORY_ALIENS");
	check(aliens.size() >= 4 && aliens[0] == "PAEDIAENTRY_BRAINSUCKER_POD" &&
	          aliens[1] == "PAEDIAENTRY_BRAINSUCKER" &&
	          aliens[2] == "PAEDIAENTRY_BRAINSUCKER_AUTOPSY" &&
	          aliens[3] == "PAEDIAENTRY_MULTIWORM_EGG",
	      "aliens start with the Brainsucker Pod, Brainsucker, its autopsy, Multiworm Egg");

	const auto buildings = entriesOf(state, "PAEDIACATEGORY_BUILDINGS");
	check(buildings.size() == 30 && buildings[0] == "PAEDIAENTRY_SENATE" &&
	          buildings[8] == "PAEDIAENTRY_SENSODROME" &&
	          buildings[29] == "PAEDIAENTRY_TEMPLE_OF_SIRIUS",
	      "buildings go by function: Senate first, Sensodrome ninth, Temple of Sirius last");

	const auto craft = entriesOf(state, "PAEDIACATEGORY_ALIEN_CRAFT");
	check(craft.size() == 13 && craft[0] == "PAEDIAENTRY_ALIEN_PROBE" &&
	          craft[9] == "PAEDIAENTRY_ALIEN_MOTHERSHIP" &&
	          craft[10] == "PAEDIAENTRY_ALIEN_CRAFT_PROPULSION",
	      "UFOs go Probe to Mothership, then propulsion, control and energy");

	const auto orgs = entriesOf(state, "PAEDIACATEGORY_ORGANISATIONS");
	check(orgs.size() == 27 && orgs[0] == "PAEDIAENTRY_X-COM" && orgs[1] == "PAEDIAENTRY_ALIEN" &&
	          orgs[2] == "PAEDIAENTRY_GOVERNMENT",
	      "organisations start with X-COM, Alien, Government");
}

// The Bio-Transport Module page is open from the start (spec section 4)
void checkBioTransport(GameState &state)
{
	check(state.ufopaedia_entries["PAEDIAENTRY_BIO_TRANSPORT_MODULE"]->isVisible(),
	      "the Bio-Transport Module page is visible in a new game");
	check(!state.ufopaedia_entries["PAEDIAENTRY_BIOTRANS"]->isVisible(),
	      "the Biotrans vehicle page still needs research");
}

// Building pages (spec section 3.5)
void checkBuildings(GameState &state)
{
	auto senate = UfopaediaEntry::getBuildingFunction(state, "PAEDIAENTRY_SENATE");
	check(senate && senate->infiltrationSpeed == 5 &&
	          UfopaediaEntry::getInfiltrationPotential(senate->infiltrationSpeed) == "Very high",
	      "the Senate's infiltration potential is Very high");
	auto apartments = UfopaediaEntry::getBuildingFunction(state, "PAEDIAENTRY_APARTMENTS");
	check(apartments &&
	          UfopaediaEntry::getInfiltrationPotential(apartments->infiltrationSpeed) == "Average",
	      "the Apartments' infiltration potential is Average");
	auto tubes = UfopaediaEntry::getBuildingFunction(state, "PAEDIAENTRY_PEOPLE_TUBES");
	check(tubes && UfopaediaEntry::getInfiltrationPotential(tubes->infiltrationSpeed).empty(),
	      "the People Tubes page has no infiltration line");
	check(UfopaediaEntry::getInfiltrationPotential(1) == "Very low" &&
	          UfopaediaEntry::getInfiltrationPotential(2) == "Low" &&
	          UfopaediaEntry::getInfiltrationPotential(4) == "High",
	      "speeds 1, 2 and 4 are Very low, Low and High");
	int withoutFunction = 0;
	for (const auto &e : state.ufopaedia["PAEDIACATEGORY_BUILDINGS"]->entries)
	{
		if (!UfopaediaEntry::getBuildingFunction(state, e.id))
		{
			withoutFunction++;
		}
	}
	check(withoutFunction == 0, "every building page has its building function");
}

// Armour pages (spec section 3.3)
void checkArmour(GameState &state)
{
	auto body = state.agent_equipment["AEQUIPMENTTYPE_MEGAPOL_BODY_ARMOR"];
	const auto pieces = UfopaediaEntry::getArmourSet(state, *body);
	const std::vector<UString> expected = {
	    "AEQUIPMENTTYPE_MEGAPOL_LEG_ARMOR", "AEQUIPMENTTYPE_MEGAPOL_BODY_ARMOR",
	    "AEQUIPMENTTYPE_MEGAPOL_RIGHT_ARM_ARMOR", "AEQUIPMENTTYPE_MEGAPOL_LEFT_ARM_ARMOR",
	    "AEQUIPMENTTYPE_MEGAPOL_HELMET"};
	check(pieces.size() == expected.size(), "the Megapol set has five pieces");
	int weight = 0;
	for (size_t i = 0; i < pieces.size() && i < expected.size(); i++)
	{
		check(pieces[i] == state.agent_equipment[expected[i]],
		      format("Megapol piece {0} is {1}", i, expected[i]));
		weight += pieces[i]->weight;
	}
	check(weight == 55, format("the Megapol set weighs 55 (got {0})", weight));
	check(pieces.size() == 5 && pieces[0]->armor == 42 && pieces[1]->armor == 45 &&
	          pieces[2]->armor == 38 && pieces[3]->armor == 38 && pieces[4]->armor == 44,
	      "Megapol protection is 42, 45, 38, 38, 44");

	auto xcom = state.agent_equipment["AEQUIPMENTTYPE_X-COM_BODY_SHIELD"];
	int xcomWeight = 0;
	for (const auto &p : UfopaediaEntry::getArmourSet(state, *xcom))
	{
		xcomWeight += p->weight;
	}
	check(xcomWeight == 7, format("the X-COM shield set weighs 7 (got {0})", xcomWeight));

	auto pistol = state.agent_equipment["AEQUIPMENTTYPE_MEGAPOL_LAWPISTOL"];
	check(UfopaediaEntry::getArmourSet(state, *pistol).empty(), "a weapon has no armour set");
}

// The Dimension Shifter page shows its item (spec section 3.2)
void checkVehicleEquipment(GameState &state)
{
	auto entry = state.ufopaedia_entries["PAEDIAENTRY_DIMENSION_SHIFTER"];
	check(entry->data_type == UfopaediaEntry::Data::VehicleEquipment &&
	          entry->data_id == "VEQUIPMENTTYPE_DIMENSION_SHIFTER",
	      "the Dimension Shifter page shows the Dimension Shifter");
	check(state.vehicle_equipment["VEQUIPMENTTYPE_DIMENSION_SHIFTER"]->dimensionShifting,
	      "the Dimension Shifter shifts dimensions");
}

// The service record's Improvement (agent-screens-spec section 1)
void checkImprovement(GameState &state)
{
	auto agent =
	    state.agent_generator.createAgent(state, state.getPlayer(), AgentType::Role::Soldier);
	agent->current_stats = agent->initial_stats;
	check(agent->getImprovement() == 0, "a new agent has improved 0%");

	auto total = [](const AgentStats &s)
	{
		return s.health + s.accuracy + s.reactions + s.speed + s.getDisplayStaminaValue() +
		       s.bravery + s.strength + s.psi_energy + s.psi_attack + s.psi_defence;
	};
	const int initial = total(agent->initial_stats);
	// Raise health by a tenth of the total: +10%
	agent->current_stats.health += initial / 10;
	const int expected = total(agent->current_stats) * 100 / initial - 100;
	check(agent->getImprovement() == expected,
	      format("improvement {0}% (expected {1}%)", agent->getImprovement(), expected));
	check(expected >= 9 && expected <= 10, "a tenth more is about 10%");

	// Wounds do not count: health counts at its maximum
	agent->modified_stats.health = 1;
	check(agent->getImprovement() == expected, "wounds do not change the improvement");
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

	auto state = prepare();
	checkSections(*state);
	checkEntries(*state);
	checkBioTransport(*state);
	checkBuildings(*state);
	checkArmour(*state);
	checkVehicleEquipment(*state);
	checkImprovement(*state);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_ufopaedia passed");
	return EXIT_SUCCESS;
}
