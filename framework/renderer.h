#pragma once

#include "library/colour.h"
#include "library/sp.h"
#include "library/strings.h"
#include "library/vec.h"
#include <memory>
#include <tuple>

namespace OpenApoc
{

class Image;
class Palette;
class Surface;

class RendererImageData
{
  public:
	virtual sp<Image> readBack();
	virtual ~RendererImageData();
};

class Renderer
{
  private:
	friend class RendererSurfaceBinding;
	virtual void setSurface(sp<Surface> s) = 0;
	virtual sp<Surface> getSurface() = 0;

  public:
	enum class Scaler
	{
		Nearest,
		Linear,
	};
	virtual ~Renderer();
	virtual void clear(Colour c = Colour{0, 0, 0, 0}) = 0;
	virtual void setPalette(sp<Palette> p) = 0;
	virtual sp<Palette> getPalette() = 0;
	virtual void draw(sp<Image> i, Vec2<float> position) = 0;
	virtual void drawRotated(sp<Image> i, Vec2<float> center, Vec2<float> position,
	                         float angle) = 0;
	virtual void drawScaled(sp<Image> i, Vec2<float> position, Vec2<float> size,
	                        Scaler scaler = Scaler::Linear) = 0;
	virtual void drawTinted(sp<Image> i, Vec2<float> position, Colour tint) = 0;
	virtual void drawFilledRect(Vec2<float> position, Vec2<float> size, Colour c) = 0;
	// drawRect() is expected to grow inwards, so {position, position + size} specifies the bounds
	// of the rect no matter the thickness
	virtual void drawRect(Vec2<float> position, Vec2<float> size, Colour c,
	                      float thickness = 1.0) = 0;
	virtual void drawLine(Vec2<float> p1, Vec2<float> p2, Colour c, float thickness = 1.0) = 0;
	virtual void flush() = 0;
	virtual UString getName() = 0;

	virtual void newFrame() {};
	// Shows the finished frame in the window
	virtual void present() = 0;

	// How a frame is scaled into the window when it is presented
	enum class PresentFilter
	{
		Linear,
		Nearest,
		// Whole pixels, each blended with its neighbours only along its edges
		SharpBilinear,
		// Sharp bilinear with the lower half of each row darkened, like a CRT's scanlines
		Scanlines,
		// Rows drawn as beams through an aperture grille, like a CRT
		Crt,
		// The frame doubled by the Scale2x rules, then shown with whole pixels
		Scale2x,
	};
	// Draws the frame at displaySize from now on (the default surface becomes that size) and
	// scales it into the window when presenting. False if the renderer can't: the frame is then
	// scaled through a surface.
	virtual bool presentScaled(Vec2<int> displaySize, PresentFilter filter, bool integerScale)
	{
		std::ignore = displaySize;
		std::ignore = filter;
		std::ignore = integerScale;
		return false;
	}

	virtual sp<Surface> getDefaultSurface() = 0;
};

// The part of a window of targetSize a frame of sourceSize is shown in, as position and size: all
// of it, or with integer scaling the largest whole multiple of the frame that fits, centred (the
// whole window when not even one fits)
void presentArea(Vec2<int> sourceSize, Vec2<int> targetSize, bool integerScale, Vec2<int> &position,
                 Vec2<int> &size);

class RendererSurfaceBinding
{
  private:
	// Disallow copy
	RendererSurfaceBinding(const RendererSurfaceBinding &) = delete;
	sp<Surface> prevBinding;
	Renderer &r;

  public:
	RendererSurfaceBinding(Renderer &r, sp<Surface> surface);
	~RendererSurfaceBinding();
};

}; // namespace OpenApoc
