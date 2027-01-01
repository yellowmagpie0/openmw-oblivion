#include "mapwindow.hpp"
#include "presentationrules.hpp"
#include "questbearing.hpp"
#include "localmapview.hpp"
#include "worldmapprojection.hpp"

#include <components/misc/resourcehelpers.hpp>
#include <components/resource/imagemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/vfs/manager.hpp>

#include <osg/Texture2D>

#include <MyGUI_Button.h>
#include <MyGUI_FactoryManager.h>
#include <MyGUI_Gui.h>
#include <MyGUI_ImageBox.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_LanguageManager.h>
#include <MyGUI_RenderManager.h>
#include <MyGUI_RotatingSkin.h>
#include <MyGUI_ScrollView.h>
#include <MyGUI_TextBox.h>
#include <MyGUI_TextIterator.h>
#include <MyGUI_Window.h>

#include <components/esm3/esmwriter.hpp>
#include <components/esm3/globalmap.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadwrld.hpp>
#include <components/debug/debuglog.hpp>
#include <components/myguiplatform/myguitexture.hpp>
#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/statemanager.hpp"
#include "../mwbase/world.hpp"


#include "../mwworld/travelrules.hpp"
#include "../mwworld/cellstore.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/player.hpp"
#include "../mwworld/worldmodel.hpp"
#include "../mwworld/worldspaceutils.hpp"

#include "../mwrender/globalmap.hpp"
#include "../mwrender/localmap.hpp"

#include "confirmationdialog.hpp"

#include <numeric>

namespace
{

    constexpr float speed = 1.08f; // the zoom speed, it should be greater than 1

    MyGUI::IntPoint arrowCenter(const MyGUI::ImageBox& arrow)
    {
        return { arrow.getWidth() / 2, arrow.getHeight() / 2 };
    }

    void sizeDoorIcon(MyGUI::Widget& marker, float scale)
    {
        const int size = std::max(1, static_cast<int>(std::round(32 * scale)));
        marker.setSize(size, size);
    }

    float localTileWidth(const MWWorld::Cell* cell)
    {
        const int worldSize = cell && cell->isExterior()
            ? ESM::getCellSize(cell->getWorldSpace()) : Constants::CellSizeInUnits;
        return MWGui::LocalMapView::tileWidth(Settings::map().mLocalMapWidgetSize, worldSize);
    }

    enum LocalMapWidgetDepth
    {
        Local_MarkerAboveFogLayer = 0,
        Local_CompassLayer = 1,
        Local_FogLayer = 2,
        Local_MarkerLayer = 3,
        Local_MapLayer = 4
    };

    enum GlobalMapWidgetDepth
    {
        Global_CompassLayer = 0,
        Global_MarkerLayer = 1,
        Global_ExploreOverlayLayer = 2,
        Global_MapLayer = 3
    };
}

namespace MWGui
{
    /// @brief A widget that changes its color when hovered.
    class MarkerWidget final : public MyGUI::Widget
    {
        MYGUI_RTTI_DERIVED(MarkerWidget)

    public:
        void setNormalColour(const MyGUI::Colour& colour)
        {
            mNormalColour = colour;
            setColour(colour);
        }

        void setHoverColour(const MyGUI::Colour& colour) { mHoverColour = colour; }

    private:
        MyGUI::Colour mNormalColour;
        MyGUI::Colour mHoverColour;

        void onMouseLostFocus(MyGUI::Widget* /*newWidget*/) override { setColour(mNormalColour); }

        void onMouseSetFocus(MyGUI::Widget* /*oldWidget*/) override { setColour(mHoverColour); }
    };

    MyGUI::IntRect createRect(const MyGUI::IntPoint& center, int radius)
    {
        return { center.left - radius, center.top - radius, center.left + radius, center.top + radius };
    }

    int getLocalViewingDistance()
    {
        if (!Settings::map().mAllowZooming)
            return Constants::CellGridRadius;
        if (!Settings::terrain().mDistantTerrain)
            return Constants::CellGridRadius;
        const int viewingDistanceInCells
            = static_cast<int>(Settings::camera().mViewingDistance / Constants::CellSizeInUnits);
        return std::clamp(
            viewingDistanceInCells, Constants::CellGridRadius, Settings::map().mMaxLocalViewingDistance.get());
    }

    ESM::RefId getCellIdInWorldSpace(const MWWorld::Cell& cell, int x, int y)
    {
        if (cell.isExterior())
            return ESM::Cell::generateIdForCell(true, {}, x, y);
        return cell.getId();
    }

    void setCanvasSize(MyGUI::ScrollView* scrollView, const MyGUI::IntRect& grid, double widgetSize)
    {
        scrollView->setCanvasSize(LocalMapView::pixel(double(widgetSize) * (std::int64_t(grid.right) - grid.left + 1)),
            LocalMapView::pixel(double(widgetSize) * (std::int64_t(grid.bottom) - grid.top + 1)));
    }

    static bool isWaypoint(const ESM::CustomMarker& marker)
    {
        return marker.mCell.is<ESM::FormId>() && marker.mNote.empty();
    }

    const ESM::CustomMarker* CustomMarkerCollection::waypoint() const
    {
        const auto it = std::ranges::find_if(mMarkers, [](const auto& entry) {
            const auto& marker = entry.second;
            return isWaypoint(marker) && std::isfinite(marker.mWorldX) && std::isfinite(marker.mWorldY);
        });
        return it != mMarkers.end() ? &it->second : nullptr;
    }

    const ESM::CustomMarker* CustomMarkerCollection::waypointIn(ESM::RefId space) const
    {
        const auto* pin = waypoint();
        if (!pin || pin->mCell == space)
            return pin;
        // Child worldspaces can share the parent atlas. Interior cell IDs
        // have no WRLD record and therefore match only their own pins.
        const auto& worlds = MWBase::Environment::get().getESMStore()->get<ESM4::World>();
        const auto atlas = [&](ESM::RefId id) {
            return MWWorld::resolveWorldspaceInheritance(worlds, id, ESM4::World::UseFlag_Map);
        };
        return atlas(pin->mCell) == atlas(space) ? pin : nullptr;
    }

    void CustomMarkerCollection::setWaypoint(const std::optional<ESM::CustomMarker>& marker)
    {
        if (marker && (!isWaypoint(*marker) || !std::isfinite(marker->mWorldX) || !std::isfinite(marker->mWorldY)))
            return;
        std::erase_if(mMarkers, [](const auto& entry) { return isWaypoint(entry.second); });
        if (marker)
            addMarker(*marker, false);
        eventMarkersChanged();
    }

    void CustomMarkerCollection::addMarker(const ESM::CustomMarker& marker, bool triggerEvent)
    {
        mMarkers.insert(std::make_pair(marker.mCell, marker));
        if (triggerEvent)
            eventMarkersChanged();
    }

    void CustomMarkerCollection::deleteMarker(const ESM::CustomMarker& marker)
    {
        std::pair<ContainerType::iterator, ContainerType::iterator> range = mMarkers.equal_range(marker.mCell);

        for (ContainerType::iterator it = range.first; it != range.second; ++it)
        {
            if (it->second == marker)
            {
                mMarkers.erase(it);
                eventMarkersChanged();
                return;
            }
        }
        throw std::runtime_error("can't find marker to delete");
    }

    void CustomMarkerCollection::updateMarker(const ESM::CustomMarker& marker, const std::string& newNote)
    {
        std::pair<ContainerType::iterator, ContainerType::iterator> range = mMarkers.equal_range(marker.mCell);

        for (ContainerType::iterator it = range.first; it != range.second; ++it)
        {
            if (it->second == marker)
            {
                it->second.mNote = newNote;
                eventMarkersChanged();
                return;
            }
        }
        throw std::runtime_error("can't find marker to update");
    }

    void CustomMarkerCollection::clear()
    {
        mMarkers.clear();
        eventMarkersChanged();
    }

    CustomMarkerCollection::ContainerType::const_iterator CustomMarkerCollection::begin() const
    {
        return mMarkers.begin();
    }

    CustomMarkerCollection::ContainerType::const_iterator CustomMarkerCollection::end() const
    {
        return mMarkers.end();
    }

    CustomMarkerCollection::RangeType CustomMarkerCollection::getMarkers(const ESM::RefId& cellId) const
    {
        return mMarkers.equal_range(cellId);
    }

    size_t CustomMarkerCollection::size() const
    {
        return mMarkers.size();
    }

    // ------------------------------------------------------

    LocalMapBase::LocalMapBase(
        CustomMarkerCollection& markers, MWRender::LocalMap* localMapRender, bool fogOfWarEnabled)
        : mLocalMapRender(localMapRender)
        , mFogOfWarEnabled(fogOfWarEnabled)
        , mCustomMarkers(markers)
    {
        mCustomMarkers.eventMarkersChanged += MyGUI::newDelegate(this, &LocalMapBase::updateCustomMarkers);
    }

    LocalMapBase::~LocalMapBase()
    {
        mCustomMarkers.eventMarkersChanged -= MyGUI::newDelegate(this, &LocalMapBase::updateCustomMarkers);
    }

    MWGui::LocalMapBase::MapEntry& LocalMapBase::addMapEntry()
    {
        const int mapWidgetSize = LocalMapView::pixel(getWidgetSize());
        MyGUI::ImageBox* map = mLocalMap->createWidget<MyGUI::ImageBox>(
            "ImageBox", MyGUI::IntCoord(0, 0, mapWidgetSize, mapWidgetSize), MyGUI::Align::Top | MyGUI::Align::Left);
        map->setDepth(Local_MapLayer);

        MyGUI::ImageBox* fog = mLocalMap->createWidget<MyGUI::ImageBox>(
            "ImageBox", MyGUI::IntCoord(0, 0, mapWidgetSize, mapWidgetSize), MyGUI::Align::Top | MyGUI::Align::Left);
        fog->setDepth(Local_FogLayer);
        fog->setColour(MyGUI::Colour(0, 0, 0));

        map->setNeedMouseFocus(false);
        fog->setNeedMouseFocus(false);

        return mMaps.emplace_back(map, fog);
    }

    void LocalMapBase::init(MyGUI::ScrollView* widget, MyGUI::ImageBox* compass, int cellDistance)
    {
        mLocalMap = widget;
        mCompass = compass;
        mGrid = createRect({ 0, 0 }, cellDistance);

        const int mapWidgetSize = LocalMapView::pixel(getWidgetSize());
        setCanvasSize(mLocalMap, mGrid, mapWidgetSize);

        mCompass->setDepth(Local_CompassLayer);
        mCompass->setNeedMouseFocus(false);

        int numCells = (mGrid.width() + 1) * (mGrid.height() + 1);
        for (int i = 0; i < numCells; ++i)
            addMapEntry();
    }

    bool LocalMapBase::toggleFogOfWar()
    {
        mFogOfWarToggled = !mFogOfWarToggled;
        applyFogOfWar();
        return mFogOfWarToggled;
    }

    void LocalMapBase::setTileRenderer(TileRenderer renderer)
    {
        if (renderer)
            mLocalMapRender->enableExteriorDepth();
        mTileRenderer = std::move(renderer);
        rebuildMapEntries();
        mNeedDoorMarkersUpdate = true;
    }

    void LocalMapBase::applyFogOfWar()
    {
        if (mTileRenderer)
            rebuildMapEntries();
        else if (!mFogOfWarToggled || !mFogOfWarEnabled)
        {
            for (auto& entry : mMaps)
            {
                entry.mFogWidget->setImageTexture({});
                entry.mFogTexture.reset();
            }
        }

        redraw();
    }

    MyGUI::IntPoint LocalMapBase::getPosition(int cellX, int cellY, float nX, float nY) const
    {
        return LocalMapView::position(mGrid, cellX, cellY, nX, nY, getWidgetSize());
    }

    MyGUI::IntPoint LocalMapBase::getMarkerPosition(float worldX, float worldY, MarkerUserData& markerPos) const
    {
        osg::Vec2i cellIndex;
        // normalized cell coordinates
        float nX, nY;

        if (mActiveCell->isExterior())
        {
            const auto worldspace = mActiveCell->getWorldSpace();
            const int cellSize = ESM::getCellSize(worldspace);
            ESM::ExteriorCellLocation cellPos = ESM::positionToExteriorCellLocation(worldX, worldY, worldspace);
            cellIndex.x() = cellPos.mX;
            cellIndex.y() = cellPos.mY;

            nX = static_cast<float>((double(worldX) - double(cellSize) * cellIndex.x()) / cellSize);
            // Image space is -Y up, cells are Y up
            nY = 1 - static_cast<float>((double(worldY) - double(cellSize) * cellIndex.y()) / cellSize);
        }
        else
            mLocalMapRender->worldToInteriorMapPosition({ worldX, worldY }, nX, nY, cellIndex.x(), cellIndex.y());

        markerPos.cellX = cellIndex.x();
        markerPos.cellY = cellIndex.y();
        markerPos.nX = nX;
        markerPos.nY = nY;
        return getPosition(markerPos.cellX, markerPos.cellY, markerPos.nX, markerPos.nY);
    }

    MyGUI::IntCoord LocalMapBase::getMarkerCoordinates(
        float worldX, float worldY, MarkerUserData& markerPos, unsigned short markerSize) const
    {
        int halfMarkerSize = markerSize / 2;
        auto position = getMarkerPosition(worldX, worldY, markerPos);
        return MyGUI::IntCoord(position.left - halfMarkerSize, position.top - halfMarkerSize, markerSize, markerSize);
    }

    MarkerWidget* LocalMapBase::createDoorMarker(const std::string& name, float x, float y) const
    {
        MarkerUserData data(mLocalMapRender);
        data.caption = name;
        const auto* rules = presentationRules(*MWBase::Environment::get().getWorld());
        if (rules && rules->mDoorPin)
        {
            auto* marker = mLocalMap->createWidget<MarkerWidget>(
                "", getMarkerCoordinates(x, y, data, 18), MyGUI::Align::Default);
            marker->setDepth(Local_MarkerLayer);
            marker->setNormalColour(MyGUI::Colour::White);
            marker->setHoverColour(MyGUI::Colour::White);
            marker->setNeedMouseFocus(true);
            marker->setUserData(data);
            auto* icon = marker->createWidget<MyGUI::ImageBox>(
                "ImageBox", { 0, 0, marker->getWidth(), marker->getHeight() }, MyGUI::Align::Stretch);
            icon->setImageTexture(rules->mDoorPin);
            marker->setUserString("MapIcon", rules->mDoorPin);
            icon->setNeedMouseFocus(false);
            return marker;
        }
        MarkerWidget* markerWidget = mLocalMap->createWidget<MarkerWidget>(
            "MarkerButton", getMarkerCoordinates(x, y, data, 8), MyGUI::Align::Default);
        markerWidget->setNormalColour(
            MyGUI::Colour::parse(MyGUI::LanguageManager::getInstance().replaceTags("#{fontcolour=normal}")));
        markerWidget->setHoverColour(
            MyGUI::Colour::parse(MyGUI::LanguageManager::getInstance().replaceTags("#{fontcolour=normal_over}")));
        markerWidget->setDepth(Local_MarkerLayer);
        markerWidget->setNeedMouseFocus(true);
        // Used by tooltips to not show the tooltip if marker is hidden by fog of war
        markerWidget->setUserString("ToolTipType", "MapMarker");

        markerWidget->setUserData(data);
        return markerWidget;
    }

    void LocalMapBase::centerView()
    {
        MyGUI::IntPoint pos = mCompass->getPosition() + arrowCenter(*mCompass);
        MyGUI::IntSize viewsize = mLocalMap->getSize();
        MyGUI::IntPoint viewOffset((viewsize.width / 2) - pos.left, (viewsize.height / 2) - pos.top);
        mLocalMap->setViewOffset(viewOffset);
    }

    void LocalMapBase::updateMarkerCoordinates(MyGUI::Widget* widget, unsigned short markerSize) const
    {
        MarkerUserData& markerPos(*widget->getUserData<MarkerUserData>());
        auto position = getPosition(markerPos.cellX, markerPos.cellY, markerPos.nX, markerPos.nY);
        MyGUI::IntCoord coord(position.left - markerSize / 2, position.top - markerSize / 2, markerSize, markerSize);
        widget->setCoord(coord);
    }

    std::vector<MarkerWidget*>& LocalMapBase::currentDoorMarkersWidgets()
    {
        return mActiveCell->isExterior() ? mExteriorDoorMarkerWidgets : mInteriorDoorMarkerWidgets;
    }

    void LocalMapBase::updateCustomMarkers()
    {
        for (MyGUI::Widget* widget : mCustomMarkerWidgets)
            MyGUI::Gui::getInstance().destroyWidget(widget);
        mCustomMarkerWidgets.clear();
        if (!mActiveCell)
            return;
        auto updateMarkers = [this](CustomMarkerCollection::RangeType markers) {
            for (auto it = markers.first; it != markers.second; ++it)
            {
                const ESM::CustomMarker& marker = it->second;
                if (isWaypoint(marker))
                    continue;
                MarkerUserData markerPos(mLocalMapRender);
                MarkerWidget* markerWidget = mLocalMap->createWidget<MarkerWidget>("CustomMarkerButton",
                    getMarkerCoordinates(marker.mWorldX, marker.mWorldY, markerPos, 16), MyGUI::Align::Default);
                markerWidget->setDepth(Local_MarkerAboveFogLayer);
                markerWidget->setUserString("ToolTipType", "Layout");
                markerWidget->setUserString("ToolTipLayout", "TextToolTipOneLine");
                markerWidget->setUserString("Caption_TextOneLine", MyGUI::TextIterator::toTagsString(marker.mNote));
                markerWidget->setNormalColour(MyGUI::Colour(0.6f, 0.6f, 0.6f));
                markerWidget->setHoverColour(MyGUI::Colour(1.0f, 1.0f, 1.0f));
                markerWidget->setUserData(marker);
                markerWidget->setNeedMouseFocus(true);
                customMarkerCreated(markerWidget);
                mCustomMarkerWidgets.push_back(markerWidget);
            }
        };
        if (mActiveCell->isExterior())
        {
            for (int x = mGrid.left; x <= mGrid.right; ++x)
            {
                for (int y = mGrid.top; y <= mGrid.bottom; ++y)
                {
                    ESM::RefId cellRefId = getCellIdInWorldSpace(*mActiveCell, x, y);
                    updateMarkers(mCustomMarkers.getMarkers(cellRefId));
                }
            }
        }
        else
            updateMarkers(mCustomMarkers.getMarkers(mActiveCell->getId()));

        redraw();
    }

    void LocalMapBase::setActiveCell(const MWWorld::Cell& cell)
    {
        // Interior activation is queried every frame. A renderer reset or new
        // map geometry must refresh even when CellStore identity survives load.
        const auto revision = mLocalMapRender->getInteriorRevision();
        if (&cell == mActiveCell && (cell.isExterior() || revision == mActiveRendererRevision))
            return;
        mActiveRendererRevision = revision;

        // Remove all interior door markers
        mDoorMarkersToRecycle.insert(
            mDoorMarkersToRecycle.end(), mInteriorDoorMarkerWidgets.begin(), mInteriorDoorMarkerWidgets.end());
        for (MarkerWidget* widget : mInteriorDoorMarkerWidgets)
            widget->setVisible(false);
        mInteriorDoorMarkerWidgets.clear();

        const int x = cell.getGridX();
        const int y = cell.getGridY();

        const MyGUI::IntRect prevGrid = mGrid;
        const float previousWidth = localTileWidth(mActiveCell);

        mHavePlayerMapPosition = false;
        if (cell.isExterior())
        {
            mInteriorFullGrid.reset();
            std::optional<MyGUI::IntRect> previousActiveGrid;
            if (mActiveCell && mActiveCell->isExterior())
                previousActiveGrid
                    = createRect({ mActiveCell->getGridX(), mActiveCell->getGridY() }, Constants::CellGridRadius);
            mGrid = createRect({ x, y }, getLocalViewingDistance());
            const MyGUI::IntRect activeGrid = createRect({ x, y }, Constants::CellGridRadius);

            mExteriorDoorMarkerWidgets.clear();
            for (auto it = mExteriorDoorsByCell.begin(); it != mExteriorDoorsByCell.end();)
            {
                const auto& [coord, doors] = *it;
                const MyGUI::IntPoint pos(coord.first, coord.second);
                // Remove markers that fall outside the rendered map and ones that are new to the active grid.
                // Scripts can enable/disable doors, requiring us to update the markers. Morrowind.exe only updates
                // markers when a cell is added to the active grid.
                if (!mGrid.inside(pos)
                    || (previousActiveGrid && !previousActiveGrid->inside(pos) && activeGrid.inside(pos)))
                {
                    mDoorMarkersToRecycle.insert(mDoorMarkersToRecycle.end(), doors.begin(), doors.end());
                    for (MarkerWidget* widget : doors)
                        widget->setVisible(false);
                    it = mExteriorDoorsByCell.erase(it);
                }
                else
                {
                    mExteriorDoorMarkerWidgets.insert(mExteriorDoorMarkerWidgets.end(), doors.begin(), doors.end());
                    ++it;
                }
            }

            if (mActiveCell && mActiveCell->isExterior())
            {
                for (int cx = prevGrid.left; cx <= prevGrid.right; ++cx)
                {
                    for (int cy = prevGrid.top; cy <= prevGrid.bottom; ++cy)
                    {
                        if (!mGrid.inside({ cx, cy }))
                            mLocalMapRender->removeExteriorCell(cx, cy);
                    }
                }
            }
        }
        else
        {
            mInteriorFullGrid = mLocalMapRender->getInteriorGrid();
            mGrid = LocalMapView::gridForViewport(*mInteriorFullGrid, 0, 0,
                mLocalMap->getWidth(), mLocalMap->getHeight(), getWidgetSize());
            // Remove all exterior door markers
            mDoorMarkersToRecycle.insert(
                mDoorMarkersToRecycle.end(), mExteriorDoorMarkerWidgets.begin(), mExteriorDoorMarkerWidgets.end());
            for (MarkerWidget* widget : mExteriorDoorMarkerWidgets)
                widget->setVisible(false);
            mExteriorDoorMarkerWidgets.clear();
            mExteriorDoorsByCell.clear();
        }

        mActiveCell = &cell;

        rebuildMapEntries();

        if (prevGrid.width() != mGrid.width() || prevGrid.height() != mGrid.height()
            || previousWidth != localTileWidth(mActiveCell))
            updateLocalMap();

        // Delay the door markers update until scripts have been given a chance to run.
        // If we don't do this, door markers that should be disabled will still appear on the map.
        mNeedDoorMarkersUpdate = true;

        for (MyGUI::Widget* widget : currentDoorMarkersWidgets())
            updateMarkerCoordinates(widget, widget->getWidth());

        updateMagicMarkers();
        updateCustomMarkers();
    }

    void LocalMapBase::rebuildMapEntries()
    {
        const auto resetEntry = [this](MapEntry& entry, bool visible, const MyGUI::IntPoint* position) {
            entry.mMapWidget->setVisible(visible);
            entry.mFogWidget->setVisible(visible && !mTileRenderer);
            if (position)
            {
                entry.mMapWidget->setPosition(*position);
                entry.mFogWidget->setPosition(*position);
            }
            entry.mMapWidget->setRenderItemTexture(nullptr);
            entry.mFogWidget->setRenderItemTexture(nullptr);
            entry.mMapTexture.reset();
            entry.mFogTexture.reset();
        };

        std::size_t usedEntries = 0;
        for (std::int64_t cx = mGrid.left; cx <= mGrid.right; ++cx)
        {
            for (std::int64_t cy = mGrid.top; cy <= mGrid.bottom; ++cy)
            {
                MapEntry& entry = usedEntries < mMaps.size() ? mMaps[usedEntries] : addMapEntry();
                entry.mCellX = static_cast<int>(cx);
                entry.mCellY = static_cast<int>(cy);
                MyGUI::IntPoint position = getPosition(entry.mCellX, entry.mCellY, 0, 0);
                resetEntry(entry, true, &position);
                ++usedEntries;
            }
        }
        for (std::size_t i = usedEntries; i < mMaps.size(); ++i)
        {
            resetEntry(mMaps[i], false, nullptr);
        }

    }

    void LocalMapBase::setInteriorViewCenter(double x, double y)
    {
        if (!mInteriorFullGrid) return;
        const auto grid = LocalMapView::gridForViewport(*mInteriorFullGrid, x, y,
            mLocalMap->getWidth(), mLocalMap->getHeight(), getWidgetSize());
        if (grid == mGrid) return;
        const auto previous = mGrid;
        const auto offset = mLocalMap->getViewOffset();
        mGrid = grid;
        rebuildMapEntries();
        updateLocalMap();
        const double size = getWidgetSize();
        mLocalMap->setViewOffset({LocalMapView::pixel(offset.left + (double(grid.left) - previous.left) * size),
            LocalMapView::pixel(offset.top + (double(previous.bottom) - grid.bottom) * size)});
        mNeedDoorMarkersUpdate = true;
    }

    void LocalMapBase::updateInteriorViewport()
    {
        if (!mInteriorFullGrid) return;
        const auto offset = mLocalMap->getViewOffset();
        const double size = getWidgetSize();
        setInteriorViewCenter(mGrid.left + (mLocalMap->getWidth() / 2. - offset.left) / size,
            double(mGrid.bottom) + 1 - (mLocalMap->getHeight() / 2. - offset.top) / size);
    }

    void LocalMapBase::requestMapRender(const MWWorld::CellStore* cell)
    {
        mLocalMapRender->requestMap(cell);
    }

    void LocalMapBase::redraw()
    {
        // Redraw children in proper order
        mLocalMap->getParent()->_updateChilds();
    }

    float LocalMapBase::getWidgetSize() const
    {
        return mLocalMapZoom * localTileWidth(mActiveCell);
    }

    void LocalMapBase::setPlayerPos(int cellX, int cellY, const float nx, const float ny)
    {
        const int cellSize = mActiveCell && mActiveCell->isExterior()
            ? ESM::getCellSize(mActiveCell->getWorldSpace()) : Constants::CellSizeInUnits;
        const osg::Vec2d logical(double(cellX) + nx, double(cellY) + 1 - ny);
        const bool moved = !mHavePlayerMapPosition || (logical - mPlayerMapPosition).length2() > 0.001 / double(cellSize * cellSize);
        if (moved) setInteriorViewCenter(logical.x(), logical.y());
        const MyGUI::IntPoint pos = getPosition(cellX, cellY, nx, ny) - arrowCenter(*mCompass);
        if (pos != mCompass->getPosition())
        {
            notifyPlayerUpdate();
            mCompass->setPosition(pos);
        }
        mCurPos = osg::Vec2f(static_cast<float>(logical.x() * cellSize), static_cast<float>(logical.y() * cellSize));
        if (moved)
        {
            mHavePlayerMapPosition = true;
            mPlayerMapPosition = logical;
            centerView();
        }
    }

    void LocalMapBase::setPlayerDir(const float x, const float y)
    {
        if (x == mLastDirectionX && y == mLastDirectionY)
            return;

        notifyPlayerUpdate();

        MyGUI::ISubWidget* main = mCompass->getSubWidgetMain();
        MyGUI::RotatingSkin* rotatingSubskin = main->castType<MyGUI::RotatingSkin>();
        rotatingSubskin->setCenter(arrowCenter(*mCompass));
        float angle = std::atan2(x, y);
        rotatingSubskin->setAngle(angle);

        mLastDirectionX = x;
        mLastDirectionY = y;
    }

    void LocalMapBase::addDetectionMarkers(int type)
    {
        std::vector<MWWorld::Ptr> markers;
        MWBase::World* world = MWBase::Environment::get().getWorld();
        world->listDetectedReferences(world->getPlayerPtr(), markers, MWBase::World::DetectionType(type));
        if (markers.empty())
            return;

        std::string_view markerTexture;
        if (type == MWBase::World::Detect_Creature)
        {
            markerTexture = "textures\\detect_animal_icon.dds";
        }
        if (type == MWBase::World::Detect_Key)
        {
            markerTexture = "textures\\detect_key_icon.dds";
        }
        if (type == MWBase::World::Detect_Enchantment)
        {
            markerTexture = "textures\\detect_enchantment_icon.dds";
        }

        for (const MWWorld::Ptr& ptr : markers)
        {
            const ESM::Position& worldPos = ptr.getRefData().getPosition();
            MarkerUserData markerPos(mLocalMapRender);
            MyGUI::ImageBox* markerWidget = mLocalMap->createWidget<MyGUI::ImageBox>("ImageBox",
                getMarkerCoordinates(worldPos.pos[0], worldPos.pos[1], markerPos, 8), MyGUI::Align::Default);
            markerWidget->setDepth(Local_MarkerAboveFogLayer);
            markerWidget->setImageTexture(markerTexture);
            markerWidget->setImageCoord(MyGUI::IntCoord(0, 0, 8, 8));
            markerWidget->setNeedMouseFocus(false);
            markerWidget->setUserData(markerPos);
            mMagicMarkerWidgets.push_back(markerWidget);
        }
    }

    void LocalMapBase::onFrame(float dt)
    {
        updateLocalQuestMarkers();
        updateInteriorViewport();
        if (mNeedDoorMarkersUpdate)
        {
            updateDoorMarkers();
            mNeedDoorMarkersUpdate = false;
        }

        mMarkerUpdateTimer += dt;

        if (mMarkerUpdateTimer >= 0.25)
        {
            mMarkerUpdateTimer = 0;
            updateMagicMarkers();
        }

        updateRequiredMaps();
    }

    void LocalMapBase::QuestPins::assign(
        MyGUI::ScrollView& parent, const MWWorld::QuestObjective* objective, QuestMap map)
    {
        const auto* rules = presentationRules(*MWBase::Environment::get().getWorld());
        const bool supported = rules && rules->mNearbyPin && rules->mDestinationPin;
        collectQuestMarkers(mMarkers, supported ? objective : nullptr, map);
        // Objectives are refreshed repeatedly as actors move between cells.
        // Reuse the image widgets and hide any that are no longer needed.
        while (mWidgets.size() < mMarkers.size())
        {
            auto* pin = parent.createWidget<MyGUI::ImageBox>("ImageBox", {}, MyGUI::Align::Default);
            pin->setDepth(map == QuestMap::Local ? int(Local_MarkerAboveFogLayer) : int(Global_CompassLayer));
            pin->setNeedMouseFocus(false);
            mWidgets.push_back(pin);
        }
        for (std::size_t i = 0; i < mMarkers.size(); ++i)
            mWidgets[i]->setImageTexture(mMarkers[i].mThroughDoor ? rules->mDestinationPin : rules->mNearbyPin);
        for (std::size_t i = mMarkers.size(); i < mWidgets.size(); ++i)
            mWidgets[i]->setVisible(false);
    }

    const MyGUI::ImageBox* LocalMapBase::QuestPins::firstVisible() const
    {
        for (const auto* pin : mWidgets)
            if (pin->getVisible())
                return pin;
        return nullptr;
    }

    void LocalMapBase::setLocalQuestMarkers(const MWWorld::QuestObjective* objective)
    {
        mLocalQuestPins.assign(*mLocalMap, objective, QuestMap::Local);
        updateLocalQuestMarkers();
    }

    void LocalMapBase::updateLocalQuestMarkers()
    {
        for (std::size_t i = 0; i < mLocalQuestPins.mMarkers.size(); ++i)
        {
            auto* pin = mLocalQuestPins.mWidgets[i];
            const auto& marker = mLocalQuestPins.mMarkers[i];
            if (!mActiveCell || marker.mSpace != mActiveCell->getWorldSpace())
            {
                pin->setVisible(false);
                continue;
            }
            const auto& position = marker.mPosition;
            MarkerUserData data(mLocalMapRender);
            const auto point = getMarkerPosition(position.x(), position.y(), data);
            const auto canvas = mLocalMap->getCanvasSize();
            pin->setCoord(mapFlagBounds(point));
            pin->setVisible(point.left >= 0 && point.top >= 0 && point.left < canvas.width && point.top < canvas.height);
        }
    }

    bool widgetCropped(MyGUI::Widget* widget, MyGUI::Widget* cropTo)
    {
        MyGUI::IntRect coord = widget->getAbsoluteRect();
        MyGUI::IntRect croppedCoord = cropTo->getAbsoluteRect();
        return !coord.intersect(croppedCoord);
    }

    void LocalMapBase::updateRequiredMaps()
    {
        const bool fog = mFogOfWarToggled && mFogOfWarEnabled;
        bool needRedraw = false;
        for (MapEntry& entry : mMaps)
        {
            if (!entry.mMapWidget->getVisible() || widgetCropped(entry.mMapWidget, mLocalMap))
                continue;

            if (!entry.mMapTexture)
            {
                if (mActiveCell->isExterior())
                    requestMapRender(&MWBase::Environment::get().getWorldModel()->getExterior(
                        ESM::ExteriorCellLocation(entry.mCellX, entry.mCellY, mActiveCell->getWorldSpace())));

                osg::ref_ptr<osg::Texture2D> texture = mLocalMapRender->getMapTexture(entry.mCellX, entry.mCellY);
                if (texture)
                {
                    if (mTileRenderer)
                    {
                        osg::ref_ptr<osg::Texture2D> mask;
                        if (fog)
                        {
                            mask = mLocalMapRender->getFogOfWarTexture(entry.mCellX, entry.mCellY);
                            if (!mask)
                                continue;
                        }
                        const auto* depth = mLocalMapRender->getExteriorDepth(entry.mCellX, entry.mCellY);
                        entry.mMapTexture = mTileRenderer(*texture, mask.get(), depth);
                    }
                    else
                        entry.mMapTexture = std::make_unique<MyGUIPlatform::OSGTexture>(texture);
                    entry.mMapWidget->setRenderItemTexture(entry.mMapTexture.get());
                    // The widget is Y-down, the RTT image is Y-up, so this UV is inverted
                    entry.mMapWidget->getSubWidgetMain()->_setUVSet(MyGUI::FloatRect(0.f, 1.f, 1.f, 0.f));
                    needRedraw = true;
                }
                else
                    entry.mMapTexture = std::make_unique<MyGUIPlatform::OSGTexture>(std::string(), nullptr);
            }
            if (!mTileRenderer && !entry.mFogTexture && fog)
            {
                osg::ref_ptr<osg::Texture2D> tex = mLocalMapRender->getFogOfWarTexture(entry.mCellX, entry.mCellY);
                if (tex)
                {
                    entry.mFogTexture = std::make_unique<MyGUIPlatform::OSGTexture>(tex);
                    entry.mFogWidget->setRenderItemTexture(entry.mFogTexture.get());
                    // For inexplicable historical reasons the fog texture is Y-down so this UV is *not* inverted
                    entry.mFogWidget->getSubWidgetMain()->_setUVSet(MyGUI::FloatRect(0.f, 0.f, 1.f, 1.f));
                }
                else
                {
                    entry.mFogWidget->setImageTexture("black");
                    entry.mFogTexture = std::make_unique<MyGUIPlatform::OSGTexture>(std::string(), nullptr);
                }
                needRedraw = true;
                // Newly uncovered chunk, make sure to draw door markers right away instead of waiting for a cell
                // transition
                mNeedDoorMarkersUpdate = true;
            }
        }
        // With a combined map and fog surface there is no opaque layer
        // above the door widgets. Hide unexplored doors, including hit areas.
        if (mTileRenderer)
            for (auto* marker : currentDoorMarkersWidgets())
                marker->setVisible(!fog || marker->getUserData<MarkerUserData>()->isPositionExplored());
        if (needRedraw)
            redraw();
    }

    void LocalMapBase::updateDoorMarkers()
    {
        std::vector<MWBase::World::DoorMarker> doors;
        MWBase::World* world = MWBase::Environment::get().getWorld();
        MWWorld::WorldModel* worldModel = MWBase::Environment::get().getWorldModel();
        const auto* rules = presentationRules(*world);
        const auto collect = [&](MWWorld::CellStore& cell) {
            if (rules && rules->mMapDoors)
                rules->mMapDoors(*world, cell, doors);
            else
                world->getDoorMarkers(cell, doors);
        };

        if (!mActiveCell->isExterior())
        {
            // Reopening an embedded page or uncovering fog also requests a refresh.
            for (MarkerWidget* widget : mInteriorDoorMarkerWidgets)
            {
                widget->setVisible(false);
                mDoorMarkersToRecycle.push_back(widget);
            }
            mInteriorDoorMarkerWidgets.clear();
            collect(worldModel->getInterior(mActiveCell->getNameId()));
        }
        else
        {
            for (MapEntry& entry : mMaps)
            {
                if (!entry.mMapWidget->getVisible() || widgetCropped(entry.mMapWidget, mLocalMap))
                    continue;
                if (mExteriorDoorsByCell.contains({ entry.mCellX, entry.mCellY }))
                    continue;
                ESM::ExteriorCellLocation id(entry.mCellX, entry.mCellY, mActiveCell->getWorldSpace());
                collect(worldModel->getExterior(id));
            }
        }

        // Create a widget for each marker
        for (MWBase::World::DoorMarker& marker : doors)
        {
            std::vector<std::string> destNotes;
            CustomMarkerCollection::RangeType markers = mCustomMarkers.getMarkers(marker.dest);
            for (auto iter = markers.first; iter != markers.second; ++iter)
                destNotes.push_back(iter->second.mNote);

            MarkerWidget* markerWidget = nullptr;
            MarkerUserData* data;
            if (mDoorMarkersToRecycle.empty())
            {
                markerWidget = createDoorMarker(marker.name, marker.x, marker.y);
                data = markerWidget->getUserData<MarkerUserData>();
                data->notes = std::move(destNotes);
                doorMarkerCreated(markerWidget);
            }
            else
            {
                markerWidget = mDoorMarkersToRecycle.back();
                mDoorMarkersToRecycle.pop_back();

                data = markerWidget->getUserData<MarkerUserData>();
                data->notes = std::move(destNotes);
                data->caption = marker.name;
                markerWidget->setCoord(getMarkerCoordinates(marker.x, marker.y, *data, markerWidget->getWidth()));
                markerWidget->setVisible(true);
            }

            if (rules && rules->mDoorPin)
                markerWidget->setUserString("Caption_TextOneLine", marker.name);
            currentDoorMarkersWidgets().push_back(markerWidget);
            if (mActiveCell->isExterior())
                mExteriorDoorsByCell[{ data->cellX, data->cellY }].push_back(markerWidget);
        }

        for (MyGUI::Widget* widget : currentDoorMarkersWidgets())
            updateMarkerCoordinates(widget, widget->getWidth());
    }

    void LocalMapBase::updateMagicMarkers()
    {
        // clear all previous markers
        for (MyGUI::Widget* widget : mMagicMarkerWidgets)
            MyGUI::Gui::getInstance().destroyWidget(widget);
        mMagicMarkerWidgets.clear();

        addDetectionMarkers(MWBase::World::Detect_Creature);
        addDetectionMarkers(MWBase::World::Detect_Key);
        addDetectionMarkers(MWBase::World::Detect_Enchantment);

        // Add marker for the spot marked with Mark magic effect
        MWWorld::CellStore* markedCell = nullptr;
        ESM::Position markedPosition;
        MWBase::Environment::get().getWorld()->getPlayer().getMarkedPosition(markedCell, markedPosition);
        if (markedCell && markedCell->getCell()->getWorldSpace() == mActiveCell->getWorldSpace())
        {
            MarkerUserData markerPos(mLocalMapRender);
            MyGUI::ImageBox* markerWidget = mLocalMap->createWidget<MyGUI::ImageBox>("ImageBox",
                getMarkerCoordinates(markedPosition.pos[0], markedPosition.pos[1], markerPos, 8),
                MyGUI::Align::Default);
            markerWidget->setDepth(Local_MarkerAboveFogLayer);
            markerWidget->setImageTexture("textures\\menu_map_smark.dds");
            markerWidget->setNeedMouseFocus(false);
            markerWidget->setUserData(markerPos);
            mMagicMarkerWidgets.push_back(markerWidget);
        }

        redraw();
    }

    void LocalMapBase::updateLocalMap()
    {
        auto mapWidgetSize = getWidgetSize();
        if (mHavePlayerMapPosition)
        {
            const MyGUI::IntPoint player{ LocalMapView::pixel((mPlayerMapPosition.x() - mGrid.left) * mapWidgetSize),
                LocalMapView::pixel((double(mGrid.bottom) + 1 - mPlayerMapPosition.y()) * mapWidgetSize) };
            mCompass->setPosition(player - arrowCenter(*mCompass));
        }
        setCanvasSize(mLocalMap, mGrid, getWidgetSize());

        const auto size
            = MyGUI::IntSize(LocalMapView::pixel(std::ceil(mapWidgetSize)), LocalMapView::pixel(std::ceil(mapWidgetSize)));
        for (auto& entry : mMaps)
        {
            if (!entry.mMapWidget->getVisible())
                continue;
            const auto position = getPosition(entry.mCellX, entry.mCellY, 0, 0);
            entry.mMapWidget->setCoord({ position, size });
            entry.mFogWidget->setCoord({ position, size });
        }

        MarkerUserData markerPos(mLocalMapRender);
        for (MyGUI::Widget* widget : currentDoorMarkersWidgets())
            updateMarkerCoordinates(widget, widget->getWidth());

        for (MyGUI::Widget* widget : mCustomMarkerWidgets)
        {
            const auto& marker = *widget->getUserData<ESM::CustomMarker>();
            widget->setCoord(getMarkerCoordinates(marker.mWorldX, marker.mWorldY, markerPos, 16));
        }

        for (MyGUI::Widget* widget : mMagicMarkerWidgets)
            updateMarkerCoordinates(widget, 8);
    }

    // ------------------------------------------------------------------------------------------
    MapWindow::MapWindow(CustomMarkerCollection& customMarkers, DragAndDrop* drag, MWRender::LocalMap* localMapRender,
        SceneUtil::WorkQueue* workQueue)
#ifdef USE_OPENXR
        : WindowPinnableBase("openmw_map_window_vr.layout")
#else
        : WindowPinnableBase("openmw_map_window.layout")
#endif
        , LocalMapBase(customMarkers, localMapRender, true)
        , NoDrop(drag, mMainWidget)
        , mGlobalMap(nullptr)
        , mGlobalMapImage(nullptr)
        , mGlobalMapOverlay(nullptr)
        , mEventBoxGlobal(nullptr)
        , mEventBoxLocal(nullptr)
        , mGlobalMapRender(std::make_unique<MWRender::GlobalMap>(localMapRender->getRoot(), workQueue))
        , mEditNoteDialog()
    {
        [[maybe_unused]] static const bool registered = [] {
            MyGUI::FactoryManager::getInstance().registerFactory<MarkerWidget>("Widget");
            return true;
        }();

        mEditNoteDialog.setVisible(false);
        mEditNoteDialog.eventOkClicked += MyGUI::newDelegate(this, &MapWindow::onNoteEditOk);
        mEditNoteDialog.eventDeleteClicked += MyGUI::newDelegate(this, &MapWindow::onNoteEditDelete);

        setCoord(500, 0, 320, 300);

        getWidget(mLocalMap, "LocalMap");
        getWidget(mGlobalMap, "GlobalMap");
        getWidget(mGlobalMapImage, "GlobalMapImage");
        getWidget(mGlobalMapOverlay, "GlobalMapOverlay");
        getWidget(mPlayerArrowLocal, "CompassLocal");
        getWidget(mPlayerArrowGlobal, "CompassGlobal");

        mPlayerArrowGlobal->setDepth(Global_CompassLayer);
        mPlayerArrowGlobal->setNeedMouseFocus(false);
        mGlobalMapImage->setDepth(Global_MapLayer);
        mGlobalMapOverlay->setDepth(Global_ExploreOverlayLayer);

        mLastScrollWindowCoordinates = mLocalMap->getCoord();
        mLocalMap->eventChangeCoord += MyGUI::newDelegate(this, &MapWindow::onChangeScrollWindowCoord);

        mGlobalMap->setVisible(false);

        getWidget(mAtlasToolbar, "AtlasToolbar");
        getWidget(mAtlasFooter, "AtlasFooter");
        getWidget(mPlaces, "Places");
        mPlaces->eventComboAccept += MyGUI::newDelegate(this, &MapWindow::selectMapPlace);
        getWidget(mButton, "WorldButton");
        mButton->eventMouseButtonClick += MyGUI::newDelegate(this, &MapWindow::onWorldButtonClicked);
        getWidget(mQuestTravelButton, "QuestTravelButton");
        mQuestTravelButton->eventMouseButtonClick += MyGUI::newDelegate(this, &MapWindow::onQuestTravel);
        getWidget(mQuestObjectiveButton, "QuestObjectiveButton");
        mQuestObjectiveButton->eventMouseButtonClick += MyGUI::newDelegate(this, &MapWindow::onShowQuestObjective);

        const bool global = globalView();

        mButton->setCaptionWithReplacing(global ? "#{Interface:Local}" : "#{Interface:World}");

        getWidget(mEventBoxGlobal, "EventBoxGlobal");
        mEventBoxGlobal->eventMouseDrag += MyGUI::newDelegate(this, &MapWindow::onMouseDrag);
        mEventBoxGlobal->eventMouseButtonPressed += MyGUI::newDelegate(this, &MapWindow::onDragStart);

        mEventBoxGlobal->eventMouseWheel += MyGUI::newDelegate(this, &MapWindow::onMapZoomed);
        mEventBoxGlobal->setDepth(Global_ExploreOverlayLayer);

        getWidget(mEventBoxLocal, "EventBoxLocal");
        mEventBoxLocal->eventMouseDrag += MyGUI::newDelegate(this, &MapWindow::onMouseDrag);
        mEventBoxLocal->eventMouseButtonPressed += MyGUI::newDelegate(this, &MapWindow::onDragStart);
        mEventBoxLocal->eventMouseButtonDoubleClick += MyGUI::newDelegate(this, &MapWindow::onMapDoubleClicked);
        mEventBoxLocal->eventMouseWheel += MyGUI::newDelegate(this, &MapWindow::onMapZoomed);

        LocalMapBase::init(mLocalMap, mPlayerArrowLocal, getLocalViewingDistance());

        mGlobalMap->setVisible(global);
        mLocalMap->setVisible(!global);

        if (Settings::gui().mControllerMenus)
        {
            mControllerButtons.mB = "#{Interface:Back}";
            mControllerButtons.mX = global ? "#{Interface:Local}" : "#{Interface:World}";
            mControllerButtons.mY = "#{Interface:Center}";
            if (!Settings::map().mAllowZooming)
                mControllerButtons.mDpad = "#{Interface:Move}";
        }
    }

    void MapWindow::onNoteEditOk()
    {
        if (mEditNoteDialog.getDeleteButtonShown())
            mCustomMarkers.updateMarker(mEditingMarker, mEditNoteDialog.getText());
        else
        {
            mEditingMarker.mNote = mEditNoteDialog.getText();
            mCustomMarkers.addMarker(mEditingMarker);
        }

        mEditNoteDialog.setVisible(false);
    }

    void MapWindow::onNoteEditDelete()
    {
        ConfirmationDialog* confirmation = MWBase::Environment::get().getWindowManager()->getConfirmationDialog();
        confirmation->askForConfirmation("#{sDeleteNote}");
        confirmation->eventCancelClicked.clear();
        confirmation->eventOkClicked.clear();
        confirmation->eventOkClicked += MyGUI::newDelegate(this, &MapWindow::onNoteEditDeleteConfirm);
    }

    void MapWindow::onNoteEditDeleteConfirm()
    {
        mCustomMarkers.deleteMarker(mEditingMarker);

        mEditNoteDialog.setVisible(false);
    }

    void MapWindow::onCustomMarkerDoubleClicked(MyGUI::Widget* sender)
    {
        if (mEmbeddedMap)
            return;
        mEditingMarker = *sender->getUserData<ESM::CustomMarker>();
        mEditNoteDialog.setText(mEditingMarker.mNote);
        mEditNoteDialog.showDeleteButton(true);
        mEditNoteDialog.setVisible(true);
    }

    void MapWindow::onMapDoubleClicked(MyGUI::Widget* /*sender*/)
    {
        if (mEmbeddedMap || !mActiveCell)
            return;
        mEditingMarker = localMapPoint(MyGUI::InputManager::getInstance().getMousePosition());
        mEditNoteDialog.setVisible(true);
        mEditNoteDialog.showDeleteButton(false);
        mEditNoteDialog.setText({});
    }

    ESM::CustomMarker MapWindow::localMapPoint(MyGUI::IntPoint clickedPos) const
    {
        MyGUI::IntPoint widgetPos = clickedPos - mEventBoxLocal->getAbsolutePosition();
        auto mapWidgetSize = getWidgetSize();
        int x = int(widgetPos.left / float(mapWidgetSize)) + mGrid.left;
        int y = mGrid.bottom - int(widgetPos.top / float(mapWidgetSize));
        float nX = widgetPos.left / float(mapWidgetSize) - int(widgetPos.left / float(mapWidgetSize));
        float nY = widgetPos.top / float(mapWidgetSize) - int(widgetPos.top / float(mapWidgetSize));

        osg::Vec2f worldPos;
        if (!mActiveCell->isExterior())
        {
            worldPos = mLocalMapRender->interiorMapToWorldPosition(nX, nY, x, y);
        }
        else
        {
            const int cellSize = ESM::getCellSize(mActiveCell->getWorldSpace());
            worldPos.x() = (x + nX) * cellSize;
            worldPos.y() = (y + (1.0f - nY)) * cellSize;
        }

        return { worldPos.x(), worldPos.y(), getCellIdInWorldSpace(*mActiveCell, x, y), {} };
    }

    void MapWindow::onMapZoomed(MyGUI::Widget* sender, int rel)
    {
        const float localWidgetSize = localTileWidth(mActiveCell);
        if (!mEmbeddedMap && !Settings::map().mAllowZooming && !(globalView() && mNativeAtlas))
            return;
        const bool zoomOut = rel < 0;
        const bool zoomIn = !zoomOut;
        const float speedDiff = zoomOut ? 1.f / speed : speed;

        const auto full = mInteriorFullGrid.value_or(mGrid);
        const float currentMinLocalMapZoom
            = std::max({ (float(Settings::map().mGlobalMapCellSize) * 4.f) / float(localWidgetSize),
                float(mLocalMap->getWidth() / (double(localWidgetSize) * (std::int64_t(full.right) - full.left + 1))),
                float(mLocalMap->getHeight() / (double(localWidgetSize) * (std::int64_t(full.bottom) - full.top + 1))) });

        if (globalView())
        {
            const float currentGlobalZoom = mGlobalMapZoom;
            const float currentMinGlobalMapZoom
                = std::min(float(mGlobalMap->getWidth()) / float(globalMapSize().width),
                    float(mGlobalMap->getHeight()) / float(globalMapSize().height));

            mGlobalMapZoom *= speedDiff;

            if (zoomIn && mGlobalMapZoom > 4.f)
            {
                mGlobalMapZoom = currentGlobalZoom;
                // The player menu owns its tabs. Toggling the separate map
                // window here would hide the canvas still attached to the tab.
                if (mEmbeddedMap)
                    return;
                mLocalMapZoom = currentMinLocalMapZoom;
                onWorldButtonClicked(nullptr);
                updateLocalMap();
                return; // the zoom in is too big
            }

            if (zoomOut && mGlobalMapZoom < currentMinGlobalMapZoom)
            {
                mGlobalMapZoom = currentGlobalZoom;
                return; // the zoom out is too big, we have reach the borders of the widget
            }
        }
        else
        {
            auto const currentLocalZoom = mLocalMapZoom;
            mLocalMapZoom *= speedDiff;

            if (zoomIn && mLocalMapZoom > 4.0f)
            {
                mLocalMapZoom = currentLocalZoom;
                return; // the zoom in is too big
            }

            if (zoomOut && mLocalMapZoom < currentMinLocalMapZoom)
            {
                mLocalMapZoom = currentLocalZoom;
                if (mEmbeddedMap)
                    return;

                float zoomRatio = 4.f / mGlobalMapZoom;
                mGlobalMapZoom = 4.f;
                onWorldButtonClicked(nullptr);

                zoomOnCursor(zoomRatio);
                return; // the zoom out is too big, we switch to the global map
            }

            if (zoomOut)
                mNeedDoorMarkersUpdate = true;
        }
        zoomOnCursor(speedDiff, mEmbeddedMap && !sender);
    }

    void MapWindow::zoomOnCursor(float speedDiff, bool center)
    {
        auto map = globalView() ? mGlobalMap : mLocalMap;
        if (map == mLocalMap && mEmbeddedMap)
        {
            if (!center)
                mCenterLocalPlayer = false;
            // A small interior can fit the entire canvas, clamping its scroll
            // offset. Recompute the player center as soon as it can scroll again.
            if (mCenterLocalPlayer && mHavePlayerMapPosition)
            {
                setInteriorViewCenter(mPlayerMapPosition.x(), mPlayerMapPosition.y());
                updateLocalMap();
                LocalMapBase::centerView();
                return;
            }
        }
        const auto cursor = center ? MyGUI::IntPoint{ map->getWidth() / 2, map->getHeight() / 2 }
                                   : MyGUI::InputManager::getInstance().getMousePosition() - map->getAbsolutePosition();
        if (!globalView() && mInteriorFullGrid)
        {
            const auto offset = map->getViewOffset();
            const double newSize = getWidgetSize();
            const double oldSize = newSize / speedDiff;
            const double x = mGrid.left + (cursor.left - offset.left) / oldSize;
            const double y = double(mGrid.bottom) + 1 - (cursor.top - offset.top) / oldSize;
            setInteriorViewCenter(x + (map->getWidth() / 2. - cursor.left) / newSize,
                y - (map->getHeight() / 2. - cursor.top) / newSize);
            updateLocalMap();
            map->setViewOffset({LocalMapView::pixel(cursor.left - (x - mGrid.left) * newSize),
                LocalMapView::pixel(cursor.top - (double(mGrid.bottom) + 1 - y) * newSize)});
            return;
        }
        auto centerView = map->getViewOffset() - cursor;

        globalView() ? updateGlobalMap() : updateLocalMap();

        map->setViewOffset(MyGUI::IntPoint(static_cast<int>(std::round(centerView.left * speedDiff) + cursor.left),
            static_cast<int>(std::round(centerView.top * speedDiff) + cursor.top)));
    }

    void MapWindow::updateGlobalMap()
    {
        resizeGlobalMap();

        const auto world = MWBase::Environment::get().getWorld();
        const auto pos = mActiveCell->isExterior() ? world->getPlayerPtr().getRefData().getPosition().asVec3()
            : mInteriorMapPosition.value_or(world->getPlayer().getLastKnownExteriorPosition());
        setGlobalMapPlayerPosition(pos.x(), pos.y());

        for (auto& [marker, col] : mGlobalMapMarkers)
        {
            marker.widget->setCoord(
                createMarkerCoords(marker.position.x(), marker.position.y(), static_cast<float>(col.size())));
            marker.widget->setVisible(globalMapWorldspace() == mGlobalMapRender->getWorldspace()
                && marker.widget->getHeight() >= 6);
        }

        for (auto& marker : mNativeGlobalMapMarkers)
            marker.widget->setCoord(createNativeMarkerCoords(marker.position.x(), marker.position.y()));
    }

    void MapWindow::onChangeScrollWindowCoord(MyGUI::Widget* sender)
    {
        MyGUI::IntCoord currentCoordinates = sender->getCoord();

        MyGUI::IntPoint currentViewPortCenter
            = MyGUI::IntPoint(currentCoordinates.width / 2, currentCoordinates.height / 2);
        MyGUI::IntPoint lastViewPortCenter
            = MyGUI::IntPoint(mLastScrollWindowCoordinates.width / 2, mLastScrollWindowCoordinates.height / 2);
        MyGUI::IntPoint viewPortCenterDiff = currentViewPortCenter - lastViewPortCenter;

        mLocalMap->setViewOffset(mLocalMap->getViewOffset() + viewPortCenterDiff);
        mGlobalMap->setViewOffset(mGlobalMap->getViewOffset() + viewPortCenterDiff);

        mLastScrollWindowCoordinates = currentCoordinates;
    }

    void MapWindow::setVisible(bool visible)
    {
        WindowBase::setVisible(visible);
        MWGui::GuiMode mode = MWBase::Environment::get().getWindowManager()->getMode();
        mButton->setVisible(visible && mode != MWGui::GM_None);

        if (Settings::gui().mControllerMenus && mode == MWGui::GM_None && pinned() && visible)
        {
            // Restore the window to pinned size.
            MyGUI::Window* window = mMainWidget->castType<MyGUI::Window>();
            MyGUI::IntSize viewSize = MyGUI::RenderManager::getInstance().getViewSize();
            const int x = static_cast<int>(Settings::windows().mMapX * viewSize.width);
            const int y = static_cast<int>(Settings::windows().mMapY * viewSize.height);
            const int w = static_cast<int>(Settings::windows().mMapW * viewSize.width);
            const int h = static_cast<int>(Settings::windows().mMapH * viewSize.height);
            window->setCoord(x, y, w, h);
        }
    }

    void MapWindow::renderGlobalMap()
    {
        mGlobalMapRender->render();
        selectNativeAtlas(mGlobalMapRender->getWorldspace());
        resizeGlobalMap();
        if (!mNativeAtlas)
            createNativeMapMarkers();
    }

    void MapWindow::selectGlobalMapForExterior(const MWWorld::Cell& cell)
    {
        if (cell.isExterior() && ESM::isEsm4Ext(cell.getWorldSpace()))
        {
            selectNativeAtlas(cell.getWorldSpace());
            mHaveExteriorAtlas = mNativeAtlas != nullptr;
        }
    }

    ESM::RefId MapWindow::globalMapWorldspace() const
    {
        return mNativeAtlas ? ESM::RefId(mNativeAtlas->mId) : mGlobalMapRender->getWorldspace();
    }

    void MapWindow::selectNativeAtlas(ESM::RefId worldspace)
    {
        if (!ESM::isEsm4Ext(worldspace))
            return;
        const auto& env = MWBase::Environment::get();
        const auto* atlas = MWWorld::getWorldspaceFeature(
            env.getESMStore()->get<ESM4::World>(), worldspace, ESM4::World::UseFlag_Map);
        if (!atlas || atlas == mNativeAtlas || atlas->mMapFile.empty() || !hasWorldMapBounds(atlas->mMap))
            return;
        const auto& vfs = *env.getResourceSystem()->getVFS();
        const auto path = Misc::ResourceHelpers::correctTexturePath(VFS::Path::toNormalized(atlas->mMapFile), vfs);
        if (!vfs.exists(path))
            return;

        mNativeAtlas = atlas;
        mAtlasScale = 0.f;
        mInteriorMapPosition.reset();
        mGlobalMapImage->setImageTexture(path);
        const auto image = env.getResourceSystem()->getImageManager()->getImage(path);
        const auto extent = worldMapExtent(atlas->mMap, *image);
        mNativeMapHeight = extent.mHeight;
        mGlobalMapImage->getSubWidgetMain()->_setUVSet({ 0.f, 0.f, 1.f, extent.mTextureBottom });
        mGlobalMapOverlay->setVisible(false);
        mPlayerArrowGlobal->setImageTexture("textures/menus/map/world_map_arrow_icon.dds");
        mGlobalMapZoom = 0.5f;
        resizeGlobalMap();
        createNativeMapMarkers();
        if (mActiveCell)
            updateGlobalMap();
        updateGlobalQuestMarkers();
    }

    MapWindow::~MapWindow() = default;

    void MapWindow::setCellName(const std::string& cellName)
    {
        setTitle("#{sCell=" + cellName + "}");
    }

    MyGUI::IntCoord MapWindow::createMarkerCoords(float x, float y, float agregatedWeight) const
    {
        float worldX, worldY;
        worldPosToGlobalMapImageSpace(
            (x + 0.5f) * Constants::CellSizeInUnits, (y + 0.5f) * Constants::CellSizeInUnits, worldX, worldY);

        const float markerSize = getMarkerSize(static_cast<size_t>(agregatedWeight));
        const float halfMarkerSize = markerSize / 2.0f;
        return MyGUI::IntCoord(static_cast<int>(worldX - halfMarkerSize), static_cast<int>(worldY - halfMarkerSize),
            static_cast<int>(markerSize), static_cast<int>(markerSize));
    }

    MyGUI::Widget* MapWindow::createMarker(const std::string& name, float x, float y, float agregatedWeight)
    {
        MyGUI::Widget* markerWidget = mGlobalMap->createWidget<MyGUI::Widget>(
            "MarkerButton", createMarkerCoords(x, y, agregatedWeight), MyGUI::Align::Default);
        markerWidget->setVisible(markerWidget->getHeight() >= 6.0);
        markerWidget->setUserString("Caption_TextOneLine", "#{sCell=" + name + "}");
        setGlobalMapMarkerTooltip(markerWidget, static_cast<int>(x), static_cast<int>(y));

        markerWidget->setUserString("ToolTipLayout", "TextToolTipOneLine");

        markerWidget->setNeedMouseFocus(true);
        markerWidget->setColour(
            MyGUI::Colour::parse(MyGUI::LanguageManager::getInstance().replaceTags("#{fontcolour=normal}")));
        markerWidget->setDepth(Global_MarkerLayer);
        markerWidget->eventMouseDrag += MyGUI::newDelegate(this, &MapWindow::onMouseDrag);
        if (Settings::map().mAllowZooming)
            markerWidget->eventMouseWheel += MyGUI::newDelegate(this, &MapWindow::onMapZoomed);
        markerWidget->eventMouseButtonPressed += MyGUI::newDelegate(this, &MapWindow::onDragStart);

        return markerWidget;
    }

    MyGUI::IntCoord MapWindow::createNativeMarkerCoords(float worldX, float worldY) const
    {
        worldPosToGlobalMapImageSpace(worldX, worldY, worldX, worldY);
        // The icon template has a fixed 32-unit box in the page's
        // coordinate system. Let pins shrink on the province overview.
        const float markerSize = mAtlasScale > 0
            ? std::clamp(32.f * mGlobalMapZoom, 16.f * mAtlasScale, 32.f * mAtlasScale)
            : std::clamp(12.f * mGlobalMapZoom, 12.f, 24.f);
        const float halfMarkerSize = markerSize / 2.f;
        return MyGUI::IntCoord(static_cast<int>(worldX - halfMarkerSize), static_cast<int>(worldY - halfMarkerSize),
            static_cast<int>(markerSize), static_cast<int>(markerSize));
    }

    void MapWindow::createNativeMapMarkers()
    {
        for (const MapMarkerType& marker : mNativeGlobalMapMarkers)
            MyGUI::Gui::getInstance().destroyWidget(marker.widget);
        mNativeGlobalMapMarkers.clear();
        mSelectedPlace = nullptr;
        mPlaces->removeAllItems();

        auto& world = *MWBase::Environment::get().getWorld();
        const auto* rules = MWWorld::travelRules(world);
        if (!rules)
            return;
        for (const auto& marker : rules->mMarkers(world, globalMapWorldspace()))
        {
            const osg::Vec2f position(marker.mX, marker.mY);
            auto* widget = mGlobalMap->createWidget<MyGUI::ImageBox>(
                "ImageBox", createNativeMarkerCoords(position.x(), position.y()), MyGUI::Align::Default);
            widget->setImageTexture(marker.mTexture);
            widget->setUserString("MapIcon", marker.mTexture);
            widget->setUserString("Caption_TextOneLine", marker.mName);
            widget->setUserString("ToolTipLayout", "TextToolTipOneLine");
            if (!mEmbeddedMap)
                widget->setUserString("ToolTipType", "Layout");
            widget->setNeedMouseFocus(true);
            widget->setDepth(Global_MarkerLayer);
            widget->eventMouseDrag += MyGUI::newDelegate(this, &MapWindow::onMouseDrag);
            if (Settings::map().mAllowZooming || mNativeAtlas)
                widget->eventMouseWheel += MyGUI::newDelegate(this, &MapWindow::onMapZoomed);
            widget->eventMouseButtonPressed += MyGUI::newDelegate(this, &MapWindow::onDragStart);
            widget->setUserString("TravelEnabled", marker.mEnabled ? "true" : "false");
            widget->setUserData(marker.mId);
            widget->eventMouseButtonClick += MyGUI::newDelegate(this, &MapWindow::onNativeMarkerClicked);
            mNativeGlobalMapMarkers.push_back({ position, widget });
        }

        std::stable_sort(mNativeGlobalMapMarkers.begin(), mNativeGlobalMapMarkers.end(), [](const auto& a, const auto& b) {
            return a.widget->getUserString("Caption_TextOneLine") < b.widget->getUserString("Caption_TextOneLine");
        });
        mPlaces->addItem(MyGUI::LanguageManager::getInstance().replaceTags("#{Interface:ProvinceOverview}"));
        for (const auto& marker : mNativeGlobalMapMarkers)
            mPlaces->addItem(std::string(marker.widget->getUserString("Caption_TextOneLine")));
        mPlaces->setCaptionWithReplacing("#{Interface:FindMapPlace}");
        Log(Debug::Info) << "M9 native global map created " << mNativeGlobalMapMarkers.size()
                         << " initially visible map markers";
    }

    void MapWindow::selectMapPlace(MyGUI::ComboBox*, size_t index)
    {
        if (!mNativeAtlas || index > mNativeGlobalMapMarkers.size() || !mActiveCell)
            return;
        if (index == 0 && !mEmbeddedMap && !Settings::windows().mMapMaximized)
            MWBase::Environment::get().getWindowManager()->toggleMaximized(this);
        const auto view = mGlobalMap->getSize();
        const auto size = globalMapSize();
        mSelectedPlace = index ? mNativeGlobalMapMarkers[index - 1].widget : nullptr;
        if (!index)
            mGlobalMapZoom = std::min(float(view.width) / size.width, float(view.height) / size.height);
        else
            mGlobalMapZoom = std::max(mGlobalMapZoom, 0.75f);
        updateGlobalMap();
        const auto canvas = mGlobalMapImage->getSize();
        auto x = canvas.width / 2;
        auto y = canvas.height / 2;
        if (mSelectedPlace)
        {
            const auto coord = mSelectedPlace->getCoord();
            x = coord.left + coord.width / 2;
            y = coord.top + coord.height / 2;
        }
        mGlobalMap->setViewOffset({view.width / 2 - x, view.height / 2 - y});
        // MyGUI's dropdown is an EditBox. Release text input once a place has been chosen
        // so the map shortcuts work after a mouse selection too.
        MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(nullptr);
    }

    bool MapWindow::browseMapPlace(int direction)
    {
        if (mEmbeddedMap == mLocalMap && mActiveCell)
        {
            auto doors = currentDoorMarkersWidgets();
            std::erase_if(doors, [](MarkerWidget* door) {
                return !door->getVisible() || door->getUserString("Caption_TextOneLine").empty()
                    || !door->getUserData<MarkerUserData>()->isPositionExplored();
            });
            if (doors.empty())
                return false;
            std::ranges::sort(doors, {}, [](MarkerWidget* door) {
                return std::pair{ door->getTop(), door->getLeft() };
            });
            const auto found = std::ranges::find(doors, selectedMapDoor());
            const auto count = doors.size();
            const size_t index = found == doors.end() ? (direction > 0 ? 0 : count - 1)
                : (size_t(found - doors.begin()) + (direction > 0 ? 1 : count - 1)) % count;
            auto* door = doors[index];
            mCenterLocalPlayer = false;
            mSelectedDoor = *door->getUserData<MarkerUserData>();
            const auto pos = door->getCoord();
            const auto size = mLocalMap->getSize();
            mLocalMap->setViewOffset(
                { size.width / 2 - pos.left - pos.width / 2, size.height / 2 - pos.top - pos.height / 2 });
            return true;
        }
        if ((!isVisible() || !mPlaces->getVisible()) && mEmbeddedMap != mGlobalMap)
            return false;
        if (!mPlaces->getItemCount())
            return false;
        const auto count = mPlaces->getItemCount();
        const auto current = mPlaces->getIndexSelected();
        const size_t next = current == MyGUI::ITEM_NONE ? (direction > 0 ? 1 : count - 1) % count
            : (current + (direction > 0 ? 1 : count - 1)) % count;
        mPlaces->setIndexSelected(next);
        selectMapPlace(mPlaces, next);
        if (mEmbeddedMap == mGlobalMap && mNativeAtlas)
            Log(Debug::Verbose) << "M9 native map selection index=" << next
                                << " name=" << mPlaces->getItemNameAt(next).asUTF8();
        return true;
    }

    MyGUI::Widget* MapWindow::objectiveTravelMarker() const
    {
        if (!globalView() || mGlobalQuestPins.mMarkers.empty())
            return nullptr;
        const auto& worlds = MWBase::Environment::get().getESMStore()->get<ESM4::World>();
        const auto& markers = mGlobalQuestPins.mMarkers;
        const auto goal = std::ranges::find_if(markers, [&](const auto& marker) {
            return MWWorld::resolveWorldspaceInheritance(worlds, marker.mSpace, ESM4::World::UseFlag_Map)
                == globalMapWorldspace();
        });
        if (goal == markers.end())
            return nullptr;
        // Only offer a discovered destination within one exterior cell of the objective.
        float closest = 4096.f * 4096.f;
        MyGUI::Widget* result = nullptr;
        for (const auto& entry : mNativeGlobalMapMarkers)
        {
            const auto distance = (entry.position - osg::Vec2f(goal->mPosition.x(),
                goal->mPosition.y())).length2();
            if (distance <= closest && entry.widget->getUserString("TravelEnabled") == "true")
            {
                closest = distance;
                result = entry.widget;
            }
        }
        return result;
    }

    void MapWindow::onQuestTravel(MyGUI::Widget*)
    {
        travelToMapSelection(false);
    }

    bool MapWindow::travelToMapSelection(bool repeat)
    {
        if ((!isVisible() || !mQuestTravelButton->getVisible()) && mEmbeddedMap != mGlobalMap)
            return false;
        auto* marker = mEmbeddedMap ? mapPageMarker() : mSelectedPlace;
        if (mEmbeddedMap && mSelectedPlace && !marker)
            return false;
        if (!marker)
            marker = objectiveTravelMarker();
        if (!marker)
            return false;
        if (!repeat)
        {
            mMapDragged = false;
            onNativeMarkerClicked(marker);
        }
        return true;
    }

    void MapWindow::onNativeMarkerClicked(MyGUI::Widget* sender)
    {
        if (mMapDragged)
            return;
        mTravelMarker = *sender->getUserData<ESM::FormId>();
        auto windows = MWBase::Environment::get().getWindowManager();
        if (sender->getUserString("TravelEnabled") != "true")
        {
            windows->messageBox("#{sNoFastTravelScriptBlock}");
            return;
        }
        auto* dialog = windows->getConfirmationDialog();
        const auto& world = *MWBase::Environment::get().getWorld();
        const auto* rules = presentationRules(world);
        const std::string name(sender->getUserString("Caption_TextOneLine"));
        dialog->askForConfirmation(rules && rules->mTravelPrompt ? rules->mTravelPrompt(world, name) : name,
            std::string(windows->getGameSettingString("sYes", {})),
            std::string(windows->getGameSettingString("sNo", {})));
        dialog->eventCancelClicked.clear();
        dialog->eventOkClicked.clear();
        dialog->eventOkClicked += MyGUI::newDelegate(this, &MapWindow::onTravelConfirmed);
    }

    void MapWindow::onTravelConfirmed()
    {
        auto& env = MWBase::Environment::get();
        auto& world = *env.getWorld();
        const auto* rules = MWWorld::travelRules(world);
        if (!rules)
            return;
        const auto reason = rules->mTravel(world, mTravelMarker);
        if (!reason)
            return;
        if (reason->empty())
        {
            env.getWindowManager()->exitCurrentGuiMode();
            const auto* ui = presentationRules(world);
            if (ui && ui->mAutosave && ui->mAutosave(SaveEvent::Travel))
                env.getStateManager()->requestAutosave(MWBase::StateManager::AutosaveSource::Travel);
        }
        else
            env.getWindowManager()->messageBox(std::string(*reason));
    }

    void MapWindow::addVisitedLocation(const std::string& name, int x, int y)
    {
        if (globalMapWorldspace() != mGlobalMapRender->getWorldspace())
            return;
        CellId cell;
        cell.first = x;
        cell.second = y;
        if (mMarkers.insert(cell).second)
        {
            const osg::Vec2f pos(static_cast<float>(x), static_cast<float>(y));
            MapMarkerType mapMarkerWidget = { pos, createMarker(name, pos.x(), pos.y(), 0) };
            mGlobalMapMarkers.emplace(mapMarkerWidget, std::vector<MapMarkerType>());

            const std::string markerName = name.substr(0, name.find(','));
            auto& entry = mGlobalMapMarkersByName[markerName];
            if (!entry.widget)
            {
                entry = { pos, entry.widget }; // update the coords

                entry.widget = createMarker(markerName, entry.position.x(), entry.position.y(), 1);
                mGlobalMapMarkers.emplace(entry, std::vector<MapMarkerType>{ entry });
            }
            else
            {
                auto it = mGlobalMapMarkers.find(entry);
                auto& marker = const_cast<MapMarkerType&>(it->first);
                auto& elements = it->second;
                elements.emplace_back(mapMarkerWidget);

                // we compute the barycenter of the entry elements => it will be the place on the world map for the
                // agregated widget
                marker.position = std::accumulate(elements.begin(), elements.end(), osg::Vec2f(0.f, 0.f),
                                      [](const auto& left, const auto& right) { return left + right.position; })
                    / float(elements.size());

                marker.widget->setCoord(
                    createMarkerCoords(marker.position.x(), marker.position.y(), static_cast<float>(elements.size())));
                marker.widget->setVisible(marker.widget->getHeight() >= 6);
            }
        }
    }

    void MapWindow::cellExplored(int x, int y)
    {
        mGlobalMapRender->cleanupCameras();
        if (globalMapWorldspace() != mGlobalMapRender->getWorldspace())
            return;
        mGlobalMapRender->exploreCell(x, y, mLocalMapRender->getMapTexture(x, y));
    }

    void MapWindow::onFrame(float dt)
    {
        LocalMapBase::onFrame(dt);
        updateGlobalQuestMarkers();
        if (mEmbeddedMap)
        {
            updateMapWaypoint();
            return;
        }
        NoDrop::onFrame(dt);
        const bool showTools = mNativeAtlas && globalView() && isVisible()
            && MWBase::Environment::get().getWindowManager()->getMode() != GM_None;
        if (mAtlasToolbar->getVisible() != showTools)
        {
            auto area = mLocalMap->getCoord();
            if (showTools)
            {
                area.top += mAtlasToolbar->getHeight();
                area.height = std::max(1, area.height - mAtlasToolbar->getHeight() - mAtlasFooter->getHeight());
            }
            mGlobalMap->setCoord(area);
        }
        mAtlasToolbar->setVisible(showTools);
        mAtlasFooter->setVisible(showTools);
        mPlaces->setVisible(showTools);
        auto* destination = globalView() && mSelectedPlace ? mSelectedPlace
            : (isVisible() && mQuestObjectiveButton->getVisible() ? objectiveTravelMarker() : nullptr);
        mQuestTravelButton->setVisible(destination != nullptr);
        if (destination)
            mQuestTravelButton->setUserString("Caption_TextOneLine",
                "Fast travel to " + std::string(destination->getUserString("Caption_TextOneLine")));
    }

    void MapWindow::setQuestObjective(const std::optional<MWWorld::QuestObjective>& objective)
    {
        mQuestObjectiveButton->setVisible(objective && isVisible()
            && MWBase::Environment::get().getWindowManager()->getMode() != GM_None);
        if (objective)
            mQuestObjectiveButton->setUserString("Caption_Text",
                objective->mText.empty() ? objective->mTitle : objective->mText);
        const auto* active = objective ? &*objective : nullptr;
        mGlobalQuestPins.assign(*mGlobalMap, active, QuestMap::World);
        setLocalQuestMarkers(active);
        updateGlobalQuestMarkers();

        const bool hasPins = !mGlobalQuestPins.mMarkers.empty() || !mLocalQuestPins.mMarkers.empty();
        const std::string action = hasPins ? "#{Interface:ShowObjective}" : "";
        if (Settings::gui().mControllerMenus && mControllerButtons.mA != action)
        {
            mControllerButtons.mA = action;
            MWBase::Environment::get().getWindowManager()->updateControllerButtonsOverlay();
        }
    }

    void MapWindow::updateGlobalQuestMarkers()
    {
        if (mGlobalQuestPins.mMarkers.empty())
            return;
        const auto& worlds = MWBase::Environment::get().getESMStore()->get<ESM4::World>();
        const auto canvas = mGlobalMap->getCanvasSize();
        for (std::size_t i = 0; i < mGlobalQuestPins.mMarkers.size(); ++i)
        {
            auto* pin = mGlobalQuestPins.mWidgets[i];
            const auto& marker = mGlobalQuestPins.mMarkers[i];
            if ((!mNativeAtlas && !mGlobalMapTexture)
                || MWWorld::resolveWorldspaceInheritance(worlds, marker.mSpace, ESM4::World::UseFlag_Map)
                    != globalMapWorldspace())
            {
                pin->setVisible(false);
                continue;
            }
            float x, y;
            worldPosToGlobalMapImageSpace(marker.mPosition.x(), marker.mPosition.y(), x, y);
            pin->setCoord(mapFlagBounds({ static_cast<int>(x), static_cast<int>(y) }));
            pin->setVisible(x >= 0 && y >= 0 && x < canvas.width && y < canvas.height);
        }
    }

    void MapWindow::onShowQuestObjective(MyGUI::Widget*)
    {
        mSelectedPlace = nullptr;
        mPlaces->setIndexSelected(MyGUI::ITEM_NONE);
        mPlaces->setCaptionWithReplacing("#{Interface:FindMapPlace}");
        ensureGlobalMapLoaded();
        updateGlobalQuestMarkers();
        updateLocalQuestMarkers();
        const auto* local = mLocalQuestPins.firstVisible();
        const auto* global = mGlobalQuestPins.firstVisible();
        const bool useGlobal = global && (!local || !mActiveCell || mActiveCell->isExterior());
        const auto* pin = useGlobal ? global : local;
        if (!pin)
            return;
        if (globalView() != useGlobal)
            onWorldButtonClicked(mButton);
        auto* map = useGlobal ? mGlobalMap : mLocalMap;
        const auto position = mapFlagTip(pin->getCoord());
        const auto view = map->getSize();
        map->setViewOffset({ view.width / 2 - position.left, view.height / 2 - position.top });
        mNeedDoorMarkersUpdate = true;
    }

    void MapWindow::setGlobalMapMarkerTooltip(MyGUI::Widget* markerWidget, int x, int y)
    {
        ESM::RefId cellRefId = ESM::RefId::esm3ExteriorCell(x, y);
        CustomMarkerCollection::RangeType markers = mCustomMarkers.getMarkers(cellRefId);
        std::vector<std::string> destNotes;
        for (CustomMarkerCollection::ContainerType::const_iterator it = markers.first; it != markers.second; ++it)
            destNotes.push_back(it->second.mNote);

        if (!destNotes.empty())
        {
            MarkerUserData data(nullptr);
            std::swap(data.notes, destNotes);
            data.caption = markerWidget->getUserString("Caption_TextOneLine");
            markerWidget->setUserData(data);
            markerWidget->setUserString("ToolTipType", "MapMarker");
        }
        else
        {
            markerWidget->setUserString("ToolTipType", "Layout");
        }
    }

    float MapWindow::getMarkerSize(size_t agregatedWeight) const
    {
        float markerSize = 12.f * mGlobalMapZoom;
        if (mGlobalMapZoom < 1)
            return static_cast<float>(markerSize * std::sqrt(agregatedWeight)); // we want to see agregated object
        return agregatedWeight ? 0 : markerSize; // we want to see only original markers (i.e. non agregated)
    }

    MyGUI::IntSize MapWindow::globalMapSize() const
    {
        if (mNativeAtlas)
            return { static_cast<int>(mNativeAtlas->mMap.width), mNativeMapHeight };
        return { static_cast<int>(mGlobalMapRender->getWidth()), static_cast<int>(mGlobalMapRender->getHeight()) };
    }

    void MapWindow::resizeGlobalMap()
    {
        const auto size = globalMapSize();
        int width = static_cast<int>(size.width * mGlobalMapZoom);
        int height = static_cast<int>(size.height * mGlobalMapZoom);
        mGlobalMap->setCanvasSize(width, height);
        mGlobalMapImage->setSize(width, height);
    }

    void MapWindow::worldPosToGlobalMapImageSpace(float x, float y, float& imageX, float& imageY) const
    {
        if (mNativeAtlas)
        {
            const auto pos = projectWorldMap(mNativeAtlas->mMap, x, y);
            imageX = pos.x();
            imageY = pos.y();
        }
        else
            mGlobalMapRender->worldPosToImageSpace(x, y, imageX, imageY);
        imageX *= mGlobalMapZoom;
        imageY *= mGlobalMapZoom;
    }

    void MapWindow::updateCustomMarkers()
    {
        LocalMapBase::updateCustomMarkers();

        for (auto& [widgetPair, ignore] : mGlobalMapMarkers)
            setGlobalMapMarkerTooltip(widgetPair.widget, static_cast<int>(widgetPair.position.x()),
                static_cast<int>(widgetPair.position.y()));
    }

    void MapWindow::onDragStart(MyGUI::Widget* sender, int left, int top, MyGUI::MouseButton id)
    {
        // A destination takes precedence over placing a waypoint with Shift.
        if (mEmbeddedMap && (id == MyGUI::MouseButton::Right
                || (id == MyGUI::MouseButton::Left && MyGUI::InputManager::getInstance().isShiftPressed()
                    && !sender->isUserString("TravelEnabled"))))
        {
            mMapDragged = true;
            return chooseMapPoint(MyGUI::IntPoint(left, top));
        }
        if (id != MyGUI::MouseButton::Left)
            return;
        mDragStartPos = mLastDragPos = MyGUI::IntPoint(left, top);
        mMapDragged = false;
    }

    void MapWindow::onMouseDrag(MyGUI::Widget* /*sender*/, int left, int top, MyGUI::MouseButton id)
    {
        if (id != MyGUI::MouseButton::Left)
            return;

        mMapDragged |= std::abs(left - mDragStartPos.left) > 3 || std::abs(top - mDragStartPos.top) > 3;
        MyGUI::IntPoint diff = MyGUI::IntPoint(left, top) - mLastDragPos;

        if (!globalView())
        {
            mCenterLocalPlayer = false;
            mNeedDoorMarkersUpdate = true;
            mLocalMap->setViewOffset(mLocalMap->getViewOffset() + diff);
        }
        else
            mGlobalMap->setViewOffset(mGlobalMap->getViewOffset() + diff);

        mLastDragPos = MyGUI::IntPoint(left, top);
    }

    void MapWindow::onWorldButtonClicked(MyGUI::Widget* /*sender*/)
    {
        const bool global = !globalView();

        Settings::map().mGlobal.set(global);

        mGlobalMap->setVisible(global);
        mLocalMap->setVisible(!global);

        mButton->setCaptionWithReplacing(global ? "#{Interface:Local}" : "#{Interface:World}");
        mControllerButtons.mX = global ? "#{Interface:Local}" : "#{Interface:World}";
        MWBase::Environment::get().getWindowManager()->updateControllerButtonsOverlay();
    }

    void MapWindow::onPinToggled()
    {
        Settings::windows().mMapPin.set(mPinned);

        MWBase::Environment::get().getWindowManager()->setMinimapVisibility(!mPinned);
    }

    void MapWindow::onTitleDoubleClicked()
    {
        if (Settings::gui().mControllerMenus)
            return;
        else if (MyGUI::InputManager::getInstance().isShiftPressed())
            MWBase::Environment::get().getWindowManager()->toggleMaximized(this);
        else if (!mPinned)
            MWBase::Environment::get().getWindowManager()->toggleVisible(GW_Map);
    }

    bool MapWindow::globalView() const
    {
        return mEmbeddedMap ? mEmbeddedMap == mGlobalMap : Settings::map().mGlobal;
    }

    void MapWindow::chooseMapPoint(std::optional<MyGUI::IntPoint> position)
    {
        if (!mEmbeddedMap || !mActiveCell || !mWaypointHandler)
            return;
        const auto origin = mEmbeddedMap->getAbsolutePosition();
        const auto click = position.value_or(origin + MyGUI::IntPoint(mEmbeddedMap->getWidth() / 2,
            mEmbeddedMap->getHeight() / 2));
        const auto pos = click - origin - mEmbeddedMap->getViewOffset();
        const auto size = mEmbeddedMap->getCanvasSize();
        if (pos.left < 0 || pos.top < 0 || pos.left >= size.width || pos.top >= size.height)
            return;
        if (mEmbeddedMap == mLocalMap)
        {
            auto point = localMapPoint(click);
            point.mCell = mActiveCell->getWorldSpace();
            mWaypointHandler(point);
        }
        else if (mNativeAtlas && mGlobalMapZoom > 0)
        {
            const auto point = unprojectWorldMap(mNativeAtlas->mMap,
                pos.left / mGlobalMapZoom, pos.top / mGlobalMapZoom);
            if (point)
                mWaypointHandler({ point->x(), point->y(), globalMapWorldspace(), {} });
        }
    }

    void MapWindow::updateMapWaypoint()
    {
        if (!mWaypointPin)
            return;
        mWaypointPin->setVisible(false);
        if (!mActiveCell)
            return;
        const bool local = mEmbeddedMap == mLocalMap;
        const auto* pin = mCustomMarkers.waypointIn(local ? mActiveCell->getWorldSpace() : globalMapWorldspace());
        if (!pin)
            return;
        if (local)
        {
            MarkerUserData data(mLocalMapRender);
            mWaypointPin->setCoord(mapFlagBounds(getMarkerPosition(pin->mWorldX, pin->mWorldY, data)));
        }
        else
        {
            float x, y;
            worldPosToGlobalMapImageSpace(pin->mWorldX, pin->mWorldY, x, y);
            const auto canvas = mGlobalMap->getCanvasSize();
            if (!(x >= 0 && y >= 0 && x < canvas.width && y < canvas.height))
                return;
            mWaypointPin->setCoord(mapFlagBounds({ static_cast<int>(x), static_cast<int>(y) }));
        }
        mWaypointPin->setVisible(true);
    }

    void MapWindow::setAtlasScale(float scale, float zoom)
    {
        if (!mNativeAtlas || mAtlasScale == scale || scale <= 0 || zoom <= 0)
            return;
        // WRLD describes the map at 100% in menu coordinates.
        // Both maps start at the XML zoom. Preserve their independent
        // magnifications when the UI is resized.
        const float relative = mAtlasScale > 0 ? mGlobalMapZoom / mAtlasScale : zoom / 100.f;
        const float local = mAtlasScale > 0 ? mLocalMapZoom / mAtlasScale : zoom / 100.f;
        mAtlasScale = scale;
        mGlobalMapZoom = std::min(4.f, relative * scale);
        mLocalMapZoom = std::min(4.f, local * scale);
        for (const auto* markers : { &mInteriorDoorMarkerWidgets, &mExteriorDoorMarkerWidgets, &mDoorMarkersToRecycle })
            for (auto* marker : *markers)
                sizeDoorIcon(*marker, scale);
        const int size = std::max(1, static_cast<int>(std::round(64 * scale)));
        mPlayerArrowLocal->setSize(size, size);
        mPlayerArrowLocal->getSubWidgetMain()->castType<MyGUI::RotatingSkin>()->setCenter(arrowCenter(*mPlayerArrowLocal));
        mPlayerArrowGlobal->setSize(size, size);
        setGlobalMapPlayerDir(mLastDirectionX, mLastDirectionY);
        if (mActiveCell)
        {
            updateLocalMap();
            updateGlobalMap();
            centerView();
        }
    }

    void MapWindow::showMapPage(MyGUI::Widget& parent, bool global, const MyGUI::IntCoord& bounds,
        const std::string& pinTexture, const MyGUI::Colour& pinColour, WaypointHandler onPoint)
    {
        auto* map = global ? mGlobalMap : mLocalMap;
        if (mEmbeddedMap == map)
        {
            map->setCoord(bounds);
            return;
        }
        closeMapPage();
        mMapParent = map->getParent();
        mOriginalBounds = map->getCoord();
        mEmbeddedMap = map;
        // Refresh inherited visibility after moving a child out of the
        // hidden map window. A visible child can otherwise stay culled.
        map->setVisible(false);
        map->attachToWidget(&parent);
        map->setAlign(MyGUI::Align::Default);
        map->setCoord(bounds);
        map->setVisible(true);
        mWaypointHandler = std::move(onPoint);
        mWaypointPin = map->createWidget<MyGUI::ImageBox>("ImageBox", {}, MyGUI::Align::Default);
        mWaypointPin->setNeedMouseFocus(false);
        mWaypointPin->setDepth(global ? int(Global_CompassLayer) : int(Local_MarkerAboveFogLayer));
        mWaypointPin->setImageTexture(pinTexture);
        mWaypointPin->setColour(pinColour);
        mWaypointPin->setVisible(false);
        if (!global && mActiveCell && mActiveCell->isExterior())
        {
            for (auto* widget : mExteriorDoorMarkerWidgets)
            {
                widget->setVisible(false);
                mDoorMarkersToRecycle.push_back(widget);
            }
            mExteriorDoorMarkerWidgets.clear();
            mExteriorDoorsByCell.clear();
        }
        onOpen();
        mNeedDoorMarkersUpdate = true;
        centerView();
    }

    void MapWindow::closeMapPage()
    {
        if (!mEmbeddedMap)
            return;
        auto* map = mEmbeddedMap;
        mEmbeddedMap = nullptr;
        mInteriorMapPosition.reset();
        mSelectedDoor.reset();
        mWaypointHandler = {};
        MyGUI::Gui::getInstance().destroyWidget(mWaypointPin);
        mWaypointPin = nullptr;
        map->setVisible(false);
        map->attachToWidget(mMapParent);
        map->setCoord(mOriginalBounds);
        map->setAlign(MyGUI::Align::Stretch);
        mMapParent = nullptr;
        mLocalMap->setVisible(!globalView());
        mGlobalMap->setVisible(globalView());
    }

    void MapWindow::centerMapPage(bool objective)
    {
        if (!mEmbeddedMap)
            return;
        mSelectedDoor.reset();
        updateGlobalQuestMarkers();
        updateLocalQuestMarkers();
        const auto* pin = (globalView() ? mGlobalQuestPins : mLocalQuestPins).firstVisible();
        if (!objective || !pin)
            return centerView();
        mCenterLocalPlayer = false;
        const auto pos = mapFlagTip(pin->getCoord());
        const auto size = mEmbeddedMap->getSize();
        mEmbeddedMap->setViewOffset({ size.width / 2 - pos.left, size.height / 2 - pos.top });
        mNeedDoorMarkersUpdate = true;
    }

    MarkerWidget* MapWindow::selectedMapDoor() const
    {
        if (!mSelectedDoor || !mActiveCell)
            return nullptr;
        // Fog updates recycle widgets, so remember map coordinates instead of a widget pointer.
        const auto& doors = mActiveCell->isExterior() ? mExteriorDoorMarkerWidgets : mInteriorDoorMarkerWidgets;
        for (auto* door : doors)
        {
            const auto* data = door->getUserData<MarkerUserData>();
            if (data->cellX == mSelectedDoor->cellX && data->cellY == mSelectedDoor->cellY
                && data->nX == mSelectedDoor->nX && data->nY == mSelectedDoor->nY)
                return door;
        }
        return nullptr;
    }

    MyGUI::Widget* MapWindow::mapPageMarker() const
    {
        if (!mEmbeddedMap)
            return nullptr;
        auto* mouse = MWBase::Environment::get().getWindowManager()->getCursorVisible()
            ? MyGUI::InputManager::getInstance().getMouseFocusWidget() : nullptr;
        auto* marker = mouse && mouse->isUserString("TravelEnabled") ? mouse : mSelectedPlace;
        if (mEmbeddedMap == mLocalMap)
        {
            marker = mouse && mouse->isUserString("Caption_TextOneLine") ? mouse : selectedMapDoor();
            auto* data = marker ? marker->getUserData<MarkerUserData>(false) : nullptr;
            if (!data || !data->isPositionExplored())
                return nullptr;
        }
        if (!marker)
            return nullptr;
        // The keyboard or gamepad selection survives a pan. Its caption and
        // travel action belong to the map only while the marker is in view.
        const auto pos = marker->getAbsoluteCoord();
        if (!mEmbeddedMap->getAbsoluteCoord().inside({ pos.left + pos.width / 2, pos.top + pos.height / 2 }))
            return nullptr;
        return marker;
    }

    void MapWindow::onOpen()
    {
        // An interior loaded directly from a save has not selected an exterior atlas yet.
        if (!mHaveExteriorAtlas && mActiveCell && !mActiveCell->isExterior() && globalMapWorldspace() == mGlobalMapRender->getWorldspace())
        {
            if (const auto* world = MWBase::Environment::get().getWorldOrNull())
                if (const auto* rules = MWWorld::travelRules(*world))
                    if (const auto id = rules->mInteriorAtlas(*world))
                        selectNativeAtlas(*id);
        }
        ensureGlobalMapLoaded();
        if (mNativeAtlas && mEmbeddedMap == mGlobalMap && mActiveCell && !mActiveCell->isExterior())
        {
            // Keep the displayed anchor local to this page. The player's
            // last actual exterior is also used by travel and jail scripts.
            const auto& world = *MWBase::Environment::get().getWorld();
            if (const auto* rules = MWWorld::travelRules(world))
                mInteriorMapPosition = rules->mInteriorMapPosition(world, mActiveCell->getId(), globalMapWorldspace());
            updateGlobalMap();
        }
        if (ESM::isEsm4Ext(globalMapWorldspace()))
            createNativeMapMarkers();
        globalMapUpdatePlayer();
    }

    void MapWindow::globalMapUpdatePlayer()
    {
        // For interiors, position is set by WindowManager via setGlobalMapPlayerPosition
        if (MWBase::Environment::get().getWorld()->isCellExterior())
        {
            osg::Vec3f pos = MWBase::Environment::get().getWorld()->getPlayerPtr().getRefData().getPosition().asVec3();
            setGlobalMapPlayerPosition(pos.x(), pos.y());
        }
    }

    void MapWindow::notifyPlayerUpdate()
    {
        globalMapUpdatePlayer();

        setGlobalMapPlayerDir(mLastDirectionX, mLastDirectionY);
    }

    void MapWindow::centerView()
    {
        mCenterLocalPlayer = mEmbeddedMap == mLocalMap;
        LocalMapBase::centerView();
        // set the view offset so that player is in the center
        MyGUI::IntSize viewsize = mGlobalMap->getSize();
        MyGUI::IntPoint pos = mPlayerArrowGlobal->getPosition() + arrowCenter(*mPlayerArrowGlobal);
        MyGUI::IntPoint viewoffs(
            static_cast<int>(viewsize.width * 0.5f - pos.left), static_cast<int>(viewsize.height * 0.5f - pos.top));
        mGlobalMap->setViewOffset(viewoffs);
    }

    void MapWindow::setGlobalMapPlayerPosition(float worldX, float worldY)
    {
        float x, y;
        worldPosToGlobalMapImageSpace(worldX, worldY, x, y);
        mPlayerArrowGlobal->setPosition(MyGUI::IntPoint(static_cast<int>(x) - mPlayerArrowGlobal->getWidth() / 2,
            static_cast<int>(y) - mPlayerArrowGlobal->getHeight() / 2));
    }

    void MapWindow::setGlobalMapPlayerDir(const float x, const float y)
    {
        MyGUI::ISubWidget* main = mPlayerArrowGlobal->getSubWidgetMain();
        MyGUI::RotatingSkin* rotatingSubskin = main->castType<MyGUI::RotatingSkin>();
        rotatingSubskin->setCenter(arrowCenter(*mPlayerArrowGlobal));
        float angle = std::atan2(x, y);
        rotatingSubskin->setAngle(angle);
    }

    void MapWindow::ensureGlobalMapLoaded()
    {
        if (!mNativeAtlas && !mGlobalMapTexture.get())
        {
            // The generated unexplored map and explored map RTT images are Y-up so the UVs are inverted
            // The unexplored map isn't saved so we *could* consider generating it the "right" way
            // but mixing conventions for map images could make things confusing
            mGlobalMapTexture = std::make_unique<MyGUIPlatform::OSGTexture>(mGlobalMapRender->getBaseTexture());
            mGlobalMapImage->setRenderItemTexture(mGlobalMapTexture.get());
            mGlobalMapImage->getSubWidgetMain()->_setUVSet(MyGUI::FloatRect(0.f, 1.f, 1.f, 0.f));

            mGlobalMapOverlayTexture
                = std::make_unique<MyGUIPlatform::OSGTexture>(mGlobalMapRender->getOverlayTexture());
            mGlobalMapOverlay->setRenderItemTexture(mGlobalMapOverlayTexture.get());
            mGlobalMapOverlay->getSubWidgetMain()->_setUVSet(MyGUI::FloatRect(0.f, 1.f, 1.f, 0.f));

            // Redraw children in proper order
            mGlobalMap->getParent()->_updateChilds();
        }
    }

    void MapWindow::clear()
    {
        mAtlasScale = 0.f;
        mInteriorMapPosition.reset();
        setQuestObjective(std::nullopt);
        mMarkers.clear();

        mGlobalMapRender->clear();
        mActiveCell = nullptr;
        mInteriorFullGrid.reset();
        mHavePlayerMapPosition = false;

        for (auto& widgetPair : mGlobalMapMarkers)
            MyGUI::Gui::getInstance().destroyWidget(widgetPair.first.widget);
        mGlobalMapMarkers.clear();
        mGlobalMapMarkersByName.clear();
        selectNativeAtlas(mGlobalMapRender->getWorldspace());
        mHaveExteriorAtlas = false;
    }

    void MapWindow::write(ESM::ESMWriter& writer, Loading::Listener& progress)
    {
        ESM::GlobalMap map;
        mGlobalMapRender->write(map);

        map.mMarkers = mMarkers;
        if (mNativeAtlas)
        {
            const auto& worlds = MWBase::Environment::get().getESMStore()->get<ESM4::World>();
            if (const auto key = worlds.findFormKey(ESM::RefId(mNativeAtlas->mId)))
                map.mAtlas = key->serialize();
        }

        writer.startRecord(ESM::REC_GMAP);
        map.save(writer);
        writer.endRecord(ESM::REC_GMAP);
    }

    std::function<void()> MapWindow::prepareGlobalMap(const ESM::GlobalMap& map)
    {
        auto image = MWRender::GlobalMap::prepareRead(map);
        ESM::RefId atlas;
        if (!map.mAtlas.empty())
        {
            const auto key = ESM::FormKey::deserialize(map.mAtlas);
            const auto* world = MWBase::Environment::get().getESMStore()->search<ESM4::World>(key);
            if (!world || (world->mFlags & ESM4::Rec_Deleted) || world->mMapFile.empty() || !hasWorldMapBounds(world->mMap))
                throw std::invalid_argument("Saved exterior atlas no longer resolves");
            atlas = ESM::RefId(world->mId);
        }
        return [this, map, image, atlas] {
            if (!atlas.empty())
            {
                selectNativeAtlas(atlas);
                mHaveExteriorAtlas = globalMapWorldspace() == atlas;
            }
            mGlobalMapRender->read(map, image);
            for (const auto& cellId : map.mMarkers)
            {
                const auto* cell = MWBase::Environment::get().getESMStore()->get<ESM::Cell>().search(
                    cellId.first, cellId.second);
                if (cell && !cell->mName.empty())
                    addVisitedLocation(cell->mName, cellId.first, cellId.second);
            }
        };
    }

    void MapWindow::readRecord(ESM::ESMReader& reader, uint32_t type)
    {
        if (type == ESM::REC_GMAP)
        {
            ESM::GlobalMap map;
            map.load(reader);

            prepareGlobalMap(map)();
        }
    }

    void MapWindow::setAlpha(float alpha)
    {
        NoDrop::setAlpha(alpha);
        if (mEmbeddedMap)
            return;
        // can't allow showing map with partial transparency, as the fog of war will also go transparent
        // and reveal parts of the map you shouldn't be able to see
        mLocalMap->setVisible(!mGlobalMap->getVisible() && alpha == 1);
    }

    void MapWindow::customMarkerCreated(MyGUI::Widget* marker)
    {
        marker->eventMouseDrag += MyGUI::newDelegate(this, &MapWindow::onMouseDrag);
        marker->eventMouseButtonPressed += MyGUI::newDelegate(this, &MapWindow::onDragStart);
        marker->eventMouseButtonDoubleClick += MyGUI::newDelegate(this, &MapWindow::onCustomMarkerDoubleClicked);
        if (Settings::map().mAllowZooming)
            marker->eventMouseWheel += MyGUI::newDelegate(this, &MapWindow::onMapZoomed);
    }

    void MapWindow::doorMarkerCreated(MyGUI::Widget* marker)
    {
        if (mAtlasScale > 0)
            sizeDoorIcon(*marker, mAtlasScale);
        marker->eventMouseDrag += MyGUI::newDelegate(this, &MapWindow::onMouseDrag);
        marker->eventMouseButtonPressed += MyGUI::newDelegate(this, &MapWindow::onDragStart);
        marker->eventMouseWheel += MyGUI::newDelegate(this, &MapWindow::onMapZoomed);
    }

    void MapWindow::asyncPrepareSaveMap()
    {
        mGlobalMapRender->asyncWritePng();
    }

    bool MapWindow::onControllerButtonEvent(const SDL_ControllerButtonEvent& arg)
    {
        if (arg.button == SDL_CONTROLLER_BUTTON_B)
            MWBase::Environment::get().getWindowManager()->exitCurrentGuiMode();
        else if (arg.button == SDL_CONTROLLER_BUTTON_A && !mControllerButtons.mA.empty())
            onShowQuestObjective(mQuestObjectiveButton);
        else if (arg.button == SDL_CONTROLLER_BUTTON_X)
        {
            onWorldButtonClicked(mButton);
            MWBase::Environment::get().getWindowManager()->playSound(ESM::RefId::stringRefId("Menu Click"));
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_Y)
        {
            centerView();
            MWBase::Environment::get().getWindowManager()->playSound(ESM::RefId::stringRefId("Menu Click"));
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_UP)
            shiftMap(0, 100);
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN)
            shiftMap(0, -100);
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT)
            shiftMap(100, 0);
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)
            shiftMap(-100, 0);

        return true;
    }

    void MapWindow::shiftMap(int dx, int dy)
    {
        if (dx == 0 && dy == 0)
            return;

        if (!globalView())
        {
            mCenterLocalPlayer = false;
            mNeedDoorMarkersUpdate = true;
            mLocalMap->setViewOffset(
                MyGUI::IntPoint(mLocalMap->getViewOffset().left + dx, mLocalMap->getViewOffset().top + dy));
        }
        else
        {
            mGlobalMap->setViewOffset(
                MyGUI::IntPoint(mGlobalMap->getViewOffset().left + dx, mGlobalMap->getViewOffset().top + dy));
        }
    }

    void MapWindow::setActiveControllerWindow(bool active)
    {
        MWBase::WindowManager* winMgr = MWBase::Environment::get().getWindowManager();
        if (winMgr->getMode() == MWGui::GM_Inventory)
        {
            // Fill the screen, or limit to a certain size on large screens. Size chosen to
            // show the entire local map without scrolling.
            MyGUI::IntSize viewSize = MyGUI::RenderManager::getInstance().getViewSize();
            MyGUI::IntSize canvasSize = mLocalMap->getCanvasSize();
            MyGUI::IntSize borderSize = mMainWidget->getSize() - mMainWidget->getClientWidget()->getSize();

            int width = std::min(viewSize.width, canvasSize.width + borderSize.width);
            int height = std::min(winMgr->getControllerMenuHeight(), canvasSize.height + borderSize.height);
            int x = (viewSize.width - width) / 2;
            int y = (viewSize.height - height) / 2;

            MyGUI::Window* window = mMainWidget->castType<MyGUI::Window>();
            window->setCoord(x, active ? y : viewSize.height + 1, width, height);
        }

        WindowBase::setActiveControllerWindow(active);
    }

    // -------------------------------------------------------------------

    EditNoteDialog::EditNoteDialog()
        : WindowModal("openmw_edit_note.layout")
    {
        getWidget(mOkButton, "OkButton");
        getWidget(mCancelButton, "CancelButton");
        getWidget(mDeleteButton, "DeleteButton");
        getWidget(mTextEdit, "TextEdit");

        mCancelButton->eventMouseButtonClick += MyGUI::newDelegate(this, &EditNoteDialog::onCancelButtonClicked);
        mOkButton->eventMouseButtonClick += MyGUI::newDelegate(this, &EditNoteDialog::onOkButtonClicked);
        mDeleteButton->eventMouseButtonClick += MyGUI::newDelegate(this, &EditNoteDialog::onDeleteButtonClicked);

        if (Settings::gui().mControllerMenus)
        {
            mControllerButtons.mA = "#{Interface:OK}";
            mControllerButtons.mB = "#{Interface:Cancel}";
        }
    }

    void EditNoteDialog::showDeleteButton(bool show)
    {
        mDeleteButton->setVisible(show);
    }

    bool EditNoteDialog::getDeleteButtonShown()
    {
        return mDeleteButton->getVisible();
    }

    void EditNoteDialog::setText(const std::string& text)
    {
        mTextEdit->setCaption(MyGUI::TextIterator::toTagsString(text));
    }

    std::string EditNoteDialog::getText()
    {
        return MyGUI::TextIterator::getOnlyText(mTextEdit->getCaption());
    }

    void EditNoteDialog::onOpen()
    {
        WindowModal::onOpen();
        center();
        MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mTextEdit);

        if (Settings::gui().mControllerMenus)
        {
            mControllerFocus = getDeleteButtonShown() ? 1 : 0;
            mOkButton->setStateSelected(true);
            mCancelButton->setStateSelected(false);
        }
    }

    void EditNoteDialog::onCancelButtonClicked(MyGUI::Widget* /*sender*/)
    {
        setVisible(false);
    }

    void EditNoteDialog::onOkButtonClicked(MyGUI::Widget* /*sender*/)
    {
        eventOkClicked();
    }

    void EditNoteDialog::onDeleteButtonClicked(MyGUI::Widget* /*sender*/)
    {
        eventDeleteClicked();
    }

    ControllerButtons* EditNoteDialog::getControllerButtons()
    {
        if (getDeleteButtonShown())
            mControllerButtons.mX = "#{Interface:Delete}";
        else
            mControllerButtons.mX.clear();
        return &mControllerButtons;
    }

    bool EditNoteDialog::onControllerButtonEvent(const SDL_ControllerButtonEvent& arg)
    {
        if (arg.button == SDL_CONTROLLER_BUTTON_A)
        {
            if (getDeleteButtonShown())
            {
                if (mControllerFocus == 0)
                    onDeleteButtonClicked(mDeleteButton);
                else if (mControllerFocus == 1)
                    onOkButtonClicked(mOkButton);
                else
                    onCancelButtonClicked(mCancelButton);
            }
            else
            {
                if (mControllerFocus == 0)
                    onOkButtonClicked(mOkButton);
                else
                    onCancelButtonClicked(mCancelButton);
            }
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_B)
        {
            onCancelButtonClicked(mCancelButton);
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_X)
        {
            if (getDeleteButtonShown())
                onDeleteButtonClicked(mDeleteButton);
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT)
        {
            if (getDeleteButtonShown())
            {
                mControllerFocus = wrap(mControllerFocus, 3, -1);
                mDeleteButton->setStateSelected(mControllerFocus == 0);
                mOkButton->setStateSelected(mControllerFocus == 1);
                mCancelButton->setStateSelected(mControllerFocus == 2);
            }
            else
            {
                mControllerFocus = 0;
                mOkButton->setStateSelected(mControllerFocus == 0);
                mCancelButton->setStateSelected(mControllerFocus == 1);
            }
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)
        {
            if (getDeleteButtonShown())
            {
                mControllerFocus = wrap(mControllerFocus, 3, 1);
                mDeleteButton->setStateSelected(mControllerFocus == 0);
                mOkButton->setStateSelected(mControllerFocus == 1);
                mCancelButton->setStateSelected(mControllerFocus == 2);
            }
            else
            {
                mControllerFocus = 1;
                mOkButton->setStateSelected(mControllerFocus == 0);
                mCancelButton->setStateSelected(mControllerFocus == 1);
            }
        }

        return true;
    }

    bool LocalMapBase::MarkerUserData::isPositionExplored() const
    {
        if (!mLocalMapRender)
            return true;
        return mLocalMapRender->isPositionExplored(nX, nY, cellX, cellY);
    }

}
