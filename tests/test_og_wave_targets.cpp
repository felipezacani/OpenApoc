// How the aliens' UFO waves pick their targets, and bases known to the aliens, as in the original
// (doc/wave-targets-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/city/baselayout.h"
#include "game/state/rules/city/ufoincursion.h"
#include "game/state/rules/city/ufomissionpreference.h"
#include "game/state/rules/city/vehicleaiprofile.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/doodad.h"
#include "game/state/shared/organisation.h"
#include <climits>
#include <cmath>
#include <cstdio>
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
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

StateRef<Base> firstBase(GameState &state) { return {&state, state.player_bases.begin()->first}; }

// A new base in another Government building with a base layout
StateRef<Base> newBase(GameState &state, const UString &id)
{
	for (auto &b : state.current_city->buildings)
	{
		if (!b->base && b->base_layout && b->owner == state.getGovernment() &&
		    b->isAtLeastTenPercentIntact())
		{
			auto base = mksp<Base>(state, b);
			base->name = id;
			state.player_bases[Base::getPrefix() + id] = base;
			b->base = {&state, base};
			b->owner = state.getPlayer();
			return b->base;
		}
	}
	return {};
}

int aliensIn(const Building &b)
{
	int n = 0;
	for (auto &c : b.current_crew)
	{
		n += c.second;
	}
	return n;
}

// Slots: the lowest free one; old saves get them in founding order
void checkSlots()
{
	auto state = prepare();
	auto first = firstBase(*state);
	check(first->slot == 0, format("the first base has slot 0 ({0})", first->slot));
	check(!first->knownToAliens, "a new base is not known to the aliens");
	auto second = newBase(*state, "2");
	auto third = newBase(*state, "3");
	check(second && second->slot == 1, "the second base has slot 1");
	check(third && third->slot == 2, "the third base has slot 2");
	if (!second || !third)
	{
		return;
	}
	auto building = second->building;
	second->knownToAliens = true;
	second->die(*state, false);
	auto fourth = newBase(*state, "4");
	check(fourth && fourth->slot == 1, "a base founded after a loss takes the freed slot");
	// The base founded in the lost one's building starts unknown
	if (fourth && fourth->building == building)
	{
		check(!fourth->knownToAliens, "a base founded in the slot starts unknown");
	}
	for (auto &b : state->player_bases)
	{
		b.second->slot = -1;
	}
	auto slots = Base::slots(*state);
	check(slots.size() == 3 && first->slot == 0 && third->slot == 1 && fourth->slot == 2,
	      "bases from an old save get slots in founding order");
}

// A source building whose aliens can move into the base's building
StateRef<Building> neighbourOf(GameState &state, StateRef<Building> target)
{
	for (auto &b : state.current_city->buildings)
	{
		if (b == target || b->base)
		{
			continue;
		}
		for (int i = 0; i < 60; i++)
		{
			if (b->pickAlienMovementTarget(state) == target)
			{
				return b;
			}
		}
	}
	return {};
}

// Aliens moving into a base's building make it known: hourly, random(100) < 5 x moved; after a
// battle, random(100) < 5 x count, per species
void checkKnownByMovement()
{
	auto state = prepare();
	auto base = firstBase(*state);
	auto source = neighbourOf(*state, base->building);
	check((bool)source, "a building next to the base");
	if (!source)
	{
		return;
	}
	StateRef<AgentType> brainsucker{state.get(), "AGENTTYPE_BRAINSUCKER"};
	int hourlyHits = 0, battleHits = 0;
	for (int i = 0; i < 400 && (hourlyHits < 3 || battleHits < 3); i++)
	{
		base->knownToAliens = false;
		base->building->current_crew.clear();
		source->current_crew.clear();
		// At least 40 move, always (15 + 3 x 40 > 100), and 5 x 40 > 100
		source->current_crew[brainsucker] = 100;
		source->alienMovement(*state);
		const bool arrived = aliensIn(*base->building) > 0;
		hourlyHits += arrived;
		check(base->knownToAliens == arrived,
		      "hourly movement: the base becomes known when aliens move into its building");

		base->knownToAliens = false;
		base->building->current_crew.clear();
		source->current_crew.clear();
		source->current_crew[brainsucker] = 25;
		source->moveAllAliensAway(*state);
		const bool relocated = aliensIn(*base->building) > 0;
		battleHits += relocated;
		check(base->knownToAliens == relocated,
		      "after a battle: the base becomes known when aliens move into its building");
	}
	check(hourlyHits > 0 && battleHits > 0, "aliens moved into the base's building");

	// Fewer aliens: n moved make it known in 5n of 101 cases
	float expected = 0;
	int known = 0, moved = 0;
	for (int i = 0; i < 12000; i++)
	{
		base->knownToAliens = false;
		base->building->current_crew.clear();
		source->current_crew.clear();
		// 8 to 14 move
		source->current_crew[brainsucker] = 20;
		source->alienMovement(*state);
		const int n = aliensIn(*base->building);
		if (n > 0)
		{
			moved++;
			known += base->knownToAliens;
			expected += 5.0f * n / 101.0f;
		}
	}
	LogWarning("Aliens moved into the base's building {0} times; known {1}, expected {2}", moved,
	           known, expected);
	check(moved >= 200 && std::abs(known - expected) < 5 * std::sqrt(expected),
	      "n aliens moved make the base known in 5n of 101 cases");
}

sp<Vehicle> placeUfo(GameState &state, StateRef<Building> building)
{
	const auto c = building->getOriginalCentre();
	auto ufo = state.current_city->placeVehicle(
	    state, {&state, "VEHICLETYPE_ALIEN_PROBE"}, state.getAliens(),
	    Vec3<float>{c.x + 0.5f, c.y + 0.5f, state.current_city->size.z - 0.5f}, 0.0f);
	ufo->setAIProfile(state, VehicleAIProfile::UFO_BASE_ATTACK);
	return ufo;
}

// An attack-base (or infiltrating) UFO above the building arrives and leaves
sp<Vehicle> arrive(GameState &state, StateRef<Building> building, bool subvert = true)
{
	auto ufo = placeUfo(state, building);
	ufo->setMission(state,
	                VehicleMission::infiltrateOrSubvertBuilding(state, *ufo, subvert, building));
	for (int i = 0; i < 80 && !ufo->givingUp; i++)
	{
		ufo->update(state, TICKS_PER_SECOND / 4);
	}
	check(ufo->givingUp, format("the attack-base UFO over {0} gives up", building->name));
	return ufo;
}

// One UFO of each wave goes for a known base; the others for a random building anywhere
void checkTargets()
{
	auto state = prepare();
	auto first = firstBase(*state);
	auto second = newBase(*state, "2");
	if (!second)
	{
		check(false, "a second base");
		return;
	}
	auto ufo = placeUfo(*state, first->building);
	auto aliens = state->getAliens();

	// Nothing known: never the flag
	state->alienWaveTookKnownBase = false;
	VehicleMission::pickBaseAttackTarget(*state, *ufo);
	check(!state->alienWaveTookKnownBase, "no known base: no UFO takes one");

	first->knownToAliens = true;
	state->alienWaveTookKnownBase = false;
	auto target = VehicleMission::pickBaseAttackTarget(*state, *ufo);
	check(target == first->building, "the wave's first attack-base UFO goes for the known base");
	check(state->alienWaveTookKnownBase, "the wave has taken its known base");
	int atBase = 0;
	std::set<StateRef<Building>> others;
	for (int i = 0; i < 100; i++)
	{
		auto t = VehicleMission::pickBaseAttackTarget(*state, *ufo);
		check((bool)t, "the others get a building");
		if (!t)
		{
			continue;
		}
		atBase += t == first->building;
		others.insert(t);
		check(aliens->getRelationTo(t->owner) < 75.0f && !t->owner->takenOver,
		      "the others go for a building the aliens neither like nor hold");
	}
	check(atBase < 10 && others.size() > 30,
	      format("the others go for random buildings ({0} at the base, {1} buildings)", atBase,
	             others.size()));
	// The fallback reaches buildings far from the UFO: anywhere in the city
	int far = 0;
	const auto c = first->building->getOriginalCentre();
	for (auto &t : others)
	{
		const auto o = t->getOriginalCentre();
		far += std::abs(o.x - c.x) + std::abs(o.y - c.y) > 30;
	}
	check(far > 0, "the others go anywhere in the city");

	// Two known bases in slots 0 and 1: from a random slot of 16 on, the first known one, so the
	// second in 1 of 16 cases
	second->knownToAliens = true;
	int secondPicks = 0;
	const int trials = 1600;
	for (int i = 0; i < trials; i++)
	{
		state->alienWaveTookKnownBase = false;
		secondPicks += VehicleMission::pickBaseAttackTarget(*state, *ufo) == second->building;
	}
	LogWarning("Second known base picked {0} of {1} times", secondPicks, trials);
	check(secondPicks > 50 && secondPicks < 160,
	      "with bases in slots 0 and 1 known, the second is picked in 1 of 16 cases");
	ufo->die(*state, true);
}

// Arrival: a base defence at a known base, a base marked known elsewhere; never a deposit or an
// infiltration
void checkArrival()
{
	auto state = prepare();
	auto first = firstBase(*state);
	auto second = newBase(*state, "2");
	if (!second)
	{
		check(false, "a second base");
		return;
	}
	auto secondBuilding = second->building;

	// An unknown empty base: marked known, nothing else (the first infested building may be
	// either base's)
	const int secondCrew = aliensIn(*secondBuilding);
	const int firstCrew = aliensIn(*first->building);
	arrive(*state, secondBuilding);
	check((bool)secondBuilding->base, "an unknown base is not attacked");
	check(secondBuilding->base && secondBuilding->base->knownToAliens,
	      "a UFO arriving at an unknown base marks it known");
	check(aliensIn(*secondBuilding) == secondCrew, "nothing deposited at the unknown base");

	// The known base with its starting people: the base defence starts, the base stays
	check(first->hasDefenders(), "the first base has people");
	first->knownToAliens = true;
	arrive(*state, first->building);
	check(state->player_bases.size() == 2, "a defended base is not lost");
	check(first->knownToAliens, "the base stays known");
	check(aliensIn(*first->building) == firstCrew, "nothing deposited at the known base");

	// The known empty base: lost at once
	arrive(*state, secondBuilding);
	check(!secondBuilding->base && state->player_bases.size() == 1,
	      "a known base with nobody to defend it is lost");

	// Ordinary buildings: no deposit, no infiltration
	int visited = 0;
	for (auto &b : state->current_city->buildings)
	{
		if (b->base || !b->owner || b->owner == state->getAliens() || visited >= 50)
		{
			continue;
		}
		visited++;
		const int infiltration = b->owner->infiltrationValue;
		const int crew = aliensIn(*b);
		arrive(*state, b);
		check(b->owner->infiltrationValue == infiltration,
		      format("no infiltration of {0}'s owner", b->name));
		check(aliensIn(*b) == crew, format("nothing deposited in {0}", b->name));
	}
	check(visited == 50, "50 buildings visited");
}

// Defenders: anyone in the building, agents in a craft parked there
void checkDefenders()
{
	auto state = prepare();
	auto second = newBase(*state, "2");
	if (!second)
	{
		check(false, "a second base");
		return;
	}
	check(!second->hasDefenders(), "a new base has nobody");
	StateRef<Agent> soldier, scientist;
	for (auto &a : state->agents)
	{
		if (a.second->owner != state->getPlayer())
		{
			continue;
		}
		if (!soldier && a.second->type->role == AgentType::Role::Soldier)
		{
			soldier = {state.get(), a.first};
		}
		if (!scientist && a.second->type->role != AgentType::Role::Soldier)
		{
			scientist = {state.get(), a.first};
		}
	}
	if (!soldier || !scientist)
	{
		check(false, "a soldier and a scientist");
		return;
	}
	auto craft =
	    state->current_city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                                      state->getPlayer(), second->building);
	StateRef<Vehicle> craftRef{state.get(), craft};
	scientist->enterVehicle(*state, craftRef);
	check(!second->hasDefenders(), "staff in a parked craft do not defend");
	soldier->enterVehicle(*state, craftRef);
	check(second->hasDefenders(), "an agent in a parked craft defends");
	soldier->enterBuilding(*state, firstBase(*state)->building);
	scientist->enterBuilding(*state, second->building);
	check(second->hasDefenders(), "staff in the building defend");

	// So an attack on the base starts a defence instead of losing it
	auto building = second->building;
	scientist->enterBuilding(*state, firstBase(*state)->building);
	soldier->enterVehicle(*state, craftRef);
	arrive(*state, building, false);
	check((bool)building->base, "a base with an agent in a parked craft is not lost");
}

// An organisation's raid on a base starts at the next minute
void checkRaid()
{
	auto state = prepare();
	auto second = newBase(*state, "2");
	if (!second)
	{
		check(false, "a second base");
		return;
	}
	auto building = second->building;
	StateRef<Organisation> raider;
	for (auto &o : state->organisations)
	{
		if (o.first != state->getPlayer().id && o.first != state->getAliens().id)
		{
			raider = {state.get(), o.first};
			break;
		}
	}
	Organisation::RaidMission raid(state->gameTime.getTicks(), OrganisationRaid::Type::Raid,
	                               building);
	raid.execute(*state, state->current_city, raider);
	check((bool)building->base, "the raided base is not lost at once");
	const auto start = state->gameTime.getTicks();
	while (building->base && state->gameTime.getTicks() < start + 2 * TICKS_PER_MINUTE)
	{
		state->update(TICKS_PER_SECOND);
	}
	const auto took = state->gameTime.getTicks() - start;
	LogWarning("The raid started after {0} ticks", took);
	check(!building->base, "the empty base is lost when the raid starts");
	check(took > 0 && took <= TICKS_PER_MINUTE + TICKS_PER_SECOND,
	      format("the raid starts at the next minute ({0} ticks)", took));
}

// Each gate's attack building: 200 - distance to the corner - the aliens' attitude + random(100),
// best score kept per gate only
void checkGateTargets()
{
	auto state = prepare();
	auto city = state->current_city;
	auto aliens = state->getAliens();
	// Two buildings far apart
	StateRef<Building> a, b;
	int longest = 0;
	for (auto &x : city->buildings)
	{
		for (auto &y : city->buildings)
		{
			const int dx = std::abs(x->bounds.p0.x - y->bounds.p0.x);
			const int dy = std::abs(x->bounds.p0.y - y->bounds.p0.y);
			const int d = 2 * std::max(dx, dy) + std::min(dx, dy);
			if (d > longest && x->isAtLeastTenPercentIntact() && y->isAtLeastTenPercentIntact())
			{
				longest = d;
				a = x;
				b = y;
			}
		}
	}
	check(longest > 150, format("two buildings far apart ({0})", longest));
	// The aliens hate the owners of the two and nearly like everyone else's
	std::vector<StateRef<Organisation>> orgs;
	for (auto &o : state->organisations)
	{
		if (o.first != state->getPlayer().id && o.first != state->getAliens().id &&
		    !o.second->takenOver)
		{
			orgs.emplace_back(state.get(), o.first);
		}
	}
	for (auto &x : city->buildings)
	{
		x->owner = orgs[0];
	}
	a->owner = orgs[1];
	b->owner = orgs[2];
	aliens->current_relations[orgs[0]] = 74;
	aliens->current_relations[orgs[1]] = -100;
	aliens->current_relations[orgs[2]] = -100;

	check(city->portals.size() == 3, format("three gates ({0})", city->portals.size()));
	if (city->portals.size() < 3)
	{
		return;
	}
	auto placeGates = [&]()
	{
		// Above the buildings, so that a gate that cannot move does not hold a UFO inside one
		const float z = city->size.z - 0.5f;
		city->portals[0]->setPosition({a->bounds.p0.x + 0.5f, a->bounds.p0.y + 0.5f, z});
		city->portals[1]->setPosition({b->bounds.p0.x + 0.5f, b->bounds.p0.y + 0.5f, z});
		city->portals[2]->setPosition({b->bounds.p0.x + 0.5f, b->bounds.p0.y + 0.5f, z - 2.0f});
	};
	// Scored per gate: from b's corner b always wins, whatever a scored from gate 0
	for (int i = 0; i < 50; i++)
	{
		check(state->scoreAlienAttackTarget(*city, {a->bounds.p0.x, a->bounds.p0.y}) == a,
		      "from a's corner a wins");
		check(state->scoreAlienAttackTarget(*city, {b->bounds.p0.x, b->bounds.p0.y}) == b,
		      "from b's corner b wins");
	}
	// Allied with the aliens or held by them: never
	aliens->current_relations[orgs[2]] = 75;
	check(state->scoreAlienAttackTarget(*city, {b->bounds.p0.x, b->bounds.p0.y}) != b,
	      "not a building of an organisation allied with the aliens");
	aliens->current_relations[orgs[2]] = -100;
	orgs[2]->takenOver = true;
	check(state->scoreAlienAttackTarget(*city, {b->bounds.p0.x, b->bounds.p0.y}) != b,
	      "not a building of an organisation the aliens hold");
	orgs[2]->takenOver = false;

	// Attack waves score the gates where they were before they move; each gate on its own, so
	// gates 1 and 2 never keep a's score from gate 0
	StateRef<City> alienCity{state.get(), "CITYMAP_ALIEN"};
	for (auto &t : state->vehicle_types)
	{
		if (t.second->type == VehicleType::Type::UFO && t.second->aiTypeIndex >= 0)
		{
			for (int i = 0; i < 20; i++)
			{
				alienCity->placeVehicle(*state, {state.get(), t.first}, aliens);
			}
		}
	}
	for (auto &p : state->ufo_mission_preference)
	{
		p.second->missionList = {UFOIncursion::PrimaryMission::Attack};
	}
	for (int wave = 0; wave < 8; wave++)
	{
		placeGates();
		state->alienGateTargets.clear();
		state->invasion();
		check(state->alienGateTargets.size() == 3 && state->alienGateTargets[0] == a &&
		          state->alienGateTargets[1] == b && state->alienGateTargets[2] == b,
		      format("wave {0}: the gate buildings", wave));
	}

	// The attack UFOs come out and go for their gate's building (the first target each is seen
	// with: later a UFO may take another one)
	std::map<UString, StateRef<Building>> firstTargets;
	for (int i = 0; i < 160; i++)
	{
		state->update(TICKS_PER_SECOND / 4);
		for (auto &v : state->vehicles)
		{
			auto &ufo = *v.second;
			if (ufo.owner == aliens && ufo.city == city && !ufo.missions.empty() &&
			    ufo.missions.front().type == VehicleMission::MissionType::AttackBuilding &&
			    firstTargets.find(v.first) == firstTargets.end())
			{
				firstTargets[v.first] = ufo.missions.front().targetBuilding;
			}
		}
	}
	for (auto &t : firstTargets)
	{
		check(t.second == a || t.second == b, format("{0} attacks its gate's building ({1})",
		                                             t.first, t.second ? t.second->name : "none"));
	}
	LogWarning("{0} attack UFOs out of the gates", firstTargets.size());
	check(firstTargets.size() >= 8,
	      format("attack UFOs out of the gates ({0})", firstTargets.size()));
}

// Destroyed buildings lose their aliens when tested
void checkDestroyedWipes()
{
	auto state = prepare();
	StateRef<AgentType> brainsucker{state.get(), "AGENTTYPE_BRAINSUCKER"};
	auto base = firstBase(*state);
	auto source = neighbourOf(*state, base->building);
	if (!source)
	{
		check(false, "a building next to the base");
		return;
	}
	auto target = base->building;
	target->current_crew.clear();
	target->current_crew[brainsucker] = 5;
	check(!target->checkDestroyed() && aliensIn(*target) == 5,
	      "an intact building keeps its aliens");
	const int structure = target->originalStructure;
	target->originalStructure = INT_MAX / 20;
	source->pickAlienMovementTarget(*state);
	check(aliensIn(*target) == 0,
	      "a destroyed building found by a movement check loses its aliens");
	target->originalStructure = structure;
}

// The known flag and slot are saved
void checkSaveLoad()
{
	auto state = prepare();
	auto first = firstBase(*state);
	auto second = newBase(*state, "2");
	if (!second)
	{
		check(false, "a second base");
		return;
	}
	second->knownToAliens = true;
	// Two gate targets, one of them none
	auto gateTarget = state->current_city->buildings.front();
	state->alienGateTargets = {gateTarget, {}};
	const UString saveName = "test_og_wave_targets_save";
	check(state->saveGame(saveName), "saved");
	auto loaded = mksp<GameState>();
	check(loaded->loadGame(saveName), "loaded");
	std::remove(saveName.c_str());
	auto loadedFirst = loaded->player_bases[first.id];
	auto loadedSecond = loaded->player_bases[second.id];
	check(loadedFirst && !loadedFirst->knownToAliens && loadedFirst->slot == 0,
	      "the first base loads unknown, slot 0");
	check(loadedSecond && loadedSecond->knownToAliens && loadedSecond->slot == 1,
	      "the second base loads known, slot 1");
	check(loaded->alienGateTargets.size() == 2 && loaded->alienGateTargets[0] &&
	          loaded->alienGateTargets[0].id == gateTarget.id && !loaded->alienGateTargets[1],
	      "the gate targets load");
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

	checkSlots();
	checkKnownByMovement();
	checkTargets();
	checkArrival();
	checkDefenders();
	checkRaid();
	checkGateTargets();
	checkDestroyedWipes();
	checkSaveLoad();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_wave_targets passed");
	return EXIT_SUCCESS;
}
