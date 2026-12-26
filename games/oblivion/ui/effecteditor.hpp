#pragma once

#include "paneldialog.hpp"

#include <games/oblivion/rules/magicdesign.hpp>

namespace Oblivion::Ui
{
    class EffectEditor final : public PanelDialog
    {
    public:
        using Quote = std::function<std::optional<ESM4::DesignQuote>(const ESM4::SpellEffect&)>;
        using Apply = std::function<void(std::optional<ESM4::SpellEffect>)>;

        explicit EffectEditor(MWGui::MenuFactory menus);
        void show(const ESM4::MagicDesign& design, ESM4::SpellEffect effect, ESM4::AltarKind kind,
            std::string name, std::string icon, bool editing, int gold, Quote quote, Apply apply);
        void onClose() override;

    private:
        Apply mApply;
    };
}
