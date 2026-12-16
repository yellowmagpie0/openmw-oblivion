#include <apps/openmw/session.hpp>
#include <games/oblivion/boot/session.hpp>

namespace OMW
{
    std::unique_ptr<Session> makeSession(ESM::GameProfile profile)
    {
        if (profile == ESM::GameProfile::Oblivion)
            return Oblivion::makeSession();
        return std::make_unique<Session>();
    }
}
