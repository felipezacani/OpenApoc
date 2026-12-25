// Re-linking map part supports always ends (doc/end-to-end-gaps.md, R1). In Maintenance Factory
// battles an explosion left a part with no support next to a part that clung to it again in
// every pass, and SupportedMapPart::attemptReLinkSupports looped for ever. Stand-in parts give the
// same situation, in both orders the set can visit them.
#include "framework/logger.h"
#include "game/state/rules/supportedmappart.h"
#include <cstdlib>
#include <iostream>

using namespace OpenApoc;

namespace
{

class Part : public SupportedMapPart
{
  public:
	// The part this one clings to when it looks for support (none: it finds no support)
	Part *clingsTo = nullptr;
	std::set<Part *> supported;
	unsigned ticks = 0;
	int findCalls = 0;

	sp<std::set<SupportedMapPart *>> getSupportedParts() override
	{
		auto set = mksp<std::set<SupportedMapPart *>>();
		for (auto p : supported)
		{
			set->insert(p);
		}
		return set;
	}
	void queueCollapse(unsigned additionalDelay) override { ticks = 1 + additionalDelay; }
	void cancelCollapse() override { ticks = 0; }
	void clearSupportedParts() override { supported.clear(); }
	unsigned int getTicksUntilCollapse() const override { return ticks; }
	bool findSupport(bool) override
	{
		if (++findCalls > 10000)
		{
			std::cerr << "FAILED: re-linking supports does not end\n";
			std::exit(EXIT_FAILURE);
		}
		if (!clingsTo)
		{
			return false;
		}
		clingsTo->supported.insert(this);
		return true;
	}

  protected:
	void ceaseBeingSupported() override
	{
		if (clingsTo)
		{
			clingsTo->supported.erase(this);
		}
	}
	Vec3<int> getTilePosition() const override { return {0, 0, 0}; }
	const TileMap &getMap() const override
	{
		std::cerr << "getMap is only used for debug output\n";
		std::abort();
	}
	UString getId() const override { return "part"; }
	int getType() const override { return 0; }
	UString getSupportString() const override { return ""; }
};

bool failed = false;

void check(bool condition, const char *what)
{
	if (!condition)
	{
		std::cerr << "FAILED: " << what << "\n";
		failed = true;
	}
}

// The part that lost its support holds up the other, which clings back to it
void run(Part &unsupported, Part &clinging)
{
	unsupported = Part();
	clinging = Part();
	clinging.clingsTo = &unsupported;
	unsupported.supported.insert(&clinging);
	auto set = mksp<std::set<SupportedMapPart *>>();
	set->insert(&unsupported);
	SupportedMapPart::attemptReLinkSupports(set);
	check(unsupported.ticks > 0, "the part with no support falls");
}

} // namespace

int main()
{
	Part first, second;
	run(first, second);
	run(second, first);
	if (failed)
	{
		return EXIT_FAILURE;
	}
	std::cout << "test_og_support_relink passed\n";
	return EXIT_SUCCESS;
}
