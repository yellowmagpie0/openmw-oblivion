#ifndef OPENMW_MWGUI_QUICKKEYBINDINGS_H
#define OPENMW_MWGUI_QUICKKEYBINDINGS_H

#include <functional>
#include <string>
#include <components/esm3/quickkeys.hpp>

namespace MWGui
{
    enum class KeySync { Unavailable, Unchanged, Changed };

    struct QuickKeyBindings
    {
        int mKeyCount = 10;
        std::string mTitle, mInstructions, mAssign, mItem, mMagic, mUnassign;
        std::string mChooseItem = "#{sQuickMenu6}";
        std::string mSpellUnavailable;
        std::function<bool(const ESM::RefId&, int)> mAssignItem;
        std::function<KeySync(ESM::QuickKeys&)> mReconcile;
    };
}

#endif
