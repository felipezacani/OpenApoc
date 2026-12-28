#pragma once

#include "framework/logger.h"
#include "framework/stage.h"
#include "game/state/tilemap/tilemap.h"
#include "library/colour.h"
#include "library/sp.h"
#include "library/vec.h"
#include <functional>
#include <optional>

#define STRAT_TILE_X 8
#define STRAT_TILE_Y 8

namespace OpenApoc
{

class TileMap;
class Image;
class Palette;
class Surface;

class TileView : public Stage, public TileTransform
{
  protected:
	// Formula: FPS / DESIRED_ANIMATIONS_PER_SECOND

	static const int SELECTION_FRAME_ANIMATION_DELAY = 60 / 5;
	static const int PORTAL_FRAME_ANIMATION_DELAY = 60 / 15;
	// How many pixels from edge trigger scroll
	static const int MOUSE_SCROLL_MARGIN = 1;

  protected:
	TileMap &map;
	Vec3<int> isoTileSize;
	Vec2<int> stratTileSize;
	TileViewMode viewMode;

	bool scrollUpKB = false;
	bool scrollDownKB = false;
	bool scrollLeftKB = false;
	bool scrollRightKB = false;

	bool scrollUpM = false;
	bool scrollDownM = false;
	bool scrollLeftM = false;
	bool scrollRightM = false;

	bool autoScroll = false;

	// The map's view, in its own pixels: the display's size divided by the zoom
	Vec2<int> dpySize;

	// An OpenApoc extra (doc/openapoc-extras.md): the city and battle maps can be drawn bigger
	// or smaller than the original's pixels; the screens over them stay as they are
	bool zoomable = false;
	float zoom = 1.0f;
	// Where the view keeps its zoom for the next view of its kind in this session, if anywhere
	float *zoomMemory = nullptr;
	// When the wheel last zoomed (SDL ticks): a trackpad swipe sends many scroll steps at once
	uint64_t lastWheelZoom = 0;
	sp<Surface> zoomSurface;
	// Follows the display's size and the zoom
	void updateViewSize();
	// Steps the zoom in (positive) or out (negative), keeping the map's point under anchor (a
	// point on the display) in place; without one, the point at the centre
	void zoomBy(int steps, std::optional<Vec2<int>> anchor = std::nullopt);
	// Draws the map through drawMap at the zoom, filling the display
	void renderZoomed(std::function<void()> drawMap);
	// A point on the display as a point of the map's view
	Vec2<float> viewPosition(int x, int y) const;
	// Whether the mouse wheel changes the level instead, Ctrl then zooming
	virtual bool wheelChangesLevel() const { return false; }
	// Whether this scroll event is a trackpad swipe that moves the map (Ctrl held: it zooms)
	bool isMapSwipe(Event *e) const;
	// Moves the view by a distance in the display's pixels
	void moveViewByScreenDelta(Vec2<float> screenDelta);

	Colour strategyViewBoxColour;
	float strategyViewBoxThickness;

	Vec3<int> selectedTilePosition;

	bool debugHotkeyMode = false;

	// Where the last scroll step started, and whether the camera is between it and centerPos:
	// with Framework.FrameInterpolation the camera is drawn between the two
	// (doc/frame-interpolation-plan.md 3). Any other move snaps.
	Vec3<float> scrollStart;
	bool scrolling = false;

  public:
	int maxZDraw;
	Vec3<float> centerPos;
	Vec2<float> isoScrollSpeed;
	Vec2<float> stratScrollSpeed;

	sp<Palette> pal;
	bool debugVisible = false;

	TileView(TileMap &map, Vec3<int> isoTileSize, Vec2<int> stratTileSize,
	         TileViewMode initialMode);
	~TileView() override;

	// The camera as drawn: between the last scroll step's start and centerPos, by the frame's
	// alpha; centerPos itself without Framework.FrameInterpolation
	Vec3<float> getDrawnCenter() const;
	Vec2<int> getScreenOffset() const;
	TileMap &getMap() { return map; }
	virtual void setScreenCenterTile(Vec2<float> center);
	virtual void setScreenCenterTile(Vec3<float> center);
	virtual void setScreenCenterTile(Vec2<int> center)
	{
		this->setScreenCenterTile(Vec2<float>{center.x, center.y});
	}
	virtual void setScreenCenterTile(Vec3<int> center)
	{

		this->setScreenCenterTile(Vec3<float>{center.x, center.y, center.z});
	}

	Vec3<int> getSelectedTilePosition();
	virtual void setSelectedTilePosition(Vec3<int> newPosition);

	template <typename T> Vec2<T> tileToScreenCoords(Vec3<T> c, TileViewMode v) const
	{
		switch (v)
		{
			case TileViewMode::Isometric:
			{
				T x = (c.x * isoTileSize.x / 2) - (c.y * isoTileSize.x / 2);
				T y = (c.x * isoTileSize.y / 2) + (c.y * isoTileSize.y / 2) - (c.z * isoTileSize.z);
				return Vec2<T>{x, y};
			}
			case TileViewMode::Strategy:
			{
				return Vec2<T>{c.x * stratTileSize.x, c.y * stratTileSize.y};
			}
		}
		LogError("Invalid view mode");
		return {0, 0};
	}
	template <typename T> Vec2<T> tileToScreenCoords(Vec3<T> c) const
	{
		return this->tileToScreenCoords(c, this->viewMode);
	}

	Vec2<float> tileToScreenCoords(Vec3<float> coords) const override
	{
		return this->tileToScreenCoords(coords, this->viewMode);
	}

	template <typename T> Vec2<T> tileToOffsetScreenCoords(Vec3<T> c, TileViewMode v) const
	{
		return this->tileToScreenCoords(c, v) + Vec2<T>{this->getScreenOffset()};
	}
	template <typename T> Vec2<T> tileToOffsetScreenCoords(Vec3<T> c) const
	{
		return this->tileToScreenCoords(c, this->viewMode) + Vec2<T>{this->getScreenOffset()};
	}

	template <typename T> Vec3<T> screenToTileCoords(Vec2<T> screenPos, T z, TileViewMode v) const
	{
		switch (v)
		{
			case TileViewMode::Isometric:
			{
				screenPos.y += (z * isoTileSize.z);
				T y =
				    ((screenPos.y / (isoTileSize.y / 2)) - (screenPos.x / (isoTileSize.x / 2))) / 2;
				T x =
				    ((screenPos.y / (isoTileSize.y / 2)) + (screenPos.x / (isoTileSize.x / 2))) / 2;
				return Vec3<T>{x, y, z};
			}
			case TileViewMode::Strategy:
			{
				return Vec3<T>{screenPos.x / stratTileSize.x, screenPos.y / stratTileSize.y, z};
			}
		}
		LogError("Invalid view mode");
		return {0, 0, z};
	}
	template <typename T> Vec3<T> screenToTileCoords(Vec2<T> screenPos, T z) const
	{
		return this->screenToTileCoords(screenPos, z, this->viewMode);
	}

	Vec3<float> screenToTileCoords(Vec2<float> screenPos, float z) const override
	{
		return this->screenToTileCoords(screenPos, z, this->viewMode);
	}

	template <typename T>
	Vec3<T> offsetScreenToTileCoords(Vec2<T> screenPos, T z, TileViewMode v) const
	{
		return this->screenToTileCoords(screenPos - Vec2<T>{this->getScreenOffset()}, z, v);
	}
	template <typename T> Vec3<T> offsetScreenToTileCoords(Vec2<T> screenPos, T z) const
	{
		return this->screenToTileCoords(screenPos - Vec2<T>{this->getScreenOffset()}, z,
		                                this->viewMode);
	}

	// Stage control
	void begin() override;
	void pause() override;
	void resume() override;
	void finish() override;
	void update() override;
	void eventOccurred(Event *e) override;
	bool isTransition() override;

	virtual void setViewMode(TileViewMode newMode);
	virtual TileViewMode getViewMode() const;

	void applyScrolling();
	// Moves the camera with what it follows, drawn sliding like a scroll unless the move is a jump
	void followCenterTile(Vec3<float> center);
	void renderStrategyOverlay(Renderer &r);
};
}; // namespace OpenApoc
