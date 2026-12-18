#include <memory>
#include <string>
#include <gtest/gtest.h>
#include <SDL2/SDL.h>
#include "../../src/core/pack.h"
#include "../../src/ui/mapwidget.h"
#include "../../src/ui/packimagefuture.hpp"

using Ui::MapWidget;

class MapWidgetTest : public testing::Test {
protected:
    static constexpr char PACK_PATH[] = "examples/rules_test";
    static constexpr char MAP_NAME[] = "images/maps/example.png"; // 600x600
    static constexpr int MAP_SIZE = 600;
    static constexpr int LOCATION_SIZE = 16;
    static constexpr int SCROLL_UP = 48;
    static constexpr int SCROLL_DOWN = -48;

    Pack _pack{PACK_PATH};
    std::unique_ptr<MapWidget> _map;
    int _hovered = 0;

    void SetUp() override
    {
        resetGlobals();
        _map = makeMap(0);
    }

    void TearDown() override
    {
        _map.reset();
        resetGlobals();
    }

    static void resetGlobals()
    {
        MapWidget::ScaleLocationsWithZoom = true;
        MapWidget::resetLocationScale();
        SDL_SetModState(KMOD_NONE);
    }

    /// Create a map that is displayed 1:1 at default zoom and has a single location in the center
    std::unique_ptr<MapWidget> makeMap(const float borderThickness)
    {
        auto map = std::make_unique<MapWidget>(0, 0, 0, 0,
            std::make_unique<Ui::PackImageFuture>(&_pack, MAP_NAME));
        map->setSize({MAP_SIZE, MAP_SIZE});
        MapWidget::Point point;
        point.x = MAP_SIZE / 2;
        point.y = MAP_SIZE / 2;
        point.size = LOCATION_SIZE;
        point.borderThickness = borderThickness;
        map->addLocation("location", std::move(point));
        map->onLocationHover += {this, [this](void*, const std::string&, int, int) {
            _hovered++;
        }};
        return map;
    }

    /// Returns the displayed width of the location, including border
    int measure()
    {
        _hovered = 0;
        for (int x = 0; x < MAP_SIZE; x++) {
            _map->onMouseLeave.emit(_map.get());
            _map->onMouseMove.emit(_map.get(), x, MAP_SIZE / 2, 0);
        }
        // move back to center so scrolling zooms around the location
        _map->onMouseMove.emit(_map.get(), MAP_SIZE / 2, MAP_SIZE / 2, 0);
        _map->onMouseLeave.emit(_map.get());
        return _hovered > 0 ? _hovered - 1 : 0; // the move above also counts
    }

    void scroll(const int y, const unsigned mod)
    {
        _map->onScroll.emit(_map.get(), 0, y, mod);
    }

    void middleClick()
    {
        _map->onClick.emit(_map.get(), MAP_SIZE / 2, MAP_SIZE / 2, Ui::MouseButton::BUTTON_MIDDLE);
    }
};

TEST_F(MapWidgetTest, LocationScalesWithZoom) {
    ASSERT_EQ(measure(), 16);
    _map->setZoom(4.0f);
    EXPECT_EQ(measure(), 64);
}

TEST_F(MapWidgetTest, LocationKeepsSizeIfScalingDisabled) {
    MapWidget::ScaleLocationsWithZoom = false;
    ASSERT_EQ(measure(), 16);
    _map->setZoom(4.0f);
    EXPECT_EQ(measure(), 16);
}

TEST_F(MapWidgetTest, BorderScalesWithZoom) {
    _map = makeMap(2);
    ASSERT_EQ(measure(), 16 + 2 * 2);
    _map->setZoom(4.0f);
    EXPECT_EQ(measure(), 64 + 2 * 8);
}

TEST_F(MapWidgetTest, CtrlScrollChangesLocationSizeOnly) {
    scroll(SCROLL_UP, KMOD_LCTRL);
    EXPECT_FLOAT_EQ(_map->getZoom(), 1.0f);
    EXPECT_EQ(measure(), 20);
    scroll(SCROLL_DOWN, KMOD_RCTRL);
    EXPECT_EQ(measure(), 16);
    scroll(SCROLL_DOWN, KMOD_LCTRL);
    EXPECT_EQ(measure(), 13);
    EXPECT_FLOAT_EQ(_map->getZoom(), 1.0f);
}

TEST_F(MapWidgetTest, ScrollChangesZoomOnly) {
    measure(); // sets mouse position
    scroll(SCROLL_UP, KMOD_NONE);
    EXPECT_FLOAT_EQ(_map->getZoom(), 1.25f);
    EXPECT_FLOAT_EQ(MapWidget::LocationScale, 1.0f);
}

TEST_F(MapWidgetTest, LocationScaleIsLimitedAndReversible) {
    int steps = 0;
    for (float last = 0.0f; last != MapWidget::LocationScale; steps++) {
        last = MapWidget::LocationScale;
        scroll(SCROLL_UP, KMOD_LCTRL);
        ASSERT_LE(MapWidget::LocationScale, MapWidget::MAX_LOCATION_SCALE);
        ASSERT_LT(steps, 100);
    }
    for (int i = 1; i < steps; i++)
        scroll(SCROLL_DOWN, KMOD_LCTRL);
    EXPECT_EQ(MapWidget::LocationScale, 1.0f);
    for (int i = 0; i < 100; i++)
        scroll(SCROLL_DOWN, KMOD_LCTRL);
    EXPECT_GE(MapWidget::LocationScale, MapWidget::MIN_LOCATION_SCALE);
}

TEST_F(MapWidgetTest, CtrlMiddleClickResetsLocationSizeOnly) {
    _map->setZoom(2.0f);
    MapWidget::LocationScale = 2.0f;
    ASSERT_EQ(measure(), 64);
    SDL_SetModState(KMOD_LCTRL);
    middleClick();
    EXPECT_FLOAT_EQ(_map->getZoom(), 2.0f);
    EXPECT_EQ(measure(), 32);
}

TEST_F(MapWidgetTest, MiddleClickResetsZoomOnly) {
    _map->setZoom(2.0f);
    MapWidget::LocationScale = 2.0f;
    middleClick();
    EXPECT_FLOAT_EQ(_map->getZoom(), 1.0f);
    EXPECT_FLOAT_EQ(MapWidget::LocationScale, 2.0f);
}
