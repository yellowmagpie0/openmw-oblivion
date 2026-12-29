#pragma once

#include "effecttext.hpp"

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

    struct SourcePage
    {
        std::size_t mFirst = 0;
        std::size_t mNext = 0;
    };

    std::string effectIcon(const MWWorld::ESMStore& store, std::uint32_t code);
    std::array<std::string, 3> rangeLabels(const MWGui::MenuFactory& menus, const MWGui::MenuView& view);
    std::vector<ESM4::SpellEffect> effectsForRecord(const MWWorld::ESMStore& store, const ESM::RefId& id);
    std::vector<ESM4::SpellEffect> effectsForItem(const MWWorld::Ptr& item);

    class EffectPopup
    {
        static constexpr std::size_t sFixedRows = 8; // magic_popup_menu.xml
        static constexpr float sMargin = 24.f;
        std::size_t mRows = sFixedRows;
        std::unique_ptr<MWGui::MenuView> mView;
        const VFS::Manager& mVfs;
        EffectLabels mLabels;

    public:
        EffectPopup(MyGUI::Widget& parent, MWGui::MenuFactory menus);
        std::string icon(std::string_view path) const;
        const std::string& pointsUnit(int amount) const { return mLabels.mPoints[amount != 1]; }
        enum class Details { Effect, Name, Spell, Strike, Sigil };
        std::vector<EffectLine> describe(
            std::span<const ESM4::SpellEffect> effects, Details details = Details::Effect) const;
        std::vector<EffectLine> describe(const MWWorld::Ptr& item) const;
        void showItem(const MWGui::MenuView& source, std::string_view background, std::string_view row,
            const MWWorld::Ptr& item);
        void hide();
        void showSources(const MWGui::MenuView& source, std::string_view background, std::string_view row,
            std::span<const EffectLine> lines, SourcePage& page);
        void show(const MWGui::MenuView& source, std::string_view background, std::string_view row,
            std::span<const EffectLine> lines, std::string_view footer = {});
    };
}
