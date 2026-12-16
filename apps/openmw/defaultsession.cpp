#include "session.hpp"

#include <stdexcept>

namespace OMW
{
    std::unique_ptr<Session> makeSession(ESM::GameProfile profile)
    {
        if (profile != ESM::GameProfile::Morrowind && profile != ESM::GameProfile::Auto)
            throw std::runtime_error("This OpenMW build only supports the Morrowind game profile");
        return std::make_unique<Session>();
    }
}
