#pragma once

struct SDL_Window;

namespace OpenApoc
{

class Renderer;

class RendererFactory
{
  public:
	// Null if the renderer can't run here; the framework then tries the next one
	virtual Renderer *create(SDL_Window *window) = 0;
	virtual ~RendererFactory() = default;
};

RendererFactory *getSDLGPURendererFactory();
}; // namespace OpenApoc
