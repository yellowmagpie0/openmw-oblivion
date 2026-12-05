#ifndef OPENMW_COMPONENTS_OBSCRIPT_BUILTINREFERENCES_H
#define OPENMW_COMPONENTS_OBSCRIPT_BUILTINREFERENCES_H

#include <components/esm/formkey.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <optional>
#include <string_view>

namespace ObScript
{
    // Expressions and event filters must agree on native runtime identities.
    // PlayerRef is the authored spelling for the player reference (000014).
    inline std::optional<ESM::FormKey> builtinReferenceKey(
        std::string_view name, const ESM::FormKey& self, const ESM::FormKey& actionReference)
    {
        if (Misc::StringUtils::ciEqual(name, "player") || Misc::StringUtils::ciEqual(name, "playerref"))
            return ESM::FormKey::dynamic("player", 1);
        if (Misc::StringUtils::ciEqual(name, "self") || Misc::StringUtils::ciEqual(name, "this"))
            return self;
        if (Misc::StringUtils::ciEqual(name, "actionref") || Misc::StringUtils::ciEqual(name, "actionreference"))
            return actionReference;
        return std::nullopt;
    }
}

#endif
