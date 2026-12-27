#pragma once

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

    // Retail menu models use named controller sequences on textured planes.
    // Animation numbers are the one-based _animation_N traits of the tile.
    class MenuModel
    {
    public:
        struct Pose
        {
            // Offsets relative to the first frame, in the model's local plane.
            float mX, mY;
            // Euler angles in radians. Keep full revolutions for the gears.
            float mRotateY, mRotateZ;
        };

        MenuModel(const VFS::Manager& vfs, const TileMenu& menu, std::string_view tile,
            std::string_view replacement = {});
        ~MenuModel();

        const std::string& texture(std::string_view node) const;
        float duration(unsigned animation) const;
        Pose sample(unsigned animation, std::string_view node, float seconds) const;

    private:
        struct Data;
        std::unique_ptr<Data> mData;
    };
}
