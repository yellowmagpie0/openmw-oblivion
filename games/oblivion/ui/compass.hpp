#pragma once

#include <components/esm/refid.hpp>

#include <osg/Vec3f>

#include <chrono>
#include <string>
#include <vector>

namespace MWGui
{
    class MenuView;
}

namespace Oblivion::Ui
{
    class Compass
    {
        struct Pin
        {
            osg::Vec3f mPosition;
            int mType;
            bool mDiscovered;
        };

        std::vector<Pin> mNearby;
        std::vector<std::string> mTiles;
        ESM::RefId mSpace;
        osg::Vec3f mOrigin;
        float mReveal = 0;
        float mRange = 0;
        std::chrono::steady_clock::time_point mRefresh{};

    public:
        void update(MWGui::MenuView& view);
    };
}
