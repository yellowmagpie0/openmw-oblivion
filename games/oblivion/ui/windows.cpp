#include "windows.hpp"
#include "../audio/music.hpp"
#include "hotkeys.hpp"
#include "oblivionjournalwindow.hpp"
#include "oblivionlockpick.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwgui/windowmanagerimp.hpp>
#include <apps/openmw/mwworld/oblivioncombatmagic.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/oblivionskilltraining.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadspel.hpp>

namespace Oblivion
{
    void connectWindows(MWWorld::World& world, MWGui::WindowManager& windows)
    {
        world.setLockpickPrompt([&windows](const MWWorld::LockpickRequest& request) {
            MWGui::OblivionLockpickDialog dialog(request.mName, request.mLevel, request.mTumblers,
                request.mSecurity, request.mPicks, request.mSetTumblers);
            windows.showBlockingModal(dialog, [&] { return !dialog.result(); });
            return dialog.result().value_or(MWWorld::LockpickResult{});
        });
        static constexpr std::string_view labels[] = {
            "sArmorRating", "sCondition", "sLight", "sMedium", "sHeavy", "sWeight", "sValue"
        };
        MWGui::WindowManager::GameWindows ui;
        ui.mCreateJournal = []() -> std::unique_ptr<MWGui::GameJournal> {
            return std::make_unique<MWGui::OblivionJournalWindow>();
        };
        ui.mBreath = [&world](const MWWorld::Ptr& ptr) { return world.getOblivionBreath(ptr); };
        ui.mLevelup.mMusic = triumphMusic;
        ui.mLevelup.mCoin = "textures/menus/icons/clutter/icongold.dds";
        ui.mLevelup.mMultiplier = "+";
        ui.mLevelup.mRequireAllChoices = true;
        ui.mLevelup.mTooltip = [](const ESM::Attribute& attribute) {
            const auto& id = attribute.mId.getValue();
            const auto manager = MWBase::Environment::get().getWindowManager();
            return std::pair{ std::string(manager->getGameSettingString("sAttributeDesc" + id, {})),
                "textures/menus/level_up/attributes_icons/attributes_icon_large_" + id + ".dds" };
        };
        ui.mLevelup.mHeading = [&world](int level) {
            const auto player = world.getPlayerPtr();
            const auto* cls = world.getStore().get<ESM4::Class>().search(player.get<ESM::NPC>()->mBase->mClass);
            return MWGui::LevelupRules::Heading{ cls && !cls->mIcon.empty() ? "textures/" + cls->mIcon : "",
                "#{sLevel} " + std::to_string(level), "#{Interface:LevelUpAttributes}" };
        };
        ui.mLevelup.mAdvance = [&world](std::span<const ESM::Attribute::AttributeID> choices) {
            return MWWorld::advanceOblivionPlayerLevel(world, choices);
        };
        ui.mScriptedMenuUnlock = false;
        ui.mRestRequiresChargen = false;
        ui.mEncumbranceMessage = "#{sOverEncumbered}";
        ui.mInterfaceLabels = labels;
        ui.mSpellName = [](const MWWorld::ESMStore& store, const ESM::RefId& id) -> const std::string& {
            return store.get<ESM4::Spell>().find(id)->mFullName;
        };
        ui.mHasSpell = [](const MWWorld::ESMStore& store, const ESM::RefId& id) {
            return store.get<ESM4::Spell>().search(id) != nullptr;
        };
        ui.mItemCharge = [](const MWWorld::ESMStore& store, const MWWorld::Ptr& item) {
            const auto* book = item.isEmpty() ? nullptr : store.get<ESM4::Book>().search(item.getCellRef().getRefId());
            if (!book || !MWWorld::supportsOblivionScrollCast(store, *book))
                throw std::invalid_argument("unsupported native selected magic item");
            return 100;
        };
        auto& keys = ui.mQuickKeys;
        keys.mKeyCount = 8;
        keys.mTitle = "#{Interface:Hotkeys}";
        keys.mInstructions = "#{Interface:HotkeyInstructions}";
        keys.mAssign = "#{Interface:AssignHotkey}";
        keys.mItem = "#{Interface:Item}";
        keys.mMagic = "#{Interface:Magic}";
        keys.mUnassign = "#{Interface:Unassign}";
        keys.mChooseItem = "#{Interface:ChooseItem}";
        keys.mSpellUnavailable = "Spell hotkeys are not available yet. Select this spell from the magic menu.";
        keys.mAssignItem = [&world](const ESM::RefId& id, int slot) { return world.oblivionSetPlayerHotkey(id, slot); };
        keys.mReconcile = [&world](ESM::QuickKeys& saved) { return reconcileHotkeys(world.oblivionPlayerItemHotkeys(), saved); };
        windows.setItemFrameFallback(sItemFrameFallback);
        windows.configure(std::move(ui));
    }
}
