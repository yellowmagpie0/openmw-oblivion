#pragma once

#include <MyGUI_ImageBox.h>
#include <MyGUI_RotatingSkin.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace Oblivion::Ui
{
    // Flat menu models reference independent textured planes. Keep their
    // texture coordinates intact as the planes move, turn or compress.
    class MenuSprite
    {
        MyGUI::ImageBox* mImage = nullptr;
        std::string mTexture;

    public:
        void create(MyGUI::Widget& layer, std::string texture, bool rotating = false)
        {
            mImage = layer.createWidget<MyGUI::ImageBox>(MyGUI::WidgetStyle::Overlapped,
                rotating ? "RotatingSkin" : "ImageBox", {}, MyGUI::Align::Default);
            mImage->setNeedMouseFocus(false);
            setTexture(std::move(texture));
        }

        void setTexture(std::string texture)
        {
            if (mTexture != texture)
            {
                mTexture = std::move(texture);
                mImage->setImageTexture(mTexture);
            }
        }

        void show(bool visible) { mImage->setVisible(visible); }
        void alpha(float opacity) { mImage->setAlpha(opacity); }

        void place(float scale, float x, float y, float width, float height)
        {
            const auto px = [scale](float n) { return static_cast<int>(std::round(n * scale)); };
            mImage->setCoord(px(x), px(y), std::max(1, px(x + width) - px(x)), std::max(1, px(y + height) - px(y)));
        }

        void rotate(float scale, float centerX, float centerY, float angle)
        {
            auto* skin = mImage->getSubWidgetMain()->castType<MyGUI::RotatingSkin>();
            skin->setCenter({ static_cast<int>(std::round(centerX * scale)) - mImage->getLeft(),
                static_cast<int>(std::round(centerY * scale)) - mImage->getTop() });
            skin->setAngle(angle);
        }
    };
}
