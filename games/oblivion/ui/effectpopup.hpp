#pragma once

#include <apps/openmw/mwgui/menuview.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm/refid.hpp>

#include <span>
#include <vector>

namespace MWWorld
{
    class Ptr;
    class ESMStore;
}

namespace Oblivion::Ui
{
    struct EffectLine
    {
        std::string mText;
        std::string mIcon;
        std::string mName;
        std::size_t mIndex;
    };

    std::string effectIcon(const MWWorld::ESMStore& store, std::uint32_t code);
    std::vector<ESM4::SpellEffect> effectsForRecord(const MWWorld::ESMStore& store, const ESM::RefId& id);
    std::vector<ESM4::SpellEffect> effectsForItem(const MWWorld::Ptr& item);

    class EffectPopup
    {
        std::unique_ptr<MWGui::MenuView> mView;
        const VFS::Manager& mVfs;

    public:
        EffectPopup(MyGUI::Widget& parent, MWGui::MenuFactory menus);
        std::vector<EffectLine> describe(std::span<const ESM4::SpellEffect> effects,
            std::string_view description = {}, bool onlyKnown = false) const;
        std::vector<EffectLine> describe(const MWWorld::Ptr& item) const;
        void showItem(const MWGui::MenuView& source, std::string_view background, std::string_view row,
            const MWWorld::Ptr& item);
        void hide();
        void show(const MWGui::MenuView& source, std::string_view background, std::string_view row,
            std::span<const EffectLine> lines, std::string_view footer = {});
    };
}
