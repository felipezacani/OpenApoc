// FixedStep, the clock behind Framework.FrameInterpolation (doc/frame-interpolation-plan.md 5):
// fed frame times as a display would give them, it must run 60 updates a real second at any frame
// rate, never more than four in one frame, and give the right alpha.

#include "framework/fixedstep.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace OpenApoc;
using std::chrono::nanoseconds;

static int failures = 0;

static void check(bool condition, const char *what)
{
	if (!condition)
	{
		std::printf("FAIL: %s\n", what);
		failures++;
	}
}

// Updates run over one real second of frames of the given length (after the first frame)
static int updatesInOneSecond(nanoseconds frame)
{
	FixedStep step;
	step.advance(nanoseconds(0));
	int updates = 0;
	for (nanoseconds t(0); t + frame <= nanoseconds(1000000000); t += frame)
		updates += step.advance(frame);
	return updates;
}

int main()
{
	// The first frame updates before it draws, as the frame-locked loop does
	{
		FixedStep step;
		check(step.advance(nanoseconds(0)) == 1, "the first frame runs one update");
		check(step.alpha() == 0.0f, "alpha is 0 right after an update");
	}

	// 60 updates a second whatever the drawing rate (1 short of 60 at most, from rounding)
	for (int hz : {30, 60, 120, 144, 240})
	{
		const int updates = updatesInOneSecond(nanoseconds(1000000000 / hz));
		std::printf("%d Hz: %d updates in one second\n", hz, updates);
		check(updates >= 59 && updates <= 60, "60 updates a second");
	}

	// At 120 Hz, updates alternate with frames that only draw, half way between two updates
	{
		FixedStep step;
		step.advance(nanoseconds(0));
		const nanoseconds frame(8333333);
		check(step.advance(frame) == 0, "120 Hz: no update on the first half frame");
		check(std::fabs(step.alpha() - 0.5f) < 0.01f, "120 Hz: alpha 0.5 between updates");
		check(step.advance(frame) == 1, "120 Hz: one update on the second half frame");
		check(step.alpha() < 0.01f, "120 Hz: alpha back near 0");
	}

	// At 30 Hz, two updates a frame
	{
		FixedStep step;
		step.advance(nanoseconds(0));
		check(step.advance(nanoseconds(33333333)) == 2, "30 Hz: two updates a frame");
	}

	// A stall runs four updates and drops the rest, keeping the fraction of an update
	{
		FixedStep step;
		step.advance(nanoseconds(0));
		check(step.advance(nanoseconds(500000000)) == FixedStep::MAX_UPDATES_PER_FRAME,
		      "a half-second stall runs four updates");
		check(step.alpha() >= 0.0f && step.alpha() < 1.0f, "alpha stays below 1 after a stall");
		check(step.advance(FixedStep::UPDATE_TIME) == 1, "after a stall, back to one a frame");
	}

	// A clock going backwards adds nothing
	{
		FixedStep step;
		step.advance(nanoseconds(0));
		check(step.advance(nanoseconds(-5000000)) == 0, "negative time runs no update");
	}

	if (failures)
	{
		std::printf("%d checks failed\n", failures);
		return EXIT_FAILURE;
	}
	std::printf("All checks passed\n");
	return EXIT_SUCCESS;
}
