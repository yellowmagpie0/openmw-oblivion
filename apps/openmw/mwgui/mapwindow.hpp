#ifndef MWGUI_MAPWINDOW_H
#define MWGUI_MAPWINDOW_H

#include <cstdint>
#include <memory>
#include <functional>
#include <optional>
#include <vector>

#include <osg/Vec2f>
#include <osg/Vec2d>

#include <MyGUI_ITexture.h>
#include <MyGUI_ComboBox.h>

#include "windowpinnablebase.hpp"
#include "../mwworld/questobjective.hpp"

#include <components/esm3/custommarkerstate.hpp>
#include <components/misc/constants.hpp>

namespace ESM4 { struct World; }
namespace osg { class Texture2D; }

namespace MWRender
{
    class GlobalMap;
    class LocalMap;
    struct LocalMapDepth;
}

namespace ESM
{
    class ESMReader;
    class ESMWriter;
    struct GlobalMap;
}

namespace MWWorld
{
    class Cell;
    class CellStore;
}

namespace Loading
{
    class Listener;
}

namespace SceneUtil
{
    class WorkQueue;
}

namespace MWGui
{
    class MarkerWidget;
    enum class QuestMap;

    class CustomMarkerCollection
    {
    public:
        void addMarker(const ESM::CustomMarker& marker, bool triggerEvent = true);
        void deleteMarker(const ESM::CustomMarker& marker);
        void updateMarker(const ESM::CustomMarker& marker, const std::string& newNote);
        // A single pin in a form-ID worldspace (or interior). Stored in the
        // existing MARK stream independently of named cell notes.
        const ESM::CustomMarker* waypoint() const;
        const ESM::CustomMarker* waypointIn(ESM::RefId space) const;
        void setWaypoint(const std::optional<ESM::CustomMarker>& marker);

        void clear();

        size_t size() const;

        typedef std::multimap<ESM::RefId, ESM::CustomMarker> ContainerType;

        typedef std::pair<ContainerType::const_iterator, ContainerType::const_iterator> RangeType;

        ContainerType::const_iterator begin() const;
        ContainerType::const_iterator end() const;

        RangeType getMarkers(const ESM::RefId& cellId) const;

        typedef MyGUI::delegates::MultiDelegate<> EventHandle_Void;
        EventHandle_Void eventMarkersChanged;

    private:
        ContainerType mMarkers;
    };

    class LocalMapBase
    {
    public:
        LocalMapBase(CustomMarkerCollection& markers, MWRender::LocalMap* localMapRender, bool fogOfWarEnabled);
        virtual ~LocalMapBase();

        // A menu can composite exploration into the map itself, allowing
        // unexplored areas to show the paper behind the scroll view.
        using TileRenderer = std::function<std::unique_ptr<MyGUI::ITexture>(
            osg::Texture2D& scene, osg::Texture2D* fog, const MWRender::LocalMapDepth* depth)>;
        void setTileRenderer(TileRenderer renderer);
        void init(MyGUI::ScrollView* widget, MyGUI::ImageBox* compass, int cellDistance = Constants::CellGridRadius);

        void setActiveCell(const MWWorld::Cell& cell);
        void requestMapRender(const MWWorld::CellStore* cell);
        void setPlayerDir(const float x, const float y);
        void setPlayerPos(int cellX, int cellY, const float nx, const float ny);

        void onFrame(float dt);
        void setLocalQuestMarkers(const MWWorld::QuestObjective* objective);

        bool toggleFogOfWar();

        struct MarkerUserData
        {
            MarkerUserData(MWRender::LocalMap* map)
                : mLocalMapRender(map)
                , cellX(0)
                , cellY(0)
                , nX(0.f)
                , nY(0.f)
            {
            }

            bool isPositionExplored() const;

            MWRender::LocalMap* mLocalMapRender;
            int cellX;
            int cellY;
            float nX;
            float nY;
            std::vector<std::string> notes;
            std::string caption;
        };

    protected:
        void updateLocalMap();

        MWRender::LocalMap* mLocalMapRender;
        const MWWorld::Cell* mActiveCell = nullptr;
        osg::Vec2f mCurPos; // the position of the player in the world (in cell coords)

        MyGUI::ScrollView* mLocalMap = nullptr;
        MyGUI::ImageBox* mCompass = nullptr;
        float mLocalMapZoom = 1.f;
        bool mFogOfWarToggled = true;
        bool mFogOfWarEnabled;
        bool mNeedDoorMarkersUpdate = false;
        struct QuestPins
        {
            std::vector<MWWorld::QuestMarker> mMarkers;
            std::vector<MyGUI::ImageBox*> mWidgets;

            void assign(MyGUI::ScrollView& parent, const MWWorld::QuestObjective* objective, QuestMap map);
            const MyGUI::ImageBox* firstVisible() const;
        };

        QuestPins mLocalQuestPins;
        void updateLocalQuestMarkers();

        // Stores markers that were placed by a player. May be shared between multiple map views.
        CustomMarkerCollection& mCustomMarkers;

        struct MapEntry
        {
            MapEntry(MyGUI::ImageBox* mapWidget, MyGUI::ImageBox* fogWidget)
                : mMapWidget(mapWidget)
                , mFogWidget(fogWidget)
                , mCellX(0)
                , mCellY(0)
            {
            }

            MyGUI::ImageBox* mMapWidget;
            MyGUI::ImageBox* mFogWidget;
            std::unique_ptr<MyGUI::ITexture> mMapTexture;
            std::unique_ptr<MyGUI::ITexture> mFogTexture;
            int mCellX;
            int mCellY;
        };
        std::vector<MapEntry> mMaps;
        TileRenderer mTileRenderer;

        // Keep track of created marker widgets, just to easily remove them later.
        std::vector<MarkerWidget*> mExteriorDoorMarkerWidgets;
        std::map<std::pair<int, int>, std::vector<MarkerWidget*>> mExteriorDoorsByCell;
        std::vector<MarkerWidget*> mInteriorDoorMarkerWidgets;
        std::vector<MyGUI::Widget*> mMagicMarkerWidgets;
        std::vector<MyGUI::Widget*> mCustomMarkerWidgets;
        std::vector<MarkerWidget*> mDoorMarkersToRecycle;

        std::vector<MarkerWidget*>& currentDoorMarkersWidgets();

        virtual void updateCustomMarkers();

        void applyFogOfWar();

        MyGUI::IntPoint getPosition(int cellX, int cellY, float nx, float ny) const;
        MyGUI::IntPoint getMarkerPosition(float worldX, float worldY, MarkerUserData& markerPos) const;
        MyGUI::IntCoord getMarkerCoordinates(
            float worldX, float worldY, MarkerUserData& markerPos, unsigned short markerSize) const;
        MarkerWidget* createDoorMarker(const std::string& name, float x, float y) const;
        void updateMarkerCoordinates(MyGUI::Widget* widget, unsigned short markerSize) const;

        virtual void notifyPlayerUpdate() {}
        virtual void centerView();

        virtual void customMarkerCreated(MyGUI::Widget* marker) {}
        virtual void doorMarkerCreated(MyGUI::Widget* marker) {}

        void updateRequiredMaps();

        void updateMagicMarkers();
        void addDetectionMarkers(int type);

        void redraw();
        float getWidgetSize() const;

        MWGui::LocalMapBase::MapEntry& addMapEntry();

        MyGUI::IntRect mGrid{ -1, -1, 1, 1 };
        std::optional<MyGUI::IntRect> mInteriorFullGrid;
        std::uint64_t mActiveRendererRevision = 0;
        osg::Vec2d mPlayerMapPosition;
        bool mHavePlayerMapPosition = false;
        bool mHaveExteriorAtlas = false;
        void rebuildMapEntries();
        void setInteriorViewCenter(double x, double y);
        void updateInteriorViewport();
        float mMarkerUpdateTimer = 0.f;

        float mLastDirectionX = 0.f;
        float mLastDirectionY = 0.f;

    private:
        void updateDoorMarkers();
    };

    class EditNoteDialog : public MWGui::WindowModal
    {
    public:
        EditNoteDialog();

        void onOpen() override;

        void showDeleteButton(bool show);
        bool getDeleteButtonShown();
        void setText(const std::string& text);
        std::string getText();

        typedef MyGUI::delegates::MultiDelegate<> EventHandle_Void;

        EventHandle_Void eventDeleteClicked;
        EventHandle_Void eventOkClicked;

        ControllerButtons* getControllerButtons() override;

    private:
        void onCancelButtonClicked(MyGUI::Widget* sender);
        void onOkButtonClicked(MyGUI::Widget* sender);
        void onDeleteButtonClicked(MyGUI::Widget* sender);

        MyGUI::TextBox* mTextEdit;
        MyGUI::Button* mOkButton;
        MyGUI::Button* mCancelButton;
        MyGUI::Button* mDeleteButton;

        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
        size_t mControllerFocus = 0;
    };

    class MapWindow : public MWGui::WindowPinnableBase, public LocalMapBase, public NoDrop
    {
    public:
        MapWindow(CustomMarkerCollection& customMarkers, DragAndDrop* drag, MWRender::LocalMap* localMapRender,
            SceneUtil::WorkQueue* workQueue);
        virtual ~MapWindow();

        void setCellName(const std::string& cellName);

        void setAlpha(float alpha) override;
        void setVisible(bool visible) override;

        void renderGlobalMap();
        void selectGlobalMapForExterior(const MWWorld::Cell& cell);
        bool travelToMapSelection(bool repeat);
        bool browseMapPlace(int direction);

        // A game-specific frame can borrow the existing scroll view, including
        // the rendered terrain, player arrow, marker handlers and fog of war.
        using WaypointHandler = std::function<void(const ESM::CustomMarker&)>;
        void setAtlasScale(float scale, float zoom);
        void showMapPage(MyGUI::Widget& parent, bool global, const MyGUI::IntCoord& bounds,
            const std::string& pinTexture, const MyGUI::Colour& pinColour, WaypointHandler onPoint);
        void chooseMapPoint(std::optional<MyGUI::IntPoint> position = std::nullopt);
        const ESM::CustomMarker* waypoint() const { return mCustomMarkers.waypoint(); }
        void setWaypoint(const std::optional<ESM::CustomMarker>& point) { mCustomMarkers.setWaypoint(point); }
        void closeMapPage();
        void centerMapPage(bool objective);
        void panMapPage(int x, int y) { shiftMap(x, y); }
        void zoomMapPage(int delta) { onMapZoomed(nullptr, delta); }
        MyGUI::Widget* mapPageMarker() const;

        /// adds the marker to the global map
        /// @param name The ESM::Cell::mName
        void addVisitedLocation(const std::string& name, int x, int y);

        // reveals this cell's map on the global map
        void cellExplored(int x, int y);

        void setGlobalMapPlayerPosition(float worldX, float worldY);
        void setGlobalMapPlayerDir(const float x, const float y);
        void setQuestObjective(const std::optional<MWWorld::QuestObjective>& objective);

        void ensureGlobalMapLoaded();

        void onOpen() override;

        void onFrame(float dt) override;

        void updateCustomMarkers() override;

        /// Clear all savegame-specific data
        void clear() override;

        void write(ESM::ESMWriter& writer, Loading::Listener& progress);
        void readRecord(ESM::ESMReader& reader, uint32_t type);
        std::function<void()> prepareGlobalMap(const ESM::GlobalMap& map);

        void asyncPrepareSaveMap();

        std::string_view getWindowIdForLua() const override { return "Map"; }

    protected:
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
        void setActiveControllerWindow(bool active) override;

    private:
        void onDragStart(MyGUI::Widget* sender, int left, int top, MyGUI::MouseButton id);
        void onMouseDrag(MyGUI::Widget* sender, int left, int top, MyGUI::MouseButton id);
        void onWorldButtonClicked(MyGUI::Widget* sender);
        void onShowQuestObjective(MyGUI::Widget* sender);
        void updateGlobalQuestMarkers();
        void onMapDoubleClicked(MyGUI::Widget* sender);
        void onMapZoomed(MyGUI::Widget* sender, int rel);
        void zoomOnCursor(float speedDiff, bool center = false);
        void updateGlobalMap();
        void onCustomMarkerDoubleClicked(MyGUI::Widget* sender);
        void onNoteEditOk();
        void onNoteEditDelete();
        void onNoteEditDeleteConfirm();
        void onNoteDoubleClicked(MyGUI::Widget* sender);
        void onChangeScrollWindowCoord(MyGUI::Widget* sender);
        void globalMapUpdatePlayer();
        void setGlobalMapMarkerTooltip(MyGUI::Widget* widget, int x, int y);
        float getMarkerSize(size_t agregatedWeight) const;
        void resizeGlobalMap();
        MyGUI::IntSize globalMapSize() const;
        void selectMapPlace(MyGUI::ComboBox*, size_t index);
        void shiftMap(int dx, int dy);
        void worldPosToGlobalMapImageSpace(float x, float z, float& imageX, float& imageY) const;
        MyGUI::IntCoord createMarkerCoords(float x, float y, float agregatedWeight) const;
        MyGUI::Widget* createMarker(const std::string& name, float x, float y, float agregatedWeight);
        MyGUI::IntCoord createNativeMarkerCoords(float worldX, float worldY) const;
        void createNativeMapMarkers();
        void selectNativeAtlas(ESM::RefId worldspace);
        ESM::RefId globalMapWorldspace() const;

        bool globalView() const;
        MyGUI::ScrollView* mEmbeddedMap = nullptr;
        MyGUI::ImageBox* mWaypointPin = nullptr;
        WaypointHandler mWaypointHandler;
        void updateMapWaypoint();
        ESM::CustomMarker localMapPoint(MyGUI::IntPoint clickedPos) const;
        MyGUI::Widget* mMapParent = nullptr;
        MyGUI::IntCoord mOriginalBounds;
        MyGUI::ScrollView* mGlobalMap;
        const ESM4::World* mNativeAtlas = nullptr;
        float mAtlasScale = 0.f;
        std::optional<osg::Vec3f> mInteriorMapPosition;
        int mNativeMapHeight = 0;
        MyGUI::Widget* mAtlasToolbar;
        MyGUI::Widget* mAtlasFooter;
        MyGUI::ComboBox* mPlaces;
        MyGUI::Widget* mSelectedPlace = nullptr;
        std::optional<MarkerUserData> mSelectedDoor;
        bool mCenterLocalPlayer = false;
        MarkerWidget* selectedMapDoor() const;
        std::unique_ptr<MyGUI::ITexture> mGlobalMapTexture;
        std::unique_ptr<MyGUI::ITexture> mGlobalMapOverlayTexture;
        MyGUI::ImageBox* mGlobalMapImage;
        MyGUI::ImageBox* mGlobalMapOverlay;
        MyGUI::ImageBox* mPlayerArrowLocal;
        MyGUI::ImageBox* mPlayerArrowGlobal;
        MyGUI::Button* mButton;
        MyGUI::Button* mQuestTravelButton = nullptr;
        MyGUI::Widget* objectiveTravelMarker() const;
        void onQuestTravel(MyGUI::Widget*);
        MyGUI::Button* mQuestObjectiveButton = nullptr;
        QuestPins mGlobalQuestPins;
        MyGUI::IntPoint mLastDragPos;
        MyGUI::IntPoint mDragStartPos;
        bool mMapDragged = false;
        ESM::FormId mTravelMarker;
        void onNativeMarkerClicked(MyGUI::Widget* sender);
        void onTravelConfirmed();

        MyGUI::IntCoord mLastScrollWindowCoordinates;

        // Markers on global map
        typedef std::pair<int, int> CellId;
        std::set<CellId> mMarkers;

        MyGUI::Button* mEventBoxGlobal;
        MyGUI::Button* mEventBoxLocal;

        float mGlobalMapZoom = 1.0f;
        std::unique_ptr<MWRender::GlobalMap> mGlobalMapRender;

        struct MapMarkerType
        {
            osg::Vec2f position;
            MyGUI::Widget* widget = nullptr;

            bool operator<(const MapMarkerType& right) const { return widget < right.widget; }
        };

        std::map<std::string, MapMarkerType> mGlobalMapMarkersByName;
        std::map<MapMarkerType, std::vector<MapMarkerType>> mGlobalMapMarkers;
        std::vector<MapMarkerType> mNativeGlobalMapMarkers;

        EditNoteDialog mEditNoteDialog;
        ESM::CustomMarker mEditingMarker;

        void onPinToggled() override;
        void onTitleDoubleClicked() override;

        void doorMarkerCreated(MyGUI::Widget* marker) override;
        void customMarkerCreated(MyGUI::Widget* marker) override;

        void notifyPlayerUpdate() override;

        void centerView() override;
    };
}
#endif
