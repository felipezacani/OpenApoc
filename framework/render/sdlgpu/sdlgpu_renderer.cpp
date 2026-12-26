// The SDL3 GPU renderer (Metal, Vulkan, Direct3D 12), see doc/sdl-gpu-renderer-plan.md. Not
// written yet: the factory always fails, so the framework falls back to the next renderer in
// Framework.Renderers. That exercises the fallback, which makes a new window for OpenGL.

#include "framework/logger.h"
#include "framework/renderer_interface.h"

namespace OpenApoc
{

namespace
{

class SDLGPURendererFactory : public RendererFactory
{
  public:
	bool needsGLContext() const override { return false; }
	Renderer *create(SDL_Window *) override
	{
		LogInfo("The SDL_GPU renderer is not written yet");
		return nullptr;
	}
};

} // anonymous namespace

RendererFactory *getSDLGPURendererFactory() { return new SDLGPURendererFactory(); }

} // namespace OpenApoc
