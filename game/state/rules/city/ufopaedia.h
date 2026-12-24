#pragma once

#include "game/state/city/research.h"
#include "game/state/stateobject.h"
#include "library/sp.h"
#include "library/strings.h"
#include <list>
#include <vector>

namespace OpenApoc
{

class ResearchTopic;
class LazyImage;
class GameState;

class UfopaediaEntry : public StateObject<UfopaediaEntry>
{
  public:
	enum class Data
	{
		Nothing,
		Organisation,
		Vehicle,
		VehicleEquipment,
		Equipment,
		Facility,
		Building
	};
	UfopaediaEntry();
	UString title;
	UString description;
	sp<LazyImage> background;
	// The ID of the 'dynamic' data shown with this entry (income/balance for organisations, stats
	// for weapons etc.)
	UString data_id;
	Data data_type;
	ResearchDependency dependency;
	bool isVisible() const;
};

class UfopaediaCategory : public StateObject<UfopaediaCategory>
{
  public:
	UString title;
	UString description;
	sp<LazyImage> background;
	// Ordered list of entry references. Entries themselves are owned by
	// GameState::ufopaedia_entries; this list just tracks category membership
	// and display order.
	std::list<StateRef<UfopaediaEntry>> entries;

	// All sections in the order the original steps through them (doc/ufopaedia-spec.md,
	// section 1). Sections the original does not have follow in key order.
	static std::vector<sp<UfopaediaCategory>> getSectionOrder(const GameState &state);
};

} // namespace OpenApoc
