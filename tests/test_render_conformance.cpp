// Renderer conformance cases.
//
// Draws a fixed list of small pictures through the Renderer interface, one 128x128 picture per
// case, reads each one back and writes it as <output dir>/<case>.png, with a cases.txt manifest
// giving each case's allowed difference. Run it once per renderer (--Framework.Renderers=...) and
// compare the folders with test_render_compare. See doc/sdl-gpu-renderer-plan.md, section 4.1.
//
// Every image and palette is built here, so the cases need no game data, but the framework still
// wants --Framework.CD and --Framework.Data for its cursor palette.

#include "framework/configfile.h"
#include "framework/data.h"
#include "framework/framework.h"
#include "framework/image.h"
#include "framework/logger.h"
#include "framework/palette.h"
#include "framework/renderer.h"
#include "library/sp.h"
#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <thread>
#include <vector>

using namespace OpenApoc;

namespace
{

constexpr unsigned int CASE_SIZE = 128;

struct Case
{
	UString name;
	// Allowed difference against the reference renderer, per channel and in number of pixels.
	// Zero for both means an exact match.
	int maxChannelDelta = 0;
	int maxPixels = 0;
	// Draws into the bound 128x128 surface, which is cleared to transparent black first.
	std::function<void(Renderer &)> draw;
	// When set, the case draws into the default surface instead and this is the region read back.
	bool onDefaultSurface = false;
	Vec2<int> defaultSurfaceOrigin = {0, 0};
};

// A palette like the original's: index 0 transparent, every other entry opaque and distinct
sp<Palette> makeOpaquePalette(int seed)
{
	auto p = mksp<Palette>();
	for (unsigned int i = 1; i < 256; i++)
	{
		p->setColour(i, Colour(static_cast<uint8_t>((i * 37 + seed) & 0xff),
		                       static_cast<uint8_t>((i * 91 + seed * 3) & 0xff),
		                       static_cast<uint8_t>((i * 53 + seed * 7) & 0xff), 255));
	}
	return p;
}

// A palette with partly transparent entries, as a PNG palette can have
sp<Palette> makeAlphaPalette()
{
	auto p = makeOpaquePalette(11);
	for (unsigned int i = 1; i < 256; i++)
	{
		auto c = p->getColour(i);
		c.a = static_cast<uint8_t>(i < 64 ? 255 : (i * 5) & 0xff);
		p->setColour(i, c);
	}
	return p;
}

sp<PaletteImage> makePaletteImage(Vec2<unsigned int> size,
                                  std::function<uint8_t(unsigned int, unsigned int)> index)
{
	auto img = mksp<PaletteImage>(size);
	PaletteImageLock l(img, ImageLockUse::Write);
	for (unsigned int y = 0; y < size.y; y++)
		for (unsigned int x = 0; x < size.x; x++)
			l.set({x, y}, index(x, y));
	return img;
}

sp<RGBImage> makeRGBImage(Vec2<unsigned int> size,
                          std::function<Colour(unsigned int, unsigned int)> colour)
{
	auto img = mksp<RGBImage>(size);
	RGBImageLock l(img, ImageLockUse::Write);
	for (unsigned int y = 0; y < size.y; y++)
		for (unsigned int x = 0; x < size.x; x++)
			l.set({x, y}, colour(x, y));
	return img;
}

// 16x16 sprite with transparent holes (index 0) on a diagonal pattern
sp<PaletteImage> makeSprite()
{
	return makePaletteImage({16, 16}, [](unsigned int x, unsigned int y) -> uint8_t
	                        { return (x + y) % 5 == 0 ? 0 : static_cast<uint8_t>(x * 16 + y); });
}

// 20x20 RGB image with an alpha gradient and a fully transparent corner
sp<RGBImage> makeRGB()
{
	return makeRGBImage({20, 20},
	                    [](unsigned int x, unsigned int y)
	                    {
		                    uint8_t a = static_cast<uint8_t>(x < 4 && y < 4 ? 0 : x * 12 + y);
		                    return Colour(static_cast<uint8_t>(x * 12),
		                                  static_cast<uint8_t>(y * 12),
		                                  static_cast<uint8_t>(255 - x * 6), a);
	                    });
}

// The surface content used by the surface cases: a background with alpha and a sprite on it
sp<Surface> makeContentSurface(Renderer &r, sp<Palette> pal, Vec2<unsigned int> size = {48, 48})
{
	auto s = mksp<Surface>(size);
	RendererSurfaceBinding b(r, s);
	r.clear(Colour{0, 0, 0, 0});
	r.drawFilledRect({4, 4}, {static_cast<float>(size.x) - 8, static_cast<float>(size.y) - 8},
	                 Colour{200, 60, 20, 160});
	r.setPalette(pal);
	r.draw(makeSprite(), {8, 8});
	r.draw(makeRGB(), {20, 20});
	return s;
}

std::vector<Case> buildCases()
{
	std::vector<Case> cases;
	auto pal = makeOpaquePalette(0);
	auto pal2 = makeOpaquePalette(100);
	auto alphaPal = makeAlphaPalette();
	auto sprite = makeSprite();
	auto rgb = makeRGB();

	auto add = [&](UString name, std::function<void(Renderer &)> draw)
	{
		Case c;
		c.name = name;
		c.draw = draw;
		cases.push_back(c);
	};
	// Allowances, each with its reason. allow(d, 0): any pixel may be off by up to d per channel.
	// allow(0, n): up to n pixels may differ by any amount.
	// - Ties: at an exact half-pixel position, or a scale like 2.5, pixel centres fall exactly on
	//   texel boundaries, and which texel a GPU picks depends on its float rounding (Apple's
	//   OpenGL and Mesa already disagree). Those cases allow a number of differing pixels.
	// - Rounding: tint, linear filtering and blending are computed in floats and rounded to 8 bits;
	//   GPUs may round the last bit differently.
	auto allow = [&](int maxChannelDelta, int maxPixels)
	{
		cases.back().maxChannelDelta = maxChannelDelta;
		cases.back().maxPixels = maxPixels;
	};
	const Colour opaqueBg{40, 50, 60, 255};
	const Colour halfBg{40, 50, 60, 128};

	// Clear
	add("clear_colour_alpha", [](Renderer &r) { r.clear(Colour{10, 200, 30, 128}); });

	// Paletted images
	add("pal_draw",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    r.draw(sprite, {10, 10});
		    r.draw(sprite, {100, 100});
		    r.draw(sprite, {-6, 60});
	    });
	add("pal_draw_fractional",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    r.draw(sprite, {10.25f, 10.75f});
		    r.draw(sprite, {70.7f, 20.3f});
		    r.draw(sprite, {20.4f, 90.6f});
	    });
	add("pal_draw_half_pixel",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    r.draw(sprite, {40.5f, 40.5f});
		    r.draw(sprite, {10.5f, 80});
	    });
	allow(0, 2 * 16 * 16);
	add("pal_over_opaque",
	    [=](Renderer &r)
	    {
		    r.clear(opaqueBg);
		    r.setPalette(pal);
		    r.draw(sprite, {10, 10});
	    });
	add("pal_over_half_alpha",
	    [=](Renderer &r)
	    {
		    r.clear(halfBg);
		    r.setPalette(pal);
		    r.draw(sprite, {10, 10});
	    });
	add("pal_alpha_palette",
	    [=](Renderer &r)
	    {
		    r.drawFilledRect({0, 64}, {128, 64}, opaqueBg);
		    r.setPalette(alphaPal);
		    auto img = makePaletteImage({100, 100}, [](unsigned int x, unsigned int y)
		                                { return static_cast<uint8_t>((x * 2 + y * 5) % 256); });
		    r.draw(img, {14, 14});
	    });
	allow(1, 0);
	add("pal_swap_between_draws",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    r.draw(sprite, {10, 10});
		    r.setPalette(pal2);
		    r.draw(sprite, {30, 10});
		    r.setPalette(pal);
		    r.draw(sprite, {50, 10});
	    });
	add("pal_reupload",
	    [=](Renderer &r)
	    {
		    auto p = makeOpaquePalette(5);
		    r.setPalette(p);
		    r.draw(sprite, {10, 10});
		    r.flush();
		    for (unsigned int i = 1; i < 256; i++)
			    p->setColour(i, Colour(static_cast<uint8_t>(i), 0, static_cast<uint8_t>(255 - i)));
		    // The game forces a new upload this way (CityTileView's interpolated palettes)
		    p->rendererPrivateData = nullptr;
		    r.setPalette(pal);
		    r.setPalette(p);
		    r.draw(sprite, {40, 10});
	    });
	add("pal_scaled_nearest",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    r.drawScaled(sprite, {4, 4}, {48, 32}, Renderer::Scaler::Nearest);
		    r.drawScaled(sprite, {70, 4}, {32, 64}, Renderer::Scaler::Nearest);
	    });
	add("pal_scaled_nearest_uneven",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    r.drawScaled(sprite, {4, 4}, {48, 40}, Renderer::Scaler::Nearest);
		    r.drawScaled(sprite, {60, 60}, {11, 7}, Renderer::Scaler::Nearest);
		    r.drawScaled(sprite, {90, 90}, {8, 8}, Renderer::Scaler::Nearest);
		    r.drawScaled(sprite, {70, 4}, {37.5f, 50.25f}, Renderer::Scaler::Nearest);
	    });
	allow(0, 600);
	add("pal_scaled_linear_asked",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    r.drawScaled(sprite, {4, 4}, {48, 32}, Renderer::Scaler::Linear);
	    });
	add("pal_tinted",
	    [=](Renderer &r)
	    {
		    r.drawFilledRect({0, 64}, {128, 64}, opaqueBg);
		    r.setPalette(pal);
		    r.drawTinted(sprite, {10, 10}, Colour{255, 128, 64, 255});
		    r.drawTinted(sprite, {40, 10}, Colour{255, 255, 255, 128});
		    r.drawTinted(sprite, {10, 80}, Colour{100, 255, 30, 200});
		    r.drawTinted(sprite, {40, 80}, Colour{255, 255, 255, 0});
	    });
	allow(1, 0);
	for (int degrees : {0, 45, 90, 180})
	{
		add(format("pal_rotated_{0}", degrees),
		    [=](Renderer &r)
		    {
			    r.setPalette(pal);
			    r.drawRotated(sprite, {8, 8}, {64, 64}, degrees * static_cast<float>(M_PI) / 180);
			    r.drawRotated(sprite, {0, 0}, {20, 20}, degrees * static_cast<float>(M_PI) / 180);
		    });
	}

	// RGB images
	add("rgb_draw", [=](Renderer &r) { r.draw(rgb, {10, 10}); });
	add("rgb_over_opaque",
	    [=](Renderer &r)
	    {
		    r.clear(opaqueBg);
		    r.draw(rgb, {10, 10});
	    });
	allow(1, 0);
	add("rgb_over_half_alpha",
	    [=](Renderer &r)
	    {
		    r.clear(halfBg);
		    r.draw(rgb, {10, 10});
	    });
	allow(1, 0);
	add("rgb_draw_fractional",
	    [=](Renderer &r)
	    {
		    r.draw(rgb, {10.25f, 10.75f});
		    r.draw(rgb, {50.4f, 50.6f});
	    });
	add("rgb_draw_half_pixel", [=](Renderer &r) { r.draw(rgb, {50.5f, 50.5f}); });
	allow(0, 20 * 20);
	add("rgb_tinted",
	    [=](Renderer &r)
	    {
		    r.drawTinted(rgb, {10, 10}, Colour{255, 128, 64, 255});
		    r.drawTinted(rgb, {40, 10}, Colour{255, 255, 255, 128});
	    });
	allow(1, 0);
	add("rgb_scaled_nearest",
	    [=](Renderer &r) { r.drawScaled(rgb, {4, 4}, {60, 40}, Renderer::Scaler::Nearest); });
	add("rgb_scaled_nearest_uneven",
	    [=](Renderer &r)
	    {
		    r.drawScaled(rgb, {4, 4}, {50, 50}, Renderer::Scaler::Nearest);
		    r.drawScaled(rgb, {70, 70}, {10, 10}, Renderer::Scaler::Nearest);
	    });
	allow(0, 50 * 50 + 10 * 10);
	add("rgb_scaled_linear",
	    [=](Renderer &r)
	    {
		    r.drawScaled(rgb, {4, 4}, {50, 50}, Renderer::Scaler::Linear);
		    r.drawScaled(rgb, {70, 70}, {10, 10}, Renderer::Scaler::Linear);
	    });
	allow(4, 0);
	add("rgb_rotated_45", [=](Renderer &r)
	    { r.drawRotated(rgb, {10, 10}, {64, 64}, 45 * static_cast<float>(M_PI) / 180); });
	allow(4, 0);

	// Surfaces
	add("surface_draw",
	    [=](Renderer &r)
	    {
		    r.drawFilledRect({0, 64}, {128, 64}, opaqueBg);
		    auto s = makeContentSurface(r, pal);
		    r.draw(s, {10, 10});
		    r.draw(s, {60, 50});
	    });
	add("surface_scaled_nearest",
	    [=](Renderer &r)
	    {
		    auto s = makeContentSurface(r, pal);
		    r.drawScaled(s, {4, 4}, {96, 96}, Renderer::Scaler::Nearest);
	    });
	add("surface_scaled_linear",
	    [=](Renderer &r)
	    {
		    auto s = makeContentSurface(r, pal);
		    r.drawScaled(s, {4, 4}, {96, 96}, Renderer::Scaler::Linear);
	    });
	allow(4, 0);
	add("surface_rotated",
	    [=](Renderer &r)
	    {
		    auto s = makeContentSurface(r, pal);
		    r.drawRotated(s, {24, 24}, {64, 64}, 30 * static_cast<float>(M_PI) / 180);
	    });
	allow(4, 0);
	add("surface_nested",
	    [=](Renderer &r)
	    {
		    auto a = mksp<Surface>(Vec2<unsigned int>{96, 96});
		    auto b = mksp<Surface>(Vec2<unsigned int>{64, 64});
		    auto c = mksp<Surface>(Vec2<unsigned int>{32, 32});
		    {
			    RendererSurfaceBinding ba(r, a);
			    r.clear(Colour{0, 0, 80, 255});
			    {
				    RendererSurfaceBinding bb(r, b);
				    r.clear(Colour{0, 80, 0, 200});
				    {
					    RendererSurfaceBinding bc(r, c);
					    r.clear(Colour{80, 0, 0, 255});
					    r.setPalette(pal);
					    r.draw(sprite, {8, 8});
				    }
				    r.draw(c, {16, 16});
			    }
			    r.draw(b, {16, 16});
			    r.drawFilledRect({0, 0}, {10, 96}, Colour{255, 255, 0, 255});
		    }
		    r.draw(a, {16, 16});
	    });
	add("surface_kept_between_frames",
	    [=](Renderer &r)
	    {
		    auto s = makeContentSurface(r, pal);
		    r.flush();
		    r.newFrame();
		    {
			    RendererSurfaceBinding b(r, s);
			    r.drawFilledRect({0, 0}, {10, 10}, Colour{0, 255, 0, 255});
		    }
		    r.flush();
		    r.newFrame();
		    r.draw(s, {40, 40});
	    });
	add("surface_text_cache",
	    [=](Renderer &r)
	    {
		    // How the forms cache text: glyphs drawn into a transparent surface, which is then
		    // drawn over the background
		    auto s = mksp<Surface>(Vec2<unsigned int>{100, 20});
		    auto glyph = makePaletteImage({8, 12}, [](unsigned int x, unsigned int y) -> uint8_t
		                                  { return (x == 1 || y == 1 || x == y) ? 15 : 0; });
		    {
			    RendererSurfaceBinding b(r, s);
			    r.clear(Colour{0, 0, 0, 0});
			    r.setPalette(alphaPal);
			    for (int i = 0; i < 10; i++)
				    r.draw(glyph, {static_cast<float>(i * 9 + 2), 4});
		    }
		    r.clear(opaqueBg);
		    r.draw(s, {10, 50});
		    r.drawTinted(s, {10, 80}, Colour{255, 255, 255, 128});
	    });

	// Sizes and batching
	add("image_over_256",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    auto big =
		        makePaletteImage({300, 40}, [](unsigned int x, unsigned int y)
		                         { return static_cast<uint8_t>((x / 3 + y * 7) % 255 + 1); });
		    r.draw(big, {-100, 40});
		    r.draw(sprite, {20, 20});
		    r.draw(big, {-150, 90});
	    });
	add("many_sprites",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    auto dot = makePaletteImage({2, 2}, [](unsigned int x, unsigned int y)
		                                { return static_cast<uint8_t>(1 + x + y * 2); });
		    for (int i = 0; i < 20000; i++)
			    r.draw(dot, {static_cast<float>((i * 7) % 126), static_cast<float>((i / 3) % 126)});
	    });
	add("many_sheet_pages",
	    [=](Renderer &r)
	    {
		    // Enough 256x256 images to fill more than two 4096x4096 sheet pages, each drawn
		    // shrunk to one 4x4 cell
		    r.setPalette(pal);
		    std::vector<sp<PaletteImage>> images;
		    for (unsigned int i = 0; i < 600; i++)
			    images.push_back(makePaletteImage(
			        {256, 256}, [i](unsigned int x, unsigned int y)
			        { return static_cast<uint8_t>((i * 7 + x / 64 + (y / 64) * 4) % 255 + 1); }));
		    for (unsigned int i = 0; i < images.size(); i++)
			    r.drawScaled(images[i],
			                 {static_cast<float>((i % 32) * 4), static_cast<float>((i / 32) * 4)},
			                 {4, 4}, Renderer::Scaler::Nearest);
	    });
	add("mixed_batch",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    auto big = makePaletteImage({260, 20}, [](unsigned int x, unsigned int)
		                                { return static_cast<uint8_t>(x % 200 + 30); });
		    for (int i = 0; i < 6; i++)
		    {
			    r.draw(sprite, {static_cast<float>(i * 18), static_cast<float>(i * 18)});
			    r.draw(big, {static_cast<float>(-60 - i * 10), static_cast<float>(i * 18 + 8)});
			    r.draw(rgb, {static_cast<float>(100 - i * 15), static_cast<float>(i * 18)});
		    }
	    });
	allow(1, 0);

	// Shapes
	add("filled_rects",
	    [=](Renderer &r)
	    {
		    r.drawFilledRect({4, 4}, {50, 30}, Colour{255, 0, 0, 255});
		    r.drawFilledRect({30, 20}, {50, 30}, Colour{0, 255, 0, 128});
		    r.drawFilledRect({10.5f, 60.25f}, {33.3f, 20.7f}, Colour{0, 0, 255, 200});
		    r.drawFilledRect({60, 60}, {60, 60}, Colour{255, 255, 255, 0});
	    });
	add("rect_outline",
	    [=](Renderer &r)
	    {
		    r.drawRect({4, 4}, {50, 30}, Colour{255, 0, 0, 255});
		    r.drawRect({60, 4}, {50, 30}, Colour{0, 255, 0, 128}, 3);
		    r.drawRect({4, 60}, {60, 60}, Colour{0, 0, 255, 255}, 10);
	    });
	for (int thickness : {1, 2, 5})
	{
		add(format("lines_{0}", thickness),
		    [=](Renderer &r)
		    {
			    const float t = static_cast<float>(thickness);
			    r.drawLine({4, 10}, {120, 10}, Colour{255, 0, 0, 255}, t);
			    r.drawLine({10, 4}, {10, 120}, Colour{0, 255, 0, 255}, t);
			    r.drawLine({20, 20}, {120, 120}, Colour{0, 0, 255, 255}, t);
			    r.drawLine({20, 120}, {120, 30}, Colour{255, 255, 0, 160}, t);
			    r.drawLine({30.5f, 40.25f}, {90.75f, 50.5f}, Colour{255, 0, 255, 255}, t);
		    });
	}

	// Order across different kinds of draw
	add("draw_order",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    r.draw(sprite, {20, 20});
		    r.drawFilledRect({24, 24}, {30, 30}, Colour{255, 0, 0, 200});
		    r.draw(sprite, {30, 30});
		    r.drawLine({10, 40}, {100, 40}, Colour{0, 255, 0, 255});
		    r.draw(sprite, {35, 33});
		    r.draw(rgb, {38, 30});
		    r.drawFilledRect({40, 40}, {10, 10}, Colour{0, 0, 255, 255});
	    });

	// Images and palettes destroyed on another thread while drawing
	add("destroyed_on_worker_thread",
	    [=](Renderer &r)
	    {
		    r.setPalette(pal);
		    std::vector<sp<PaletteImage>> images;
		    for (int i = 0; i < 50; i++)
			    images.push_back(makeSprite());
		    for (auto &img : images)
			    r.draw(img, {10, 10});
		    r.flush();
		    std::thread t([moved = std::move(images)]() mutable { moved.clear(); });
		    t.join();
		    r.draw(sprite, {50, 50});
		    r.flush();
	    });

	// The default surface, and the framework's scale pass onto it
	{
		Case c;
		c.name = "default_surface";
		c.onDefaultSurface = true;
		c.defaultSurfaceOrigin = {200, 100};
		c.draw = [=](Renderer &r)
		{
			r.clear(Colour{0, 0, 0, 255});
			r.setPalette(pal);
			r.draw(sprite, {210, 110});
			r.draw(rgb, {250, 150});
			r.drawFilledRect({280, 180}, {30, 30}, Colour{0, 255, 0, 128});
		};
		cases.push_back(c);
	}
	{
		Case c;
		c.name = "scale_pass";
		c.maxChannelDelta = 4; // linear filtering, see above
		c.maxPixels = 0;
		c.onDefaultSurface = true;
		c.defaultSurfaceOrigin = {300, 200};
		c.draw = [=](Renderer &r)
		{
			auto def = r.getDefaultSurface();
			auto half = mksp<Surface>(Vec2<unsigned int>{def->size.x / 2, def->size.y / 2});
			{
				RendererSurfaceBinding b(r, half);
				r.clear(Colour{0, 0, 0, 0});
				r.setPalette(pal);
				for (int i = 0; i < 10; i++)
					r.draw(sprite, {150.0f + i * 7, 100.0f + i * 5});
			}
			r.clear(Colour{0, 0, 0, 0});
			r.drawScaled(half, {0, 0},
			             {static_cast<float>(def->size.x), static_cast<float>(def->size.y)});
		};
		cases.push_back(c);
	}
	return cases;
}

sp<RGBImage> crop(sp<RGBImage> src, Vec2<int> origin)
{
	auto out = mksp<RGBImage>(Vec2<unsigned int>{CASE_SIZE, CASE_SIZE});
	RGBImageLock in(src, ImageLockUse::Read);
	RGBImageLock o(out, ImageLockUse::Write);
	for (unsigned int y = 0; y < CASE_SIZE; y++)
		for (unsigned int x = 0; x < CASE_SIZE; x++)
			o.set({x, y}, in.get({x + origin.x, y + origin.y}));
	return out;
}

} // anonymous namespace

int main(int argc, char **argv)
{
	config().addPositionalArgument("output", "Folder to write the case pictures into");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	UString output = config().getString("output");
	if (output.empty())
	{
		std::cerr << "Must give an output folder\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", true);
	auto &r = *fw.renderer;
	LogInfo("Conformance cases on renderer \"{0}\"", r.getName());

	auto cases = buildCases();
	std::ofstream manifest(output + "/cases.txt");
	if (!manifest)
	{
		std::cerr << "Cannot write to \"" << output << "\"\n";
		return EXIT_FAILURE;
	}
	manifest << "# renderer " << r.getName() << "\n";
	int failures = 0;
	for (auto &c : cases)
	{
		sp<RGBImage> result;
		if (c.onDefaultSurface)
		{
			auto def = r.getDefaultSurface();
			RendererSurfaceBinding b(r, def);
			c.draw(r);
			r.flush();
			result = std::dynamic_pointer_cast<RGBImage>(def->rendererPrivateData->readBack());
			if (result)
				result = crop(result, c.defaultSurfaceOrigin);
		}
		else
		{
			auto s = mksp<Surface>(Vec2<unsigned int>{CASE_SIZE, CASE_SIZE});
			{
				RendererSurfaceBinding b(r, s);
				r.clear(Colour{0, 0, 0, 0});
				c.draw(r);
				r.flush();
			}
			r.flush();
			result = std::dynamic_pointer_cast<RGBImage>(s->rendererPrivateData->readBack());
		}
		r.newFrame();
		if (!result)
		{
			LogError("Case \"{0}\": no picture read back", c.name);
			failures++;
			continue;
		}
		if (!fw.data->writeImage(output + "/" + c.name + ".png", result))
		{
			LogError("Case \"{0}\": cannot write the picture", c.name);
			failures++;
			continue;
		}
		manifest << c.name << " " << c.maxChannelDelta << " " << c.maxPixels << "\n";
	}
	LogInfo("Wrote {0} cases to \"{1}\"", cases.size() - failures, output);
	return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
