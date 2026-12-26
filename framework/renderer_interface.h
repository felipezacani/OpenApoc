#pragma once

struct SDL_Window;

namespace OpenApoc
{

class Renderer;

class RendererFactory
{
  public:
	// True for OpenGL renderers: their window has the OpenGL flag and a current context before
	// create() is called. Other renderers get a window without it.
	virtual bool needsGLContext() const = 0;
	// Null if the renderer can't run here; the framework then tries the next one
	virtual Renderer *create(SDL_Window *window) = 0;
	virtual ~RendererFactory() = default;
};

RendererFactory *getGL20RendererFactory();
RendererFactory *getGLES30RendererFactory();
RendererFactory *getSDLGPURendererFactory();
}; // namespace OpenApoc
