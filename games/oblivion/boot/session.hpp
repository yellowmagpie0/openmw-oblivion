#ifndef OBLIVION_BOOT_SESSION_H
#define OBLIVION_BOOT_SESSION_H

#include <memory>

namespace OMW { class Session; }

namespace Oblivion
{
    std::unique_ptr<OMW::Session> makeSession();
}

#endif
