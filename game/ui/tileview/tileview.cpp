#include "game/ui/tileview/tileview.h"
#include "framework/configfile.h"
#include "framework/event.h"
#include "framework/framework.h"
#include "framework/image.h"
#include "framework/keycodes.h"
#include "framework/renderer.h"
#include "framework/sound.h"
#include "game/state/battle/battle.h"
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_timer.h>
#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace OpenApoc
{

TileView::TileView(TileMap &map, Vec3<int> isoTileSize, Vec2<int> stratTileSize,
                   TileViewMode initialMode)
    : Stage(), map(map), isoTileSize(isoTileSize), stratTileSize(stratTileSize),
      viewMode(initialMode), dpySize(fw().displayGetWidth(), fw().displayGetHeight()),
      strategyViewBoxColour(212, 176, 172, 255), strategyViewBoxThickness(2.0f),
      selectedTilePosition(0, 0, 0), maxZDraw(map.size.z), centerPos(0, 0, 0),
      isoScrollSpeed(0.5, 0.5), stratScrollSpeed(2.0f, 2.0f)
{
	LogInfo("dpySize: {0}", dpySize);
}

TileView::~TileView() = default;

void TileView::begin() { autoScroll = config().getBool("Options.Misc.AutoScroll"); }

void TileView::pause()
{
	scrollUpKB = false;
	scrollDownKB = false;
	scrollLeftKB = false;
	scrollRightKB = false;
}

void TileView::resume() { autoScroll = config().getBool("Options.Misc.AutoScroll"); }

void TileView::finish() {}

void TileView::eventOccurred(Event *e)
{
	if (e->type() == EVENT_KEY_DOWN)
	{
		switch (e->keyboard().KeyCode)
		{
			case SDLK_F1:
				// The original has no debug hotkeys (doc/openapoc-extras.md, DebugHotkeys)
				if (!config().getBool("OpenApoc.NewFeature.DebugHotkeys"))
				{
					break;
				}
				debugHotkeyMode = !debugHotkeyMode;
				LogWarning("DEBUG MODE {0}", debugHotkeyMode);
				break;
			case SDLK_EQUALS:
			case SDLK_PLUS:
			case SDLK_KP_PLUS:
				if (zoomable)
				{
					zoomBy(1);
				}
				break;
			case SDLK_MINUS:
			case SDLK_KP_MINUS:
				if (zoomable)
				{
					zoomBy(-1);
				}
				break;
			case SDLK_UP:
				scrollUpKB = true;
				break;
			case SDLK_DOWN:
				scrollDownKB = true;
				break;
			case SDLK_LEFT:
				scrollLeftKB = true;
				break;
			case SDLK_RIGHT:
				scrollRightKB = true;
				break;
			case SDLK_S:
				if (debugHotkeyMode)
				{
					if (selectedTilePosition.y < (map.size.y - 1))
						this->setSelectedTilePosition({selectedTilePosition.x,
						                               selectedTilePosition.y + 1,
						                               selectedTilePosition.z});
				}
				else
				{
					scrollDownKB = true;
				}
				break;
			case SDLK_W:
				if (debugHotkeyMode)
				{
					if (selectedTilePosition.y > 0)
						this->setSelectedTilePosition({selectedTilePosition.x,
						                               selectedTilePosition.y - 1,
						                               selectedTilePosition.z});
				}
				else
				{
					scrollUpKB = true;
				}
				break;
			case SDLK_A:
				if (debugHotkeyMode)
				{
					if (selectedTilePosition.x > 0)
						this->setSelectedTilePosition({selectedTilePosition.x - 1,
						                               selectedTilePosition.y,
						                               selectedTilePosition.z});
				}
				else
				{
					scrollLeftKB = true;
				}
				break;
			case SDLK_D:
				if (debugHotkeyMode)
				{
					if (selectedTilePosition.x < (map.size.x - 1))
						this->setSelectedTilePosition({selectedTilePosition.x + 1,
						                               selectedTilePosition.y,
						                               selectedTilePosition.z});
				}
				else
				{
					scrollRightKB = true;
				}
				break;
			case SDLK_R:
				if (debugHotkeyMode)
				{
					if (selectedTilePosition.z < (map.size.z - 1))
						this->setSelectedTilePosition({selectedTilePosition.x,
						                               selectedTilePosition.y,
						                               selectedTilePosition.z + 1});
				}
				break;
			case SDLK_F:
				if (debugHotkeyMode)
				{
					if (selectedTilePosition.z > 0)
						this->setSelectedTilePosition({selectedTilePosition.x,
						                               selectedTilePosition.y,
						                               selectedTilePosition.z - 1});
				}
				break;
		}
	}
	else if (e->type() == EVENT_KEY_UP)
	{
		switch (e->keyboard().KeyCode)
		{
			case SDLK_UP:
				scrollUpKB = false;
				break;
			case SDLK_DOWN:
				scrollDownKB = false;
				break;
			case SDLK_LEFT:
				scrollLeftKB = false;
				break;
			case SDLK_RIGHT:
				scrollRightKB = false;
				break;
			case SDLK_W:
				scrollUpKB = false;
				break;
			case SDLK_S:
				scrollDownKB = false;
				break;
			case SDLK_A:
				scrollLeftKB = false;
				break;
			case SDLK_D:
				scrollRightKB = false;
				break;
		}
	}
	else if (e->type() == EVENT_WINDOW_DEACTIVATE)
	{
		// The mouse left the window, or the window lost focus: no key or edge scrolls on
		scrollUpKB = false;
		scrollDownKB = false;
		scrollLeftKB = false;
		scrollRightKB = false;
		scrollUpM = false;
		scrollDownM = false;
		scrollLeftM = false;
		scrollRightM = false;
	}
	else if (e->type() == EVENT_MOUSE_SCROLL && isMapSwipe(e))
	{
		// The system's scroll direction setting is already in the values
		constexpr float PIXELS_PER_WHEEL_STEP = 16.0f;
		moveViewByScreenDelta({e->mouse().WheelPreciseHorizontal * PIXELS_PER_WHEEL_STEP,
		                       -e->mouse().WheelPreciseVertical * PIXELS_PER_WHEEL_STEP});
	}
	else if (e->type() == EVENT_MOUSE_SCROLL && zoomable && e->mouse().WheelVertical != 0)
	{
		// One step at most every 150 ms, so a trackpad swipe zooms a step, not to the end
		const uint64_t now = SDL_GetTicks();
		if ((!wheelChangesLevel() || (SDL_GetModState() & SDL_KMOD_CTRL)) &&
		    now - lastWheelZoom >= 150)
		{
			lastWheelZoom = now;
			zoomBy(e->mouse().WheelVertical > 0 ? 1 : -1, Vec2<int>{e->mouse().X, e->mouse().Y});
		}
	}
	else if (e->type() == EVENT_FINGER_MOVE)
	{
		// FIXME: Review this code for sanity
		if (e->finger().IsPrimary)
		{
			Vec3<float> deltaPos(e->finger().DeltaX, e->finger().DeltaY, 0);
			if (this->viewMode == TileViewMode::Isometric)
			{
				deltaPos.x /= isoTileSize.x;
				deltaPos.y /= isoTileSize.y;
				Vec3<float> isoDelta(deltaPos.x + deltaPos.y, deltaPos.y - deltaPos.x, 0);
				deltaPos = isoDelta;
			}
			else
			{
				deltaPos.x /= stratTileSize.x;
				deltaPos.y /= stratTileSize.y;
			}
			Vec3<float> newPos = this->centerPos - deltaPos;
			this->setScreenCenterTile(newPos);
		}
	}
	else if (e->type() == EVENT_MOUSE_MOVE)
	{
		// The display's edges, whatever the zoom
		const auto displaySize = fw().displayGetSize();
		scrollLeftM = autoScroll && e->mouse().X < MOUSE_SCROLL_MARGIN;
		scrollRightM = autoScroll && e->mouse().X >= displaySize.x - MOUSE_SCROLL_MARGIN;
		scrollUpM = autoScroll && e->mouse().Y < MOUSE_SCROLL_MARGIN;
		scrollDownM = autoScroll && e->mouse().Y >= displaySize.y - MOUSE_SCROLL_MARGIN;
	}
}

bool TileView::isMapSwipe(Event *e) const
{
	return e->mouse().WheelSmooth && !(SDL_GetModState() & SDL_KMOD_CTRL) &&
	       config().getBool("OpenApoc.NewFeature.TrackpadScroll");
}

void TileView::moveViewByScreenDelta(Vec2<float> screenDelta)
{
	Vec2<float> delta = screenDelta / zoom;
	if (this->viewMode == TileViewMode::Isometric)
	{
		delta.x /= isoTileSize.x;
		delta.y /= isoTileSize.y;
		delta = {delta.x + delta.y, delta.y - delta.x};
	}
	else
	{
		delta.x /= stratTileSize.x;
		delta.y /= stratTileSize.y;
	}
	this->setScreenCenterTile(this->centerPos + Vec3<float>{delta.x, delta.y, 0.0f});
}

bool TileView::isTransition() { return false; }

void TileView::setViewMode(TileViewMode newMode) { this->viewMode = newMode; }

TileViewMode TileView::getViewMode() const { return this->viewMode; }

Vec3<float> TileView::getDrawnCenter() const
{
	if (!scrolling)
	{
		return this->centerPos;
	}
	return this->scrollStart + (this->centerPos - this->scrollStart) * fw().frameAlpha();
}

Vec2<int> TileView::getScreenOffset() const
{
	// Floor, so whatever sits at the centre position is always drawn on the same pixel; after
	// interpolating, so the map still lands on whole pixels
	Vec2<float> screenOffset = glm::floor(this->tileToScreenCoords(this->getDrawnCenter()));

	return Vec2<int>{dpySize.x / 2 - screenOffset.x, dpySize.y / 2 - screenOffset.y};
}

void TileView::setScreenCenterTile(Vec3<float> center)
{
	fw().soundBackend->setListenerPosition({center.x, center.y, map.size.z / 2});
	Vec3<float> clampedCenter;
	if (center.x < 0.0f)
		clampedCenter.x = 0.0f;
	else if (center.x > map.size.x)
		clampedCenter.x = map.size.x;
	else
		clampedCenter.x = center.x;
	if (center.y < 0.0f)
		clampedCenter.y = 0.0f;
	else if (center.y > map.size.y)
		clampedCenter.y = map.size.y;
	else
		clampedCenter.y = center.y;
	if (center.z < 0.0f)
		clampedCenter.z = 0.0f;
	else if (center.z > map.size.z)
		clampedCenter.z = map.size.z;
	else
		clampedCenter.z = center.z;

	this->centerPos = clampedCenter;
	// A jump (a message's location, the minimap, a level change) is drawn at once
	this->scrolling = false;
}

void TileView::setScreenCenterTile(Vec2<float> center)
{
	this->setScreenCenterTile(Vec3<float>{center.x, center.y, 1});
}

Vec3<int> TileView::getSelectedTilePosition() { return selectedTilePosition; }

void TileView::setSelectedTilePosition(Vec3<int> newPosition)
{
	selectedTilePosition = newPosition;
	if (selectedTilePosition.x < 0)
		selectedTilePosition.x = 0;
	if (selectedTilePosition.y < 0)
		selectedTilePosition.y = 0;
	if (selectedTilePosition.z < 0)
		selectedTilePosition.z = 0;
	if (selectedTilePosition.x >= map.size.x)
		selectedTilePosition.x = map.size.x - 1;
	if (selectedTilePosition.y >= map.size.y)
		selectedTilePosition.y = map.size.y - 1;
	if (selectedTilePosition.z >= map.size.z)
		selectedTilePosition.z = map.size.z - 1;
}

void TileView::applyScrolling()
{
	Vec3<float> newPos = this->centerPos;
	if (this->viewMode == TileViewMode::Isometric)
	{
		if (scrollLeftKB || scrollLeftM)
		{
			newPos.x -= isoScrollSpeed.x;
			newPos.y += isoScrollSpeed.y;
		}
		if (scrollRightKB || scrollRightM)
		{
			newPos.x += isoScrollSpeed.x;
			newPos.y -= isoScrollSpeed.y;
		}
		if (scrollUpKB || scrollUpM)
		{
			newPos.y -= isoScrollSpeed.y;
			newPos.x -= isoScrollSpeed.x;
		}
		if (scrollDownKB || scrollDownM)
		{
			newPos.y += isoScrollSpeed.y;
			newPos.x += isoScrollSpeed.x;
		}
	}
	else if (this->viewMode == TileViewMode::Strategy)
	{
		if (scrollLeftKB || scrollLeftM)
			newPos.x -= stratScrollSpeed.x;
		if (scrollRightKB || scrollRightM)
			newPos.x += stratScrollSpeed.x;
		if (scrollUpKB || scrollUpM)
			newPos.y -= stratScrollSpeed.y;
		if (scrollDownKB || scrollDownM)
			newPos.y += stratScrollSpeed.y;
	}
	else
	{
		LogError("Unknown view mode");
	}

	const Vec3<float> start = this->centerPos;
	this->setScreenCenterTile(newPos);
	this->scrollStart = start;
	this->scrolling = this->centerPos != start;
}

void TileView::followCenterTile(Vec3<float> center)
{
	// Moves longer than this in one update (a craft leaving a building elsewhere, the top speed)
	// are jumps, drawn at once
	constexpr float MAX_SLIDE_TILES = 8.0f;
	// Scrolling runs before following in an update, so a scroll step this update keeps its start
	const Vec3<float> start = this->scrolling ? this->scrollStart : this->centerPos;
	this->setScreenCenterTile(center);
	if (glm::length(this->centerPos - start) <= MAX_SLIDE_TILES)
	{
		this->scrollStart = start;
		this->scrolling = this->centerPos != start;
	}
}

void TileView::renderStrategyOverlay(Renderer &r)
{
	if (this->viewMode == TileViewMode::Strategy)
	{
		const Vec3<float> center = this->getDrawnCenter();
		Vec2<float> centerIsoScreenPos =
		    this->tileToScreenCoords(Vec3<float>{center.x, center.y, 0}, TileViewMode::Isometric);

		/* Draw the rectangle of where the isometric view would be */
		Vec2<float> topLeftIsoScreenPos = centerIsoScreenPos;
		topLeftIsoScreenPos.x -= dpySize.x / 2;
		topLeftIsoScreenPos.y -= dpySize.y / 2;

		Vec2<float> topRightIsoScreenPos = centerIsoScreenPos;
		topRightIsoScreenPos.x += dpySize.x / 2;
		topRightIsoScreenPos.y -= dpySize.y / 2;

		Vec2<float> bottomLeftIsoScreenPos = centerIsoScreenPos;
		bottomLeftIsoScreenPos.x -= dpySize.x / 2;
		bottomLeftIsoScreenPos.y += dpySize.y / 2;

		Vec2<float> bottomRightIsoScreenPos = centerIsoScreenPos;
		bottomRightIsoScreenPos.x += dpySize.x / 2;
		bottomRightIsoScreenPos.y += dpySize.y / 2;

		Vec3<float> topLeftIsoTilePos =
		    this->screenToTileCoords(topLeftIsoScreenPos, 0.0f, TileViewMode::Isometric);
		Vec3<float> topRightIsoTilePos =
		    this->screenToTileCoords(topRightIsoScreenPos, 0.0f, TileViewMode::Isometric);
		Vec3<float> bottomLeftIsoTilePos =
		    this->screenToTileCoords(bottomLeftIsoScreenPos, 0.0f, TileViewMode::Isometric);
		Vec3<float> bottomRightIsoTilePos =
		    this->screenToTileCoords(bottomRightIsoScreenPos, 0.0f, TileViewMode::Isometric);

		Vec2<float> topLeftRectPos = this->tileToOffsetScreenCoords(topLeftIsoTilePos);
		Vec2<float> topRightRectPos = this->tileToOffsetScreenCoords(topRightIsoTilePos);
		Vec2<float> bottomLeftRectPos = this->tileToOffsetScreenCoords(bottomLeftIsoTilePos);
		Vec2<float> bottomRightRectPos = this->tileToOffsetScreenCoords(bottomRightIsoTilePos);

		r.drawLine(topLeftRectPos, topRightRectPos, this->strategyViewBoxColour,
		           this->strategyViewBoxThickness);
		r.drawLine(topRightRectPos, bottomRightRectPos, this->strategyViewBoxColour,
		           this->strategyViewBoxThickness);

		r.drawLine(bottomRightRectPos, bottomLeftRectPos, this->strategyViewBoxColour,
		           this->strategyViewBoxThickness);
		r.drawLine(bottomLeftRectPos, topLeftRectPos, this->strategyViewBoxColour,
		           this->strategyViewBoxThickness);
	}
}

void TileView::update()
{
	updateViewSize();
	applyScrolling();
}

// The zoom steps: whole numbers draw the map's pixels evenly
static constexpr std::array<float, 6> ZOOM_LEVELS = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f};

void TileView::updateViewSize()
{
	const auto displaySize = fw().displayGetSize();
	dpySize = {(int)std::ceil(displaySize.x / zoom), (int)std::ceil(displaySize.y / zoom)};
}

void TileView::zoomBy(int steps, std::optional<Vec2<int>> anchor)
{
	// The map's point under the anchor, at the camera's height
	auto pointAt = [this](Vec2<int> displayPoint)
	{
		return screenToTileCoords(viewPosition(displayPoint.x, displayPoint.y) -
		                              Vec2<float>{getScreenOffset()},
		                          centerPos.z);
	};
	const auto before = anchor ? pointAt(*anchor) : Vec3<float>{};
	int level = 0;
	while (level + 1 < (int)ZOOM_LEVELS.size() && ZOOM_LEVELS[level] < zoom)
	{
		level++;
	}
	level = std::clamp(level + steps, 0, (int)ZOOM_LEVELS.size() - 1);
	zoom = ZOOM_LEVELS[level];
	if (zoomMemory)
	{
		*zoomMemory = zoom;
	}
	updateViewSize();
	if (anchor)
	{
		const auto moved = before - pointAt(*anchor);
		setScreenCenterTile(Vec3<float>{centerPos.x + moved.x, centerPos.y + moved.y, centerPos.z});
	}
}

void TileView::renderZoomed(std::function<void()> drawMap)
{
	updateViewSize();
	if (zoom == 1.0f)
	{
		zoomSurface.reset();
		drawMap();
		return;
	}
	const Vec2<unsigned int> size = {(unsigned int)dpySize.x, (unsigned int)dpySize.y};
	if (!zoomSurface || zoomSurface->size != size)
	{
		zoomSurface = mksp<Surface>(size);
	}
	{
		RendererSurfaceBinding b(*fw().renderer, zoomSurface);
		fw().renderer->clear();
		drawMap();
	}
	fw().renderer->drawScaled(zoomSurface, {0, 0}, Vec2<float>{dpySize} * zoom,
	                          zoom == std::floor(zoom) ? Renderer::Scaler::Nearest
	                                                   : Renderer::Scaler::Linear);
}

Vec2<float> TileView::viewPosition(int x, int y) const { return Vec2<float>{x, y} / zoom; }
}; // namespace OpenApoc
