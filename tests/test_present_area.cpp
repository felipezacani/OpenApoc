// presentArea, the part of the window the SDL_GPU renderer shows the frame in
// (Framework.Screen.IntegerScale, doc/renderers.md): the whole window, or with integer scaling the
// largest whole multiple of the frame that fits, centred.

#include "framework/renderer.h"
#include <cstdio>
#include <cstdlib>

using namespace OpenApoc;

static int failures = 0;

static void check(Vec2<int> source, Vec2<int> target, bool integerScale, Vec2<int> wantPosition,
                  Vec2<int> wantSize)
{
	Vec2<int> position, size;
	presentArea(source, target, integerScale, position, size);
	if (position != wantPosition || size != wantSize)
	{
		std::printf("FAIL: %dx%d in %dx%d (integer %d): at %d,%d size %dx%d, expected at %d,%d "
		            "size %dx%d\n",
		            source.x, source.y, target.x, target.y, integerScale ? 1 : 0, position.x,
		            position.y, size.x, size.y, wantPosition.x, wantPosition.y, wantSize.x,
		            wantSize.y);
		failures++;
	}
}

int main()
{
	// Without integer scaling the frame fills the window, whatever their sizes
	check({960, 540}, {1280, 720}, false, {0, 0}, {1280, 720});
	check({640, 480}, {2560, 1440}, false, {0, 0}, {2560, 1440});
	// The same size: all of the window
	check({1280, 720}, {1280, 720}, true, {0, 0}, {1280, 720});
	// Twice in each direction exactly
	check({640, 360}, {1280, 720}, true, {0, 0}, {1280, 720});
	// 1.33 times: shown at its own size, centred
	check({960, 540}, {1280, 720}, true, {160, 90}, {960, 540});
	// The smaller direction decides: 640x480 three times in 2560x1440, bars at the sides
	check({640, 480}, {2560, 1440}, true, {320, 0}, {1920, 1440});
	// Larger than the window: not even once, so it fills the window
	check({1920, 1080}, {1280, 720}, true, {0, 0}, {1280, 720});
	// An odd remainder rounds the position down
	check({100, 100}, {301, 201}, true, {50, 0}, {200, 200});
	if (failures)
	{
		return EXIT_FAILURE;
	}
	std::printf("test_present_area passed\n");
	return EXIT_SUCCESS;
}
