#include "framework/renderer.h"
#include "framework/logger.h"
#include "library/sp.h"
#include <algorithm>

namespace OpenApoc
{

RendererSurfaceBinding::RendererSurfaceBinding(Renderer &r, sp<Surface> s)
    : prevBinding(r.getSurface()), r(r)
{
	r.setSurface(s);
}

RendererSurfaceBinding::~RendererSurfaceBinding() { r.setSurface(prevBinding); }

Renderer::~Renderer() = default;

void presentArea(Vec2<int> sourceSize, Vec2<int> targetSize, bool integerScale, Vec2<int> &position,
                 Vec2<int> &size)
{
	position = {0, 0};
	size = targetSize;
	if (!integerScale || sourceSize.x <= 0 || sourceSize.y <= 0)
	{
		return;
	}
	const int scale = std::min(targetSize.x / sourceSize.x, targetSize.y / sourceSize.y);
	if (scale < 1)
	{
		return;
	}
	size = sourceSize * scale;
	position = (targetSize - size) / 2;
}

RendererImageData::~RendererImageData() = default;

sp<Image> RendererImageData::readBack()
{
	LogWarning("NOT IMPLEMENTED");
	return nullptr;
}

}; // namespace OpenApoc
