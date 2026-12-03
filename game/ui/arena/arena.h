#pragma once

#include "library/sp.h"

namespace OpenApoc
{

class Stage;

enum class ArenaType
{
	// Soldiers against aliens in a room with three floors
	Ground,
	// Vehicles against vehicles in a small low-rise city
	Vehicle
};

// The loading screen that builds a test arena from data/arena.json in a fresh game, then shows it
// (or a message box describing what is wrong with the file)
sp<Stage> createArena(ArenaType type);

} // namespace OpenApoc
