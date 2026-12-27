#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>

namespace VFS
{
    class Manager;
}

namespace Oblivion::Ui
{
    class TileMenu;

    // The two sides of the active page indicator are independently animated
    // planes. Positions are in HUD coordinates and texture crops are UVs.
    class HudBrackets
    {
    public:
        struct Rectangle
        {
            float mLeft, mTop, mWidth, mHeight;
        };

        struct Image
        {
            std::string mTexture;
            Rectangle mCrop;
        };

        using Pose = std::array<Rectangle, 2>;

        HudBrackets(const VFS::Manager& vfs, const TileMenu& hud);
        ~HudBrackets();

        const std::array<Image, 2>& images() const;
        std::string_view sound(int from, int to) const;
        Pose sample(int from, int to, float elapsed) const;

    private:
        struct Data;
        std::unique_ptr<Data> mData;
    };
}
