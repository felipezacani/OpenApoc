// The SDL3 GPU renderer: Metal on macOS, Vulkan elsewhere. See doc/sdl-gpu-renderer-plan.md.
//
// It draws what the GLES 3.0 renderer drew, the same way: images up to 256 x 256 batched from
// sprite sheet pages, bigger, rotated and linearly scaled ones as single quads, and shapes as
// coloured quads (lines too, shaped as the quads OpenGL lines cover). Its shader maths is that
// renderer's, line for line. The OpenGL renderers (GLES_3_0, GL_2_0) were removed on 2026-12-26;
// "the GLES renderer" below means that former renderer, whose pictures this one matched.
//
// How a frame works:
// - Everything draws into the default surface, an off-screen texture (the back buffer). present()
//   draws it onto the window.
// - Texture uploads and vertex data are recorded for an upload command buffer that is submitted
//   before the draw command buffer, so a render pass never stops for an upload. That is safe
//   because images never change once drawn.
// - Staging memory rotates between three frames, each guarded by its frame's fence. A texture
//   released during a frame is only destroyed once the frames that may use it have finished.
// - Every texture is in a registry, and the renderer releases what is left of it before it
//   destroys the device, so images that outlive the renderer leak nothing (the Vulkan validation
//   layer reports every object left alive).

#include "framework/image.h"
#include "framework/logger.h"
#include "framework/options.h"
#include "framework/palette.h"
#include "framework/renderer.h"
#include "framework/renderer_interface.h"
#include "library/sp.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <glm/gtx/rotate_vector.hpp>
#include <list>
#include <mutex>
#include <optional>
#include <unordered_set>
#include <vector>

#define STBRP_STATIC
#define STB_RECT_PACK_IMPLEMENTATION
#define STBRP_ASSERT LogAssert
#include "framework/render/sdlgpu/stb_rect_pack.h"

#include "framework/render/sdlgpu/shaders_compiled/coloured_frag.h"
#include "framework/render/sdlgpu/shaders_compiled/coloured_vert.h"
#include "framework/render/sdlgpu/shaders_compiled/present_frag.h"
#include "framework/render/sdlgpu/shaders_compiled/present_vert.h"
#include "framework/render/sdlgpu/shaders_compiled/sprite_frag.h"
#include "framework/render/sdlgpu/shaders_compiled/sprite_vert.h"
#include "framework/render/sdlgpu/shaders_compiled/textured_palette_frag.h"
#include "framework/render/sdlgpu/shaders_compiled/textured_rgb_frag.h"
#include "framework/render/sdlgpu/shaders_compiled/textured_vert.h"

namespace OpenApoc
{

namespace
{

std::atomic<bool> renderer_dead = true;

class SDLGPURenderer;

constexpr unsigned int FRAMES_IN_FLIGHT = 3;
constexpr Uint32 STAGING_CHUNK_SIZE = 16 * 1024 * 1024;
constexpr Uint32 VERTEX_CHUNK_SIZE = 4 * 1024 * 1024;
constexpr Uint32 STAGING_ALIGNMENT = 16;
// The same limits as the GLES renderer
constexpr unsigned int SPRITE_BATCH_SIZE = 16384;
const Vec2<int> SPRITESHEET_PAGE_SIZE = {4096, 4096};
const Vec2<unsigned int> MAX_SPRITE_SIZE_TO_PACK = {256, 256};
constexpr int SPRITESHEET_NODE_COUNT = 4096;

// One sprite of a batch, as the GLES renderer's SpriteDescription
struct SpriteInstance
{
	int32_t uses_palette;
	int32_t page;
	Vec2<float> spritesheet_position;
	Vec2<float> spritesheet_size;
	Vec2<float> screen_position;
	Vec2<float> screen_size;
	Colour tint;
};
static_assert(sizeof(SpriteInstance) == 44, "Unexpected sprite instance size");

// Uniform blocks, laid out as std140 in the shaders
struct ViewportUniforms
{
	float viewport_size[2];
	float pad[2];
};
static_assert(sizeof(ViewportUniforms) == 16, "Unexpected uniform size");
struct QuadUniforms
{
	float position_texcoord[4][4];
	float tint[4];
	float tex_size[2];
	float pad[2];
};
static_assert(sizeof(QuadUniforms) == 96, "Unexpected uniform size");
struct ShapeUniforms
{
	float positions[4][4];
	float colours[4][4];
	float viewport_size[2];
	float pad[2];
};
static_assert(sizeof(ShapeUniforms) == 144, "Unexpected uniform size");

struct ShaderCode
{
	const unsigned char *spv;
	size_t spvSize;
	const unsigned char *msl;
	size_t mslSize; // includes the NUL at the end
};

// The renderer's data for an RGB or paletted image: its place on a sprite sheet page and its own
// texture (when it is drawn on its own). Either can come first, and both last as long as the image.
class GPUImageData final : public RendererImageData
{
  public:
	SDLGPURenderer *owner;
	wp<Image> parent;
	Vec2<int> size;
	// page == -1 means it's not on a sprite sheet
	int page = -1;
	Vec2<int> position = {-1, -1};
	SDL_GPUTexture *texture = nullptr;
	GPUImageData(SDLGPURenderer *owner, sp<Image> parent)
	    : owner(owner), parent(parent), size(parent->size)
	{
	}
	~GPUImageData() override;
};

class GPUSurfaceData final : public RendererImageData
{
  public:
	SDLGPURenderer *owner;
	SDL_GPUTexture *texture;
	Vec2<unsigned int> size;
	// False until the first render pass or upload into it: its contents are undefined until then
	bool hasContents = false;
	GPUSurfaceData(SDLGPURenderer *owner, SDL_GPUTexture *texture, Vec2<unsigned int> size)
	    : owner(owner), texture(texture), size(size)
	{
	}
	~GPUSurfaceData() override;
	sp<Image> readBack() override;
};

class GPUPaletteData final : public RendererImageData
{
  public:
	SDLGPURenderer *owner;
	SDL_GPUTexture *texture;
	GPUPaletteData(SDLGPURenderer *owner, SDL_GPUTexture *texture) : owner(owner), texture(texture)
	{
	}
	~GPUPaletteData() override;
};

class SpritesheetPage
{
  private:
	up<stbrp_node[]> pack_nodes;
	stbrp_context pack_context;
	int page_no;

  public:
	SpritesheetPage(int page_no, Vec2<int> size, int node_count) : page_no(page_no)
	{
		LogAssert(node_count > 0);
		LogAssert(size.x > 0);
		LogAssert(size.y > 0);
		pack_nodes.reset(new stbrp_node[node_count]);
		stbrp_init_target(&pack_context, size.x, size.y, pack_nodes.get(), node_count);
		stbrp_setup_heuristic(&pack_context, STBRP__INIT_skyline);
	}

	bool addEntry(sp<GPUImageData> entry)
	{
		LogAssert(entry->page == -1);
		stbrp_rect r;
		r.w = entry->size.x;
		r.h = entry->size.y;
		stbrp_pack_rects(&pack_context, &r, 1);
		if (r.was_packed)
		{
			entry->position = {r.x, r.y};
			entry->page = this->page_no;
			this->entries.push_back(entry);
			return true;
		}
		return false;
	}

	// True when every image packed here has been destroyed
	bool unused() const
	{
		return std::all_of(entries.begin(), entries.end(),
		                   [](const wp<GPUImageData> &entry) { return entry.expired(); });
	}

	// Empties the page for new images
	void reset()
	{
		entries.clear();
		stbrp_init_target(&pack_context, pack_context.width, pack_context.height, pack_nodes.get(),
		                  pack_context.num_nodes);
		stbrp_setup_heuristic(&pack_context, STBRP__INIT_skyline);
	}

	std::list<wp<GPUImageData>> entries;
};

// Sprite sheet pages in one texture array, packed as the GLES renderer packs them
class Spritesheet
{
  private:
	SDLGPURenderer &owner;
	SDL_GPUTextureFormat format;
	std::vector<sp<SpritesheetPage>> pages;

	void upload(sp<GPUImageData> entry);
	void recreateTexture();

  public:
	// Null until the first sprite is added
	SDL_GPUTexture *texture = nullptr;
	Spritesheet(SDLGPURenderer &owner, SDL_GPUTextureFormat format) : owner(owner), format(format)
	{
	}
	void addSprite(sp<GPUImageData> entry);
	size_t pageCount() const { return pages.size(); }
};

struct StagingChunk
{
	SDL_GPUTransferBuffer *buffer;
	Uint32 size;
	Uint32 used = 0;
	Uint8 *mapped = nullptr;
};

struct VertexChunk
{
	SDL_GPUBuffer *buffer;
	Uint32 size;
	Uint32 used = 0;
};

// What one submitted frame holds on to until its fence has signalled
struct FrameSlot
{
	SDL_GPUFence *fence = nullptr;
	std::vector<StagingChunk> staging;
	std::vector<VertexChunk> vertex;
	std::vector<SDL_GPUTexture *> texturesToRelease;
};

struct PendingTextureUpload
{
	SDL_GPUTransferBuffer *buffer;
	Uint32 offset;
	SDL_GPUTexture *texture;
	Uint32 layer;
	Uint32 x, y, w, h;
};

struct PendingBufferUpload
{
	SDL_GPUTransferBuffer *buffer;
	Uint32 offset;
	SDL_GPUBuffer *target;
	Uint32 targetOffset;
	Uint32 size;
};

struct StagingSpace
{
	SDL_GPUTransferBuffer *buffer = nullptr;
	Uint32 offset = 0;
	Uint8 *data = nullptr;
};

struct VertexSpace
{
	SDL_GPUBuffer *buffer = nullptr;
	Uint32 offset = 0;
};

class SDLGPURenderer final : public Renderer
{
  private:
	SDL_GPUDevice *device;
	SDL_Window *window;
	bool shadersMSL = false;

	SDL_GPUGraphicsPipeline *spritePipeline = nullptr;
	SDL_GPUGraphicsPipeline *texturedRGBPipeline = nullptr;
	SDL_GPUGraphicsPipeline *texturedPalettePipeline = nullptr;
	SDL_GPUGraphicsPipeline *quadPipeline = nullptr;
	SDL_GPUGraphicsPipeline *presentPipeline = nullptr;
	SDL_GPUSampler *nearestSampler = nullptr;
	SDL_GPUSampler *linearSampler = nullptr;
	// Bound in place of a sheet that has no page yet, and of a missing palette (opaque black, as
	// OpenGL samples an unbound texture)
	SDL_GPUTexture *emptyPalettedSheet = nullptr;
	SDL_GPUTexture *emptyRGBSheet = nullptr;
	SDL_GPUTexture *emptyPalette = nullptr;
	up<Spritesheet> paletteSheet;
	up<Spritesheet> rgbSheet;

	sp<Surface> defaultSurface;
	sp<Surface> currentSurface;
	// How present() scales the back buffer into the window (presentScaled)
	PresentFilter presentFilter = PresentFilter::Linear;
	bool integerScale = false;
	sp<Palette> currentPalette;

	// The frame being recorded
	SDL_GPUCommandBuffer *uploadCommands = nullptr;
	SDL_GPUCommandBuffer *drawCommands = nullptr;
	SDL_GPURenderPass *renderPass = nullptr;
	SDL_GPUGraphicsPipeline *boundPipeline = nullptr;
	std::optional<Colour> pendingClear;
	std::vector<SpriteInstance> spriteBatch;
	std::vector<PendingTextureUpload> textureUploads;
	std::vector<PendingBufferUpload> bufferUploads;
	FrameSlot slots[FRAMES_IN_FLIGHT];
	unsigned int currentSlot = 0;

	std::unordered_set<SDL_GPUTexture *> liveTextures;
	std::mutex releaseQueueMutex;
	std::vector<SDL_GPUTexture *> releaseQueue;
	bool logCounts = false;
	Uint64 lastCountLogTicks = 0;

	void setSurface(sp<Surface> s) override
	{
		this->flushSprites();
		this->endPass();
		this->currentSurface = s;
		this->surfaceData(s);
	}
	sp<Surface> getSurface() override { return this->currentSurface; }

	SDL_GPUShader *createShader(const ShaderCode &code, SDL_GPUShaderStage stage, Uint32 samplers,
	                            Uint32 uniformBuffers)
	{
		SDL_GPUShaderCreateInfo info = {};
		if (this->shadersMSL)
		{
			info.code = code.msl;
			info.code_size = code.mslSize - 1;
			info.entrypoint = "main0";
			info.format = SDL_GPU_SHADERFORMAT_MSL;
		}
		else
		{
			info.code = code.spv;
			info.code_size = code.spvSize;
			info.entrypoint = "main";
			info.format = SDL_GPU_SHADERFORMAT_SPIRV;
		}
		info.stage = stage;
		info.num_samplers = samplers;
		info.num_uniform_buffers = uniformBuffers;
		auto shader = SDL_CreateGPUShader(this->device, &info);
		if (!shader)
		{
			LogError("Cannot create a shader: {0}", SDL_GetError());
		}
		return shader;
	}

	SDL_GPUGraphicsPipeline *createPipeline(const ShaderCode &vertexCode, Uint32 vertexUniforms,
	                                        const ShaderCode &fragmentCode, Uint32 fragmentSamplers,
	                                        SDL_GPUPrimitiveType primitive,
	                                        SDL_GPUTextureFormat targetFormat, bool blend,
	                                        const SDL_GPUVertexInputState &vertexInput = {},
	                                        Uint32 fragmentUniforms = 0)
	{
		auto vertexShader =
		    this->createShader(vertexCode, SDL_GPU_SHADERSTAGE_VERTEX, 0, vertexUniforms);
		auto fragmentShader = this->createShader(fragmentCode, SDL_GPU_SHADERSTAGE_FRAGMENT,
		                                         fragmentSamplers, fragmentUniforms);
		SDL_GPUGraphicsPipeline *pipeline = nullptr;
		if (vertexShader && fragmentShader)
		{
			SDL_GPUColorTargetDescription target = {};
			target.format = targetFormat;
			if (blend)
			{
				// The OpenGL renderers' BlendFuncSeparate(SRC_ALPHA, ONE_MINUS_SRC_ALPHA,
				// SRC_ALPHA, DST_ALPHA)
				target.blend_state.enable_blend = true;
				target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
				target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
				target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
				target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
				target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_DST_ALPHA;
				target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
			}
			SDL_GPUGraphicsPipelineCreateInfo info = {};
			info.vertex_shader = vertexShader;
			info.fragment_shader = fragmentShader;
			info.vertex_input_state = vertexInput;
			info.primitive_type = primitive;
			info.target_info.color_target_descriptions = &target;
			info.target_info.num_color_targets = 1;
			pipeline = SDL_CreateGPUGraphicsPipeline(this->device, &info);
			if (!pipeline)
			{
				LogError("Cannot create a pipeline: {0}", SDL_GetError());
			}
		}
		if (vertexShader)
			SDL_ReleaseGPUShader(this->device, vertexShader);
		if (fragmentShader)
			SDL_ReleaseGPUShader(this->device, fragmentShader);
		return pipeline;
	}

	SDL_GPUSampler *createSampler(SDL_GPUFilter filter)
	{
		SDL_GPUSamplerCreateInfo info = {};
		info.min_filter = filter;
		info.mag_filter = filter;
		info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
		info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
		info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
		info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
		auto sampler = SDL_CreateGPUSampler(this->device, &info);
		if (!sampler)
		{
			LogError("Cannot create a sampler: {0}", SDL_GetError());
		}
		return sampler;
	}

	// Waits for the frame that last used the current slot, then frees what it held and starts
	// recording. False if SDL can't give command buffers.
	bool ensureFrame()
	{
		if (this->drawCommands)
		{
			return true;
		}
		auto &slot = this->slots[this->currentSlot];
		if (slot.fence)
		{
			// Until the slot's frame has finished, its textures and chunks may still be in use
			if (!SDL_WaitForGPUFences(this->device, true, &slot.fence, 1))
			{
				LogError("Cannot wait for a frame to finish: {0}", SDL_GetError());
				return false;
			}
			SDL_ReleaseGPUFence(this->device, slot.fence);
			slot.fence = nullptr;
		}
		for (auto texture : slot.texturesToRelease)
		{
			SDL_ReleaseGPUTexture(this->device, texture);
			this->liveTextures.erase(texture);
		}
		slot.texturesToRelease.clear();
		// Chunks made bigger than usual for one large upload are not kept
		for (auto it = slot.staging.begin(); it != slot.staging.end();)
		{
			if (it->size > STAGING_CHUNK_SIZE)
			{
				SDL_ReleaseGPUTransferBuffer(this->device, it->buffer);
				it = slot.staging.erase(it);
				continue;
			}
			it->used = 0;
			++it;
		}
		for (auto &chunk : slot.vertex)
		{
			chunk.used = 0;
		}
		// Textures released since the last frame started may be in use by the frames still in
		// flight: they go once this slot's next frame, submitted after those, has finished
		{
			std::lock_guard<std::mutex> lock(this->releaseQueueMutex);
			slot.texturesToRelease.insert(slot.texturesToRelease.end(), this->releaseQueue.begin(),
			                              this->releaseQueue.end());
			this->releaseQueue.clear();
		}
		this->uploadCommands = SDL_AcquireGPUCommandBuffer(this->device);
		this->drawCommands = SDL_AcquireGPUCommandBuffer(this->device);
		if (!this->uploadCommands || !this->drawCommands)
		{
			LogError("Cannot acquire command buffers: {0}", SDL_GetError());
			if (this->uploadCommands)
				SDL_CancelGPUCommandBuffer(this->uploadCommands);
			if (this->drawCommands)
				SDL_CancelGPUCommandBuffer(this->drawCommands);
			this->uploadCommands = nullptr;
			this->drawCommands = nullptr;
			return false;
		}
		return true;
	}

	// Records the frame's uploads and submits both command buffers. Returns the frame's fence.
	SDL_GPUFence *submit()
	{
		auto &slot = this->slots[this->currentSlot];
		for (auto &chunk : slot.staging)
		{
			if (chunk.mapped)
			{
				SDL_UnmapGPUTransferBuffer(this->device, chunk.buffer);
				chunk.mapped = nullptr;
			}
		}
		if (!this->textureUploads.empty() || !this->bufferUploads.empty())
		{
			auto copyPass = SDL_BeginGPUCopyPass(this->uploadCommands);
			for (auto &upload : this->textureUploads)
			{
				SDL_GPUTextureTransferInfo source = {};
				source.transfer_buffer = upload.buffer;
				source.offset = upload.offset;
				SDL_GPUTextureRegion destination = {};
				destination.texture = upload.texture;
				destination.layer = upload.layer;
				destination.x = upload.x;
				destination.y = upload.y;
				destination.w = upload.w;
				destination.h = upload.h;
				destination.d = 1;
				SDL_UploadToGPUTexture(copyPass, &source, &destination, false);
			}
			for (auto &upload : this->bufferUploads)
			{
				SDL_GPUTransferBufferLocation source = {};
				source.transfer_buffer = upload.buffer;
				source.offset = upload.offset;
				SDL_GPUBufferRegion destination = {};
				destination.buffer = upload.target;
				destination.offset = upload.targetOffset;
				destination.size = upload.size;
				SDL_UploadToGPUBuffer(copyPass, &source, &destination, false);
			}
			SDL_EndGPUCopyPass(copyPass);
			this->textureUploads.clear();
			this->bufferUploads.clear();
		}
		if (!SDL_SubmitGPUCommandBuffer(this->uploadCommands))
		{
			LogError("Cannot submit uploads: {0}", SDL_GetError());
		}
		slot.fence = SDL_SubmitGPUCommandBufferAndAcquireFence(this->drawCommands);
		if (!slot.fence)
		{
			LogError("Cannot submit a frame: {0}", SDL_GetError());
		}
		this->uploadCommands = nullptr;
		this->drawCommands = nullptr;
		auto fence = slot.fence;
		this->currentSlot = (this->currentSlot + 1) % FRAMES_IN_FLIGHT;
		return fence;
	}

	StagingSpace allocateStaging(Uint32 size)
	{
		StagingSpace space;
		if (!this->ensureFrame())
		{
			return space;
		}
		auto &slot = this->slots[this->currentSlot];
		StagingChunk *chunk = nullptr;
		Uint32 offset = 0;
		for (auto &c : slot.staging)
		{
			offset = (c.used + STAGING_ALIGNMENT - 1) / STAGING_ALIGNMENT * STAGING_ALIGNMENT;
			if (offset + size <= c.size)
			{
				chunk = &c;
				break;
			}
		}
		if (!chunk)
		{
			SDL_GPUTransferBufferCreateInfo info = {};
			info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
			info.size = std::max(size, STAGING_CHUNK_SIZE);
			auto buffer = SDL_CreateGPUTransferBuffer(this->device, &info);
			if (!buffer)
			{
				LogError("Cannot create a transfer buffer of {0} bytes: {1}", info.size,
				         SDL_GetError());
				return space;
			}
			slot.staging.push_back({buffer, info.size});
			chunk = &slot.staging.back();
			offset = 0;
		}
		if (!chunk->mapped)
		{
			// Not cycled: the slot's fence has been waited on, so the GPU is done with it
			chunk->mapped =
			    static_cast<Uint8 *>(SDL_MapGPUTransferBuffer(this->device, chunk->buffer, false));
			if (!chunk->mapped)
			{
				LogError("Cannot map a transfer buffer: {0}", SDL_GetError());
				return space;
			}
		}
		chunk->used = offset + size;
		space.buffer = chunk->buffer;
		space.offset = offset;
		space.data = chunk->mapped + offset;
		return space;
	}

	VertexSpace allocateVertices(Uint32 size)
	{
		VertexSpace space;
		auto &slot = this->slots[this->currentSlot];
		VertexChunk *chunk = nullptr;
		for (auto &c : slot.vertex)
		{
			if (c.used + size <= c.size)
			{
				chunk = &c;
				break;
			}
		}
		if (!chunk)
		{
			SDL_GPUBufferCreateInfo info = {};
			info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
			info.size = std::max(size, VERTEX_CHUNK_SIZE);
			auto buffer = SDL_CreateGPUBuffer(this->device, &info);
			if (!buffer)
			{
				LogError("Cannot create a vertex buffer of {0} bytes: {1}", info.size,
				         SDL_GetError());
				return space;
			}
			slot.vertex.push_back({buffer, info.size});
			chunk = &slot.vertex.back();
		}
		space.buffer = chunk->buffer;
		space.offset = chunk->used;
		chunk->used += size;
		return space;
	}

	void beginPassIfNeeded()
	{
		if (this->renderPass || !this->ensureFrame())
		{
			return;
		}
		auto target = this->surfaceData(this->currentSurface);
		if (!target->texture)
		{
			return;
		}
		SDL_GPUColorTargetInfo info = {};
		info.texture = target->texture;
		info.store_op = SDL_GPU_STOREOP_STORE;
		if (this->pendingClear)
		{
			auto c = *this->pendingClear;
			info.load_op = SDL_GPU_LOADOP_CLEAR;
			info.clear_color = {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f};
			this->pendingClear.reset();
		}
		else if (!target->hasContents)
		{
			// Makes "undefined contents" predictable
			info.load_op = SDL_GPU_LOADOP_CLEAR;
			info.clear_color = {0, 0, 0, 0};
		}
		else
		{
			info.load_op = SDL_GPU_LOADOP_LOAD;
		}
		this->renderPass = SDL_BeginGPURenderPass(this->drawCommands, &info, 1, nullptr);
		if (!this->renderPass)
		{
			LogError("Cannot begin a render pass: {0}", SDL_GetError());
			return;
		}
		target->hasContents = true;
		this->boundPipeline = nullptr;
	}

	void endPass()
	{
		// A clear with nothing drawn after it still has to happen
		if (!this->renderPass && this->pendingClear)
		{
			this->beginPassIfNeeded();
		}
		// A clear that could not begin a pass belongs to this surface: it must not clear the next
		this->pendingClear.reset();
		if (this->renderPass)
		{
			SDL_EndGPURenderPass(this->renderPass);
			this->renderPass = nullptr;
		}
	}

	// False if there is no render pass to draw in
	bool bindPipeline(SDL_GPUGraphicsPipeline *pipeline)
	{
		this->beginPassIfNeeded();
		if (!this->renderPass)
		{
			return false;
		}
		if (this->boundPipeline != pipeline)
		{
			SDL_BindGPUGraphicsPipeline(this->renderPass, pipeline);
			this->boundPipeline = pipeline;
		}
		return true;
	}

	Vec2<float> viewportSize() const
	{
		return {static_cast<float>(this->currentSurface->size.x),
		        static_cast<float>(this->currentSurface->size.y)};
	}

	SDL_GPUTexture *paletteTexture()
	{
		if (!this->currentPalette)
		{
			return this->emptyPalette;
		}
		return this->paletteData(this->currentPalette)->texture;
	}

	sp<GPUImageData> imageData(sp<Image> image)
	{
		auto data = std::dynamic_pointer_cast<GPUImageData>(image->rendererPrivateData);
		if (!data)
		{
			data = mksp<GPUImageData>(this, image);
			image->rendererPrivateData = data;
		}
		return data;
	}

	GPUSurfaceData *surfaceData(sp<Surface> surface)
	{
		auto data = std::dynamic_pointer_cast<GPUSurfaceData>(surface->rendererPrivateData);
		if (!data)
		{
			auto texture = this->createTexture(
			    SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
			    SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, surface->size, 1);
			data = mksp<GPUSurfaceData>(this, texture, surface->size);
			surface->rendererPrivateData = data;
		}
		return data.get();
	}

	sp<GPUPaletteData> paletteData(sp<Palette> palette)
	{
		auto data = std::dynamic_pointer_cast<GPUPaletteData>(palette->rendererPrivateData);
		if (!data)
		{
			Vec2<unsigned int> size = {static_cast<unsigned int>(palette->colours.size()), 1};
			auto texture =
			    this->createTexture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
			                        SDL_GPU_TEXTUREUSAGE_SAMPLER, size, 1);
			this->uploadPixels(texture, 0, {0, 0}, size, palette->colours.data(), 4);
			data = mksp<GPUPaletteData>(this, texture);
			palette->rendererPrivateData = data;
		}
		return data;
	}

	// The image's own texture, for drawing it on its own
	SDL_GPUTexture *ownTexture(sp<Image> image, bool paletted)
	{
		auto data = this->imageData(image);
		if (!data->texture)
		{
			data->texture = this->createTexture(SDL_GPU_TEXTURETYPE_2D,
			                                    paletted ? SDL_GPU_TEXTUREFORMAT_R8_UNORM
			                                             : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
			                                    SDL_GPU_TEXTUREUSAGE_SAMPLER, image->size, 1);
			this->uploadImage(image, data->texture, 0, {0, 0});
		}
		return data->texture;
	}

	// A surface drawn from before anything was drawn into it reads as transparent black
	void ensureContents(GPUSurfaceData &surface)
	{
		if (surface.hasContents)
		{
			return;
		}
		std::vector<Uint8> zeros(surface.size.x * surface.size.y * 4, 0);
		this->uploadPixels(surface.texture, 0, {0, 0}, surface.size, zeros.data(), 4);
		surface.hasContents = true;
	}

	void addSprite(sp<Image> image, bool paletted, Vec2<float> position, Vec2<float> size,
	               Colour tint)
	{
		auto data = this->imageData(image);
		if (data->page == -1)
		{
			(paletted ? this->paletteSheet : this->rgbSheet)->addSprite(data);
		}
		if (this->spriteBatch.size() >= SPRITE_BATCH_SIZE)
		{
			this->flushSprites();
		}
		this->spriteBatch.push_back(
		    {paletted ? 1 : 0, data->page, data->position, data->size, position, size, tint});
	}

	void flushSprites()
	{
		if (this->spriteBatch.empty())
		{
			return;
		}
		const Uint32 bytes = this->spriteBatch.size() * sizeof(SpriteInstance);
		auto staging = this->allocateStaging(bytes);
		auto vertices = this->allocateVertices(bytes);
		if (!staging.data || !vertices.buffer || !this->bindPipeline(this->spritePipeline))
		{
			this->spriteBatch.clear();
			return;
		}
		std::memcpy(staging.data, this->spriteBatch.data(), bytes);
		this->bufferUploads.push_back(
		    {staging.buffer, staging.offset, vertices.buffer, vertices.offset, bytes});
		SDL_GPUBufferBinding binding = {vertices.buffer, vertices.offset};
		SDL_BindGPUVertexBuffers(this->renderPass, 0, &binding, 1);
		SDL_GPUTextureSamplerBinding samplers[3] = {
		    {this->paletteSheet->texture ? this->paletteSheet->texture : this->emptyPalettedSheet,
		     this->nearestSampler},
		    {this->rgbSheet->texture ? this->rgbSheet->texture : this->emptyRGBSheet,
		     this->nearestSampler},
		    {this->paletteTexture(), this->nearestSampler}};
		SDL_BindGPUFragmentSamplers(this->renderPass, 0, samplers, 3);
		auto viewport = this->viewportSize();
		ViewportUniforms uniforms = {{viewport.x, viewport.y}, {0, 0}};
		SDL_PushGPUVertexUniformData(this->drawCommands, 0, &uniforms, sizeof(uniforms));
		SDL_DrawGPUPrimitives(this->renderPass, 4, this->spriteBatch.size(), 0, 0);
		this->spriteBatch.clear();
	}

	// The GLES renderer's TexturedDrawMachine::draw
	void drawQuad(bool paletted, SDL_GPUTexture *texture, SDL_GPUSampler *sampler,
	              Vec2<float> tex_size, Vec2<float> screenPos, Vec2<float> screenSize,
	              Vec2<float> rotationCenter, float rotationAngleRadians, Colour tint)
	{
		static const Vec2<float> identity_quad[4] = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};
		auto viewport_size = this->viewportSize();
		QuadUniforms uniforms = {};
		auto rotMatrix = glm::rotate(rotationAngleRadians, Vec3<float>{0.0f, 0.0f, 1.0f});
		for (unsigned int i = 0; i < 4; i++)
		{
			auto p = identity_quad[i];
			p *= screenSize;
			p -= rotationCenter;
			glm::vec4 transformed = rotMatrix * glm::vec4{p.x, p.y, 0.0f, 1.0f};
			p.x = transformed.x;
			p.y = transformed.y;
			p += rotationCenter;
			p += screenPos;
			// p is now in 0..viewport_size coords - scale to (-1..1)
			p /= viewport_size;
			p -= Vec2<float>{0.5f, 0.5f};
			p *= Vec2<float>{2.0f, 2.0f};
			uniforms.position_texcoord[i][0] = p.x;
			uniforms.position_texcoord[i][1] = p.y;
			uniforms.position_texcoord[i][2] = identity_quad[i].x;
			uniforms.position_texcoord[i][3] = identity_quad[i].y;
		}
		uniforms.tint[0] = tint.r / 255.0f;
		uniforms.tint[1] = tint.g / 255.0f;
		uniforms.tint[2] = tint.b / 255.0f;
		uniforms.tint[3] = tint.a / 255.0f;
		uniforms.tex_size[0] = tex_size.x;
		uniforms.tex_size[1] = tex_size.y;
		if (!texture || !this->bindPipeline(paletted ? this->texturedPalettePipeline
		                                             : this->texturedRGBPipeline))
		{
			return;
		}
		if (paletted)
		{
			SDL_GPUTextureSamplerBinding samplers[2] = {
			    {texture, this->nearestSampler}, {this->paletteTexture(), this->nearestSampler}};
			SDL_BindGPUFragmentSamplers(this->renderPass, 0, samplers, 2);
		}
		else
		{
			SDL_GPUTextureSamplerBinding binding = {texture, sampler};
			SDL_BindGPUFragmentSamplers(this->renderPass, 0, &binding, 1);
		}
		SDL_PushGPUVertexUniformData(this->drawCommands, 0, &uniforms, sizeof(uniforms));
		SDL_DrawGPUPrimitives(this->renderPass, 4, 1, 0, 0);
	}

	void drawImageQuad(sp<Image> i, Vec2<float> screenPos, Vec2<float> screenSize,
	                   Vec2<float> rotationCenter, float rotationAngleRadians, Scaler scaler,
	                   Colour tint)
	{
		Vec2<float> size = i->size;
		if (auto paletteImage = std::dynamic_pointer_cast<PaletteImage>(i))
		{
			this->drawQuad(true, this->ownTexture(paletteImage, true), this->nearestSampler, size,
			               screenPos, screenSize, rotationCenter, rotationAngleRadians, tint);
			return;
		}
		auto sampler = scaler == Scaler::Linear ? this->linearSampler : this->nearestSampler;
		if (auto rgbImage = std::dynamic_pointer_cast<RGBImage>(i))
		{
			this->drawQuad(false, this->ownTexture(rgbImage, false), sampler, size, screenPos,
			               screenSize, rotationCenter, rotationAngleRadians, tint);
			return;
		}
		if (auto surface = std::dynamic_pointer_cast<Surface>(i))
		{
			auto data = std::dynamic_pointer_cast<GPUSurfaceData>(surface->rendererPrivateData);
			if (!data)
			{
				LogWarning("Drawing using undefined surface contents");
			}
			auto surfaceData = this->surfaceData(surface);
			this->ensureContents(*surfaceData);
			this->drawQuad(false, surfaceData->texture, sampler, size, screenPos, screenSize,
			               rotationCenter, rotationAngleRadians, tint);
			return;
		}
		LogError("Unknown image type");
	}

	void drawShape(SDL_GPUGraphicsPipeline *pipeline, const Vec2<float> *positions,
	               unsigned int count, Colour c)
	{
		ShapeUniforms uniforms = {};
		for (unsigned int i = 0; i < count; i++)
		{
			uniforms.positions[i][0] = positions[i].x;
			uniforms.positions[i][1] = positions[i].y;
			uniforms.colours[i][0] = c.r / 255.0f;
			uniforms.colours[i][1] = c.g / 255.0f;
			uniforms.colours[i][2] = c.b / 255.0f;
			uniforms.colours[i][3] = c.a / 255.0f;
		}
		auto viewport = this->viewportSize();
		uniforms.viewport_size[0] = viewport.x;
		uniforms.viewport_size[1] = viewport.y;
		if (!this->bindPipeline(pipeline))
		{
			return;
		}
		SDL_PushGPUVertexUniformData(this->drawCommands, 0, &uniforms, sizeof(uniforms));
		SDL_DrawGPUPrimitives(this->renderPass, count, 1, 0, 0);
	}

	void logLiveCounts(const char *when)
	{
		unsigned int stagingChunks = 0, vertexChunks = 0;
		for (auto &slot : this->slots)
		{
			stagingChunks += slot.staging.size();
			vertexChunks += slot.vertex.size();
		}
		LogInfo("GPU objects {0}: {1} textures, {2} transfer buffers, {3} vertex buffers, sheet "
		        "pages {4} paletted and {5} RGB",
		        when, this->liveTextures.size(), stagingChunks, vertexChunks,
		        this->paletteSheet ? this->paletteSheet->pageCount() : 0,
		        this->rgbSheet ? this->rgbSheet->pageCount() : 0);
	}

  public:
	SDLGPURenderer(SDL_GPUDevice *device, SDL_Window *window, bool logCounts)
	    : device(device), window(window), logCounts(logCounts)
	{
	}

	// False if the renderer can't run on this device
	bool initialise()
	{
		LogInfo("SDL GPU driver: {0}", SDL_GetGPUDeviceDriver(this->device));
		auto formats = SDL_GetGPUShaderFormats(this->device);
		if (formats & SDL_GPU_SHADERFORMAT_MSL)
		{
			this->shadersMSL = true;
		}
		else if (!(formats & SDL_GPU_SHADERFORMAT_SPIRV))
		{
			LogInfo("The GPU device takes neither SPIR-V nor Metal shaders");
			return false;
		}
		if (!SDL_GPUTextureSupportsFormat(this->device, SDL_GPU_TEXTUREFORMAT_R8_UNORM,
		                                  SDL_GPU_TEXTURETYPE_2D_ARRAY,
		                                  SDL_GPU_TEXTUREUSAGE_SAMPLER) ||
		    !SDL_GPUTextureSupportsFormat(
		        this->device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTURETYPE_2D,
		        SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER))
		{
			LogInfo("The GPU device lacks a texture format the renderer needs");
			return false;
		}

		auto presentMode = SDL_GPU_PRESENTMODE_VSYNC;
		if (Options::swapInterval.get() == 0 &&
		    SDL_WindowSupportsGPUPresentMode(this->device, this->window,
		                                     SDL_GPU_PRESENTMODE_IMMEDIATE))
		{
			presentMode = SDL_GPU_PRESENTMODE_IMMEDIATE;
		}
		if (!SDL_SetGPUSwapchainParameters(this->device, this->window,
		                                   SDL_GPU_SWAPCHAINCOMPOSITION_SDR, presentMode))
		{
			LogWarning("Cannot set the present mode: {0}", SDL_GetError());
		}
		else
		{
			// A window on macOS is paced by the display even when immediate: CAMetalLayer hands
			// out drawables at the compositor's pace
			LogInfo("Present mode: {0}",
			        presentMode == SDL_GPU_PRESENTMODE_IMMEDIATE ? "immediate" : "vsync");
		}
		auto swapchainFormat = SDL_GetGPUSwapchainTextureFormat(this->device, this->window);

		const ShaderCode spriteVert = {sprite_vert_spv, sizeof(sprite_vert_spv), sprite_vert_msl,
		                               sizeof(sprite_vert_msl)};
		const ShaderCode spriteFrag = {sprite_frag_spv, sizeof(sprite_frag_spv), sprite_frag_msl,
		                               sizeof(sprite_frag_msl)};
		const ShaderCode texturedVert = {textured_vert_spv, sizeof(textured_vert_spv),
		                                 textured_vert_msl, sizeof(textured_vert_msl)};
		const ShaderCode texturedRGBFrag = {textured_rgb_frag_spv, sizeof(textured_rgb_frag_spv),
		                                    textured_rgb_frag_msl, sizeof(textured_rgb_frag_msl)};
		const ShaderCode texturedPaletteFrag = {
		    textured_palette_frag_spv, sizeof(textured_palette_frag_spv), textured_palette_frag_msl,
		    sizeof(textured_palette_frag_msl)};
		const ShaderCode colouredVert = {coloured_vert_spv, sizeof(coloured_vert_spv),
		                                 coloured_vert_msl, sizeof(coloured_vert_msl)};
		const ShaderCode colouredFrag = {coloured_frag_spv, sizeof(coloured_frag_spv),
		                                 coloured_frag_msl, sizeof(coloured_frag_msl)};
		const ShaderCode presentVert = {present_vert_spv, sizeof(present_vert_spv),
		                                present_vert_msl, sizeof(present_vert_msl)};
		const ShaderCode presentFrag = {present_frag_spv, sizeof(present_frag_spv),
		                                present_frag_msl, sizeof(present_frag_msl)};

		SDL_GPUVertexBufferDescription instanceBuffer = {};
		instanceBuffer.slot = 0;
		instanceBuffer.pitch = sizeof(SpriteInstance);
		instanceBuffer.input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
		const SDL_GPUVertexAttribute instanceAttributes[7] = {
		    {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_INT, offsetof(SpriteInstance, uses_palette)},
		    {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_INT, offsetof(SpriteInstance, page)},
		    {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
		     offsetof(SpriteInstance, spritesheet_position)},
		    {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(SpriteInstance, spritesheet_size)},
		    {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(SpriteInstance, screen_position)},
		    {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(SpriteInstance, screen_size)},
		    {6, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(SpriteInstance, tint)}};
		SDL_GPUVertexInputState spriteInput = {};
		spriteInput.vertex_buffer_descriptions = &instanceBuffer;
		spriteInput.num_vertex_buffers = 1;
		spriteInput.vertex_attributes = instanceAttributes;
		spriteInput.num_vertex_attributes = 7;

		const auto target = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
		this->spritePipeline =
		    this->createPipeline(spriteVert, 1, spriteFrag, 3, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
		                         target, true, spriteInput);
		this->texturedRGBPipeline = this->createPipeline(
		    texturedVert, 1, texturedRGBFrag, 1, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, target, true);
		this->texturedPalettePipeline =
		    this->createPipeline(texturedVert, 1, texturedPaletteFrag, 2,
		                         SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, target, true);
		this->quadPipeline = this->createPipeline(
		    colouredVert, 1, colouredFrag, 0, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, target, true);
		this->presentPipeline =
		    this->createPipeline(presentVert, 0, presentFrag, 1, SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
		                         swapchainFormat, false, {}, 1);
		this->nearestSampler = this->createSampler(SDL_GPU_FILTER_NEAREST);
		this->linearSampler = this->createSampler(SDL_GPU_FILTER_LINEAR);
		if (!this->spritePipeline || !this->texturedRGBPipeline || !this->texturedPalettePipeline ||
		    !this->quadPipeline || !this->presentPipeline || !this->nearestSampler ||
		    !this->linearSampler)
		{
			return false;
		}

		this->emptyPalettedSheet =
		    this->createTexture(SDL_GPU_TEXTURETYPE_2D_ARRAY, SDL_GPU_TEXTUREFORMAT_R8_UNORM,
		                        SDL_GPU_TEXTUREUSAGE_SAMPLER, {1, 1}, 1);
		this->emptyRGBSheet =
		    this->createTexture(SDL_GPU_TEXTURETYPE_2D_ARRAY, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
		                        SDL_GPU_TEXTUREUSAGE_SAMPLER, {1, 1}, 1);
		this->emptyPalette =
		    this->createTexture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
		                        SDL_GPU_TEXTUREUSAGE_SAMPLER, {256, 1}, 1);
		if (!this->emptyPalettedSheet || !this->emptyRGBSheet || !this->emptyPalette)
		{
			return false;
		}
		const Uint8 zero[4] = {0, 0, 0, 0};
		this->uploadPixels(this->emptyPalettedSheet, 0, {0, 0}, {1, 1}, zero, 1);
		this->uploadPixels(this->emptyRGBSheet, 0, {0, 0}, {1, 1}, zero, 4);
		const std::vector<Colour> black(256, Colour{0, 0, 0, 255});
		this->uploadPixels(this->emptyPalette, 0, {0, 0}, {256, 1}, black.data(), 4);
		this->paletteSheet = mkup<Spritesheet>(*this, SDL_GPU_TEXTUREFORMAT_R8_UNORM);
		this->rgbSheet = mkup<Spritesheet>(*this, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);

		// The window's size, not its pixels: a window with the full pixel density (HighDPI) is
		// drawn at its size and scaled up when presenting
		int width = 0, height = 0;
		SDL_GetWindowSize(this->window, &width, &height);
		LogInfo("Back buffer {0}x{1}", width, height);
		this->defaultSurface = mksp<Surface>(Vec2<unsigned int>{static_cast<unsigned int>(width),
		                                                        static_cast<unsigned int>(height)});
		if (!this->surfaceData(this->defaultSurface)->texture)
		{
			return false;
		}
		this->currentSurface = this->defaultSurface;
		this->lastCountLogTicks = SDL_GetTicks();
		renderer_dead = false;
		return true;
	}

	~SDLGPURenderer() override
	{
		if (this->drawCommands)
		{
			this->spriteBatch.clear();
			this->endPass();
			this->submit();
		}
		SDL_WaitForGPUIdle(this->device);
		this->logLiveCounts("at shutdown");
		// From here on, the destructors of images and surfaces that outlive the renderer do nothing
		renderer_dead = true;
		for (auto &slot : this->slots)
		{
			if (slot.fence)
				SDL_ReleaseGPUFence(this->device, slot.fence);
			for (auto &chunk : slot.staging)
			{
				if (chunk.mapped)
					SDL_UnmapGPUTransferBuffer(this->device, chunk.buffer);
				SDL_ReleaseGPUTransferBuffer(this->device, chunk.buffer);
			}
			for (auto &chunk : slot.vertex)
				SDL_ReleaseGPUBuffer(this->device, chunk.buffer);
			// These textures are still in the registry, so they are released below
			slot.texturesToRelease.clear();
		}
		{
			std::lock_guard<std::mutex> lock(this->releaseQueueMutex);
			this->releaseQueue.clear();
		}
		for (auto texture : this->liveTextures)
			SDL_ReleaseGPUTexture(this->device, texture);
		this->liveTextures.clear();
		for (auto pipeline :
		     {this->spritePipeline, this->texturedRGBPipeline, this->texturedPalettePipeline,
		      this->quadPipeline, this->presentPipeline})
		{
			if (pipeline)
				SDL_ReleaseGPUGraphicsPipeline(this->device, pipeline);
		}
		for (auto sampler : {this->nearestSampler, this->linearSampler})
		{
			if (sampler)
				SDL_ReleaseGPUSampler(this->device, sampler);
		}
		SDL_ReleaseWindowFromGPUDevice(this->device, this->window);
		SDL_DestroyGPUDevice(this->device);
	}

	// Null if SDL can't make it
	SDL_GPUTexture *createTexture(SDL_GPUTextureType type, SDL_GPUTextureFormat format,
	                              SDL_GPUTextureUsageFlags usage, Vec2<unsigned int> size,
	                              unsigned int layers)
	{
		SDL_GPUTextureCreateInfo info = {};
		info.type = type;
		info.format = format;
		info.usage = usage;
		info.width = size.x;
		info.height = size.y;
		info.layer_count_or_depth = layers;
		info.num_levels = 1;
		auto texture = SDL_CreateGPUTexture(this->device, &info);
		if (!texture)
		{
			LogError("Cannot create a {0}x{1}x{2} texture: {3}", size.x, size.y, layers,
			         SDL_GetError());
			return nullptr;
		}
		this->liveTextures.insert(texture);
		return texture;
	}

	// Any thread. The texture goes once no frame in flight can use it.
	void releaseTexture(SDL_GPUTexture *texture)
	{
		if (!texture)
		{
			return;
		}
		std::lock_guard<std::mutex> lock(this->releaseQueueMutex);
		this->releaseQueue.push_back(texture);
	}

	// Copies tightly packed pixels into a texture region, at the start of the next submitted frame
	void uploadPixels(SDL_GPUTexture *texture, unsigned int layer, Vec2<int> position,
	                  Vec2<unsigned int> size, const void *pixels, unsigned int bytesPerPixel)
	{
		// Vulkan refuses empty copies; some images (blank glyphs) have no pixels
		if (!texture || size.x == 0 || size.y == 0)
		{
			return;
		}
		const Uint32 bytes = size.x * size.y * bytesPerPixel;
		auto staging = this->allocateStaging(bytes);
		if (!staging.data)
		{
			return;
		}
		std::memcpy(staging.data, pixels, bytes);
		this->textureUploads.push_back({staging.buffer, staging.offset, texture, layer,
		                                static_cast<Uint32>(position.x),
		                                static_cast<Uint32>(position.y), size.x, size.y});
	}

	void uploadImage(sp<Image> image, SDL_GPUTexture *texture, unsigned int layer,
	                 Vec2<int> position)
	{
		if (auto rgbImage = std::dynamic_pointer_cast<RGBImage>(image))
		{
			RGBImageLock l(rgbImage);
			this->uploadPixels(texture, layer, position, image->size, l.getData(), 4);
			return;
		}
		if (auto palImage = std::dynamic_pointer_cast<PaletteImage>(image))
		{
			PaletteImageLock l(palImage);
			this->uploadPixels(texture, layer, position, image->size, l.getData(), 1);
			return;
		}
		LogError("Unknown image type");
	}

	// Submits what the frame has recorded so far; drawing goes on in a new command buffer
	void submitRecorded()
	{
		if (!this->drawCommands)
		{
			return;
		}
		this->flushSprites();
		this->endPass();
		this->submit();
	}

	sp<Image> readBack(GPUSurfaceData &surface)
	{
		if (!this->ensureFrame())
		{
			return nullptr;
		}
		this->flushSprites();
		this->endPass();
		this->ensureContents(surface);
		const Uint32 bytes = surface.size.x * surface.size.y * 4;
		SDL_GPUTransferBufferCreateInfo info = {};
		info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
		info.size = bytes;
		auto download = SDL_CreateGPUTransferBuffer(this->device, &info);
		if (!download)
		{
			LogError("Cannot create a download buffer: {0}", SDL_GetError());
			return nullptr;
		}
		auto copyPass = SDL_BeginGPUCopyPass(this->drawCommands);
		SDL_GPUTextureRegion source = {};
		source.texture = surface.texture;
		source.w = surface.size.x;
		source.h = surface.size.y;
		source.d = 1;
		SDL_GPUTextureTransferInfo destination = {};
		destination.transfer_buffer = download;
		SDL_DownloadFromGPUTexture(copyPass, &source, &destination);
		SDL_EndGPUCopyPass(copyPass);
		// No picture rather than one the GPU has not written
		sp<RGBImage> image;
		auto fence = this->submit();
		if (!fence || !SDL_WaitForGPUFences(this->device, true, &fence, 1))
		{
			LogError("Cannot wait for the read-back: {0}", SDL_GetError());
		}
		else if (auto pixels = SDL_MapGPUTransferBuffer(this->device, download, false))
		{
			image = mksp<RGBImage>(surface.size);
			RGBImageLock l(image);
			std::memcpy(l.getData(), pixels, bytes);
			SDL_UnmapGPUTransferBuffer(this->device, download);
		}
		else
		{
			LogError("Cannot map the download buffer: {0}", SDL_GetError());
		}
		SDL_ReleaseGPUTransferBuffer(this->device, download);
		return image;
	}

	void newFrame() override
	{
		if (this->logCounts && SDL_GetTicks() - this->lastCountLogTicks >= 60000)
		{
			this->lastCountLogTicks = SDL_GetTicks();
			this->logLiveCounts("now");
		}
	}

	void clear(Colour c) override
	{
		this->flushSprites();
		if (this->renderPass)
		{
			SDL_EndGPURenderPass(this->renderPass);
			this->renderPass = nullptr;
		}
		this->pendingClear = c;
	}
	void setPalette(sp<Palette> p) override
	{
		this->flushSprites();
		this->currentPalette = p;
		if (p)
		{
			this->paletteData(p);
		}
	}
	sp<Palette> getPalette() override { return this->currentPalette; }
	void draw(sp<Image> i, Vec2<float> position) override
	{
		this->drawScaled(i, position, i->size, Scaler::Nearest);
	}
	void drawRotated(sp<Image> i, Vec2<float> center, Vec2<float> position, float angle) override
	{
		this->flushSprites();
		this->drawImageQuad(i, position, i->size, center, angle, Scaler::Linear,
		                    {255, 255, 255, 255});
	}
	void drawScaled(sp<Image> i, Vec2<float> position, Vec2<float> size, Scaler scaler) override
	{
		const bool small =
		    i->size.x <= MAX_SPRITE_SIZE_TO_PACK.x && i->size.y <= MAX_SPRITE_SIZE_TO_PACK.y;
		if (small && std::dynamic_pointer_cast<PaletteImage>(i))
		{
			this->addSprite(i, true, position, size, {255, 255, 255, 255});
			return;
		}
		if (small && scaler == Scaler::Nearest && std::dynamic_pointer_cast<RGBImage>(i))
		{
			this->addSprite(i, false, position, size, {255, 255, 255, 255});
			return;
		}
		this->flushSprites();
		this->drawImageQuad(i, position, size, {0, 0}, 0, scaler, {255, 255, 255, 255});
	}
	void drawTinted(sp<Image> i, Vec2<float> position, Colour tint) override
	{
		const bool small =
		    i->size.x <= MAX_SPRITE_SIZE_TO_PACK.x && i->size.y <= MAX_SPRITE_SIZE_TO_PACK.y;
		if (small && std::dynamic_pointer_cast<PaletteImage>(i))
		{
			this->addSprite(i, true, position, i->size, tint);
			return;
		}
		if (small && std::dynamic_pointer_cast<RGBImage>(i))
		{
			this->addSprite(i, false, position, i->size, tint);
			return;
		}
		this->flushSprites();
		this->drawImageQuad(i, position, i->size, {0, 0}, 0, Scaler::Nearest, tint);
	}
	void drawFilledRect(Vec2<float> position, Vec2<float> size, Colour c) override
	{
		this->flushSprites();
		static const Vec2<float> identity_quad[4] = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};
		Vec2<float> positions[4];
		for (int i = 0; i < 4; i++)
		{
			positions[i] = position + size * identity_quad[i];
		}
		this->drawShape(this->quadPipeline, positions, 4, c);
	}
	void drawRect(Vec2<float> position, Vec2<float> size, Colour c, float thickness) override
	{
		// The GLES renderer's four rectangles, whose corners don't overlap
		Vec2<float> p0 = position;
		Vec2<float> p1 = position + size;

		Vec2<float> A = {p0};
		Vec2<float> sizeA = {size.x - thickness, thickness};

		Vec2<float> B = {p1.x - thickness, p0.y};
		Vec2<float> sizeB = {thickness, size.y - thickness};

		Vec2<float> C = {p0.x + thickness, p1.y - thickness};
		Vec2<float> sizeC = {size.x - thickness, thickness};

		Vec2<float> D = {p0.x, p0.y + thickness};
		Vec2<float> sizeD = {thickness, size.y - thickness};

		this->drawFilledRect(A, sizeA, c);
		this->drawFilledRect(B, sizeB, c);
		this->drawFilledRect(C, sizeC, c);
		this->drawFilledRect(D, sizeD, c);
	}
	void drawLine(Vec2<float> p1, Vec2<float> p2, Colour c, float thickness) override
	{
		this->flushSprites();
		// The GLES renderer's half-pixel offset
		Vec2<float> a = p1 + Vec2<float>{0.5, 0.5};
		Vec2<float> b = p2 + Vec2<float>{0.5, 0.5};
		// Drawn as the quad an OpenGL line covers, because API lines differ from OpenGL's at the
		// ends and along diagonals: the line widened across its minor axis, between the points
		// on the major axis where its first and last pixels start and stop
		const Vec2<float> d = b - a;
		const bool xMajor = std::abs(d.x) >= std::abs(d.y);
		const float majorA = xMajor ? a.x : a.y;
		const float majorB = xMajor ? b.x : b.y;
		const float minorA = xMajor ? a.y : a.x;
		const float minorB = xMajor ? b.y : b.x;
		if (majorA == majorB)
		{
			return;
		}
		const bool forwards = majorB > majorA;
		const float start = lineEnd(a, xMajor, forwards);
		const float stop = lineEnd(b, xMajor, forwards);
		const float slope = (minorB - minorA) / (majorB - majorA);
		const float half = std::max(thickness, 1.0f) / 2;
		auto corner = [&](float major, float side)
		{
			const float minor = minorA + (major - majorA) * slope + side;
			return xMajor ? Vec2<float>{major, minor} : Vec2<float>{minor, major};
		};
		Vec2<float> positions[4] = {corner(start, -half), corner(start, half), corner(stop, -half),
		                            corner(stop, half)};
		this->drawShape(this->quadPipeline, positions, 4, c);
	}
	// Where an OpenGL line's pixels start or stop along its major axis. An end inside a pixel's
	// diamond (less than half a pixel from its centre, in x and y together) takes that pixel in
	// as the first point and leaves it out as the last (the diamond-exit rule), so the quad's
	// end goes to the pixel's edge that does that; any other end lies between pixel centres.
	static float lineEnd(Vec2<float> point, bool xMajor, bool forwards)
	{
		const Vec2<float> centre = {std::floor(point.x) + 0.5f, std::floor(point.y) + 0.5f};
		const float major = xMajor ? point.x : point.y;
		if (std::abs(point.x - centre.x) + std::abs(point.y - centre.y) >= 0.5f)
		{
			return major;
		}
		return forwards ? std::floor(major) : std::floor(major) + 1.0f;
	}
	void flush() override { this->flushSprites(); }
	UString getName() override
	{
		return format("SDL_GPU Renderer ({0})", SDL_GetGPUDeviceDriver(this->device));
	}
	void present() override
	{
		if (!this->ensureFrame())
		{
			return;
		}
		this->flushSprites();
		this->endPass();
		SDL_GPUTexture *swapchain = nullptr;
		Uint32 width = 0, height = 0;
		if (!SDL_WaitAndAcquireGPUSwapchainTexture(this->drawCommands, this->window, &swapchain,
		                                           &width, &height))
		{
			LogError("Cannot acquire the window's texture: {0}", SDL_GetError());
		}
		// No texture when the window is minimised: the frame is drawn, not shown
		if (swapchain)
		{
			auto backBuffer = this->surfaceData(this->defaultSurface);
			const Vec2<int> source = {(int)backBuffer->size.x, (int)backBuffer->size.y};
			Vec2<int> position, size;
			presentArea(source, {(int)width, (int)height}, this->integerScale, position, size);
			const bool fills =
			    position == Vec2<int>{0, 0} && size == Vec2<int>{(int)width, (int)height};
			SDL_GPUColorTargetInfo info = {};
			info.texture = swapchain;
			// Black bars round a frame that does not fill the window
			info.load_op = fills ? SDL_GPU_LOADOP_DONT_CARE : SDL_GPU_LOADOP_CLEAR;
			info.clear_color = {0.0f, 0.0f, 0.0f, 1.0f};
			info.store_op = SDL_GPU_STOREOP_STORE;
			auto pass = SDL_BeginGPURenderPass(this->drawCommands, &info, 1, nullptr);
			if (pass)
			{
				const SDL_GPUViewport viewport = {
				    (float)position.x, (float)position.y, (float)size.x, (float)size.y, 0.0f, 1.0f};
				SDL_SetGPUViewport(pass, &viewport);
				// A frame shown at its size, or the nearest filter, takes whole pixels; sharp
				// bilinear blends them in the shader from a linear sample. Scanlines need each
				// row at least two window pixels high; below that they are sharp bilinear.
				// CRT needs rows three window pixels high (two are equally far from the beam's
				// middle), and is scanlines below that; Scale2x needs pixels two window pixels
				// wide and high. Below their sizes they are sharp bilinear.
				const bool sameSize = size == source;
				const bool twiceHigh = size.y >= 2 * source.y;
				const bool crt = !sameSize && this->presentFilter == PresentFilter::Crt &&
				                 size.y >= 3 * source.y;
				const bool scanlines = !sameSize && !crt && twiceHigh &&
				                       (this->presentFilter == PresentFilter::Scanlines ||
				                        this->presentFilter == PresentFilter::Crt);
				const bool scale2x = !sameSize && this->presentFilter == PresentFilter::Scale2x &&
				                     twiceHigh && size.x >= 2 * source.x;
				const bool sharp =
				    !sameSize && (this->presentFilter == PresentFilter::SharpBilinear ||
				                  this->presentFilter == PresentFilter::Scanlines ||
				                  this->presentFilter == PresentFilter::Crt ||
				                  this->presentFilter == PresentFilter::Scale2x);
				const bool nearest = sameSize || this->presentFilter == PresentFilter::Nearest;
				SDL_GPUTextureSamplerBinding binding = {
				    backBuffer->texture, nearest ? this->nearestSampler : this->linearSampler};
				const float uniforms[8] = {(float)source.x,
				                           (float)source.y,
				                           (float)size.x / std::max(1, source.x),
				                           (float)size.y / std::max(1, source.y),
				                           scale2x     ? 4.0f
				                           : crt       ? 3.0f
				                           : scanlines ? 2.0f
				                           : sharp     ? 1.0f
				                                       : 0.0f,
				                           0.4f,
				                           0.0f,
				                           0.0f};
				SDL_BindGPUGraphicsPipeline(pass, this->presentPipeline);
				SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
				SDL_PushGPUFragmentUniformData(this->drawCommands, 0, uniforms, sizeof(uniforms));
				SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
				SDL_EndGPURenderPass(pass);
			}
		}
		this->submit();
	}
	sp<Surface> getDefaultSurface() override { return this->defaultSurface; }
	bool presentScaled(Vec2<int> displaySize, PresentFilter filter, bool integerScale) override
	{
		this->presentFilter = filter;
		this->integerScale = integerScale;
		if (displaySize.x <= 0 || displaySize.y <= 0)
		{
			return false;
		}
		const Vec2<unsigned int> size = {(unsigned int)displaySize.x, (unsigned int)displaySize.y};
		if (this->defaultSurface && this->defaultSurface->size == size)
		{
			return true;
		}
		// The back buffer becomes the display's size: the frame is drawn at it and scaled into
		// the window by present()
		auto surface = mksp<Surface>(size);
		if (!this->surfaceData(surface)->texture)
		{
			LogError("Cannot make a {0} back buffer", displaySize);
			return false;
		}
		const bool wasCurrent = this->currentSurface == this->defaultSurface;
		this->defaultSurface = surface;
		if (wasCurrent)
		{
			this->currentSurface = surface;
		}
		LogInfo("Back buffer {0}", displaySize);
		return true;
	}
};

GPUImageData::~GPUImageData()
{
	if (!renderer_dead)
	{
		owner->releaseTexture(this->texture);
	}
}

GPUSurfaceData::~GPUSurfaceData()
{
	if (!renderer_dead)
	{
		owner->releaseTexture(this->texture);
	}
}

sp<Image> GPUSurfaceData::readBack() { return owner->readBack(*this); }

GPUPaletteData::~GPUPaletteData()
{
	if (!renderer_dead)
	{
		owner->releaseTexture(this->texture);
	}
}

void Spritesheet::upload(sp<GPUImageData> entry)
{
	LogAssert(entry->page >= 0);
	LogAssert(entry->page < (int)this->pages.size());
	auto image = entry->parent.lock();
	if (!image)
	{
		LogError("Spritesheet entry has no parent");
		return;
	}
	owner.uploadImage(image, this->texture, entry->page, entry->position);
}

// A texture array's length is fixed, so a new page means a new texture with everything uploaded
// again (as the GLES renderer does). Draws already recorded keep the old texture until their
// frame has finished.
void Spritesheet::recreateTexture()
{
	owner.releaseTexture(this->texture);
	this->texture = owner.createTexture(SDL_GPU_TEXTURETYPE_2D_ARRAY, this->format,
	                                    SDL_GPU_TEXTUREUSAGE_SAMPLER, SPRITESHEET_PAGE_SIZE,
	                                    this->pages.size());
	for (auto &page : this->pages)
	{
		for (auto &entry : page->entries)
		{
			auto entryPtr = entry.lock();
			// Images dropped since packing leave their space unused
			if (!entryPtr)
				continue;
			this->upload(entryPtr);
		}
	}
}

void Spritesheet::addSprite(sp<GPUImageData> entry)
{
	LogAssert(entry->page == -1);
	LogAssert(entry->size.x < SPRITESHEET_PAGE_SIZE.x);
	LogAssert(entry->size.y < SPRITESHEET_PAGE_SIZE.y);
	for (auto &page : this->pages)
	{
		if (page->addEntry(entry))
		{
			this->upload(entry);
			return;
		}
	}
	// Images are loaded again (each battle loads its own), so space packed for images since
	// destroyed would pile up in new pages: a page whose images are all gone is reused first.
	// What the frame has recorded is submitted before, since this frame's uploads run before
	// its draws and could otherwise overwrite an image drawn earlier in the frame.
	for (auto &page : this->pages)
	{
		if (page->unused())
		{
			owner.submitRecorded();
			page->reset();
			if (page->addEntry(entry))
			{
				LogInfo("Reusing spritesheet page {0}", entry->page);
				this->upload(entry);
				return;
			}
		}
	}
	LogInfo("Creating spritesheet page {0}", (int)pages.size());
	auto page =
	    mksp<SpritesheetPage>((int)pages.size(), SPRITESHEET_PAGE_SIZE, SPRITESHEET_NODE_COUNT);
	if (!page->addEntry(entry))
	{
		LogError("Failed to pack a {0} sized sprite in a new page of size {1}?", entry->size,
		         SPRITESHEET_PAGE_SIZE);
	}
	this->pages.push_back(page);
	this->recreateTexture();
}

class SDLGPURendererFactory : public RendererFactory
{
  public:
	Renderer *create(SDL_Window *window) override
	{
		// Debug mode turns on the Vulkan validation layer or Metal's checks
		bool debug = SDL_GetHintBoolean("OPENAPOC_GPU_DEBUG", false);
#ifdef DEBUG_RENDERER
		debug = true;
#endif
		auto device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL,
		                                  debug, nullptr);
		if (!device)
		{
			LogInfo("No SDL GPU device: {0}", SDL_GetError());
			return nullptr;
		}
		if (!SDL_ClaimWindowForGPUDevice(device, window))
		{
			LogInfo("The GPU device cannot use the window: {0}", SDL_GetError());
			SDL_DestroyGPUDevice(device);
			return nullptr;
		}
#ifndef NDEBUG
		const bool logCounts = true;
#else
		const bool logCounts = debug;
#endif
		auto renderer = new SDLGPURenderer(device, window, logCounts);
		if (!renderer->initialise())
		{
			delete renderer;
			return nullptr;
		}
		return renderer;
	}
};

} // anonymous namespace

RendererFactory *getSDLGPURendererFactory() { return new SDLGPURendererFactory(); }

} // namespace OpenApoc
