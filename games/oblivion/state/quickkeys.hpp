#ifndef OPENMW_OBLIVION_STATE_QUICKKEYS_HPP
#define OPENMW_OBLIVION_STATE_QUICKKEYS_HPP

namespace ESM { struct QuickKeys; }
namespace ESM4 { struct RuntimeState; }
namespace MWWorld { class ESMStore; }

namespace Oblivion
{
    void prepareQuickKeys(const ESM::QuickKeys& keys, const MWWorld::ESMStore& incoming,
        const ESM4::RuntimeState* native);
}

#endif
