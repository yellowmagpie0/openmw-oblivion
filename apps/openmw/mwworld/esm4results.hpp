#pragma once

#include <components/esm4/loadinfo.hpp>
#include <components/esm4/loadqust.hpp>

#include <variant>

namespace MWWorld
{
    class ESMStore;

    // The old result definitions are needed to validate saved script instances
    // after adding a plugin. Ordinary record lookups still return only winners.
    using Esm4ResultRecord = std::variant<ESM4::Quest, ESM4::DialogInfo>;
    const Esm4ResultRecord* findOverriddenEsm4Results(
        const ESMStore& store, const ESM::FormKey& key, const std::string& plugin);
}
