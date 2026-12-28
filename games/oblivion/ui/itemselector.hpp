#pragma once

#include "paneldialog.hpp"

#include <apps/openmw/mwworld/ptr.hpp>

namespace Oblivion::Ui
{
    // The desktop RepairMenu XML also owns the four crafting pickers.
    class ItemSelector final : public PanelDialog
    {
    public:
        enum class Mode { Ingredient = 3, Enchantment, SoulGem, SigilStone };

        struct Option
        {
            MWWorld::Ptr mItem;
            std::string mValue;
            bool mMatches = true;
            bool mEquipped = false;
            bool mInUse = false;
        };
        using Select = std::function<void(MWWorld::Ptr)>;

        explicit ItemSelector(MWGui::MenuFactory menus);
        void show(Mode mode, std::string title, std::vector<Option> options, bool removable, Select select);
        void onClose() override;

    private:
        Select mSelect;
    };
}
