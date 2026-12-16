#include "windows.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/consolerules.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm/formkey.hpp>

#include <istream>

namespace Oblivion
{
    namespace
    {
        MWWorld::Ptr resolve(std::istream& input)
        {
            auto& environment = MWBase::Environment::get();
            std::string reference, extra;
            if (!(input >> reference) || (input >> extra))
                throw std::runtime_error("prid requires one stable FormKey or placed-reference editor ID");
            const auto key = reference.starts_with("content:") ? ESM::FormKey::deserialize(reference)
                : environment.getESMStore()->findEsm4FormKey(reference).value_or(ESM::FormKey{});
            if (!key.isContent())
                throw std::runtime_error("prid requires a content reference; use content:plugin.esm:xxxxxx");
            const ESM::FormKeyResolver resolver(environment.getWorld()->getContentFiles());
            const auto id = resolver.toFormId(key);
            if (!id)
                throw std::runtime_error("prid reference plugin is not loaded");
            const auto ptr = environment.getWorldModel()->getResidentPtr(*id);
            if (ptr.isEmpty() || !ptr.isInCell() || ptr.mRef->isDeleted())
                throw std::runtime_error("prid reference is not loaded or is deleted");
            return ptr;
        }

        void report(const MWWorld::Ptr& ptr)
        {
            auto& environment = MWBase::Environment::get();
            const auto refNum = ptr.getCellRef().getRefNum();
            if (!refNum.hasContentFile() || refNum.isZeroOrUnset())
                return;
            const ESM::FormKeyResolver resolver(environment.getWorld()->getContentFiles());
            const auto key = resolver.toFormKey(refNum);
            Log(Debug::Info) << "Native console reference state: reference=" << key.serialize()
                << " enabled=" << (ptr.getRefData().isEnabled() ? 1 : 0)
                << " deleted=" << (ptr.mRef->isDeleted() ? 1 : 0);
        }
    }

    const MWGui::ConsoleRules& consoleRules()
    {
        static constexpr MWGui::ConsoleRules rules{ "prid", resolve, report };
        return rules;
    }
}
