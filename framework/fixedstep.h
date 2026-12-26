#pragma once

#include <chrono>

namespace OpenApoc
{

// Fixed 60 Hz updates under any frame rate (doc/frame-interpolation-plan.md, section 2). Each
// frame tells it how much real time has passed; it says how many updates to run, and how far real
// time has moved from the last update towards the next (alpha, for drawing between the two).
class FixedStep
{
  public:
	// 1/60 s, rounded down so that frame times measured in whole nanoseconds add up to it
	static constexpr std::chrono::nanoseconds UPDATE_TIME{16666666};
	// More updates than this in one frame would leave a slow machine further behind each frame;
	// the time beyond them is dropped, and the game slows down instead
	static constexpr int MAX_UPDATES_PER_FRAME = 4;

	// Adds a frame's real time and returns the number of updates to run now
	int advance(std::chrono::nanoseconds elapsed)
	{
		if (elapsed.count() > 0)
		{
			accumulated += elapsed;
		}
		int updates = static_cast<int>(accumulated / UPDATE_TIME);
		if (updates > MAX_UPDATES_PER_FRAME)
		{
			updates = MAX_UPDATES_PER_FRAME;
			accumulated %= UPDATE_TIME;
		}
		else
		{
			accumulated -= updates * UPDATE_TIME;
		}
		return updates;
	}

	// From 0 (the last update) to just under 1 (the next one)
	float alpha() const
	{
		return static_cast<float>(accumulated.count()) / static_cast<float>(UPDATE_TIME.count());
	}

  private:
	// Starts one update's worth ahead, so the first frame updates before it draws, as the
	// frame-locked loop does
	std::chrono::nanoseconds accumulated = UPDATE_TIME;
};

} // namespace OpenApoc
