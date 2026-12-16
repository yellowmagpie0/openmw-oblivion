#pragma once

#include "npcanimation.hpp"

#include <osg/Group>

namespace MWRender
{
    // Staging may run loading-screen frames. Keep the old views published
    // until all requested rigs and their resources have been initialized.
    struct PlayerViews
    {
        explicit PlayerViews(osg::Group& parent) : mParent(parent) {}
        PlayerViews(const PlayerViews&) = delete;
        PlayerViews& operator=(const PlayerViews&) = delete;
        ~PlayerViews()
        {
            if (mPublished)
                return;
            if (mBodyNode)
                mParent.removeChild(mBodyNode);
            if (mFirstPersonNode)
                mParent.removeChild(mFirstPersonNode);
        }

        osg::Group& mParent;
        osg::ref_ptr<NpcAnimation> mBody;
        osg::ref_ptr<NpcAnimation> mFirstPerson;
        osg::ref_ptr<osg::Group> mBodyNode;
        osg::ref_ptr<osg::Group> mFirstPersonNode;
        bool mPublished = false;
    };
}
