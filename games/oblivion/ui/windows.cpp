#include "windows.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>
#include "oblivionjournalwindow.hpp"
#include <apps/openmw/mwworld/oblivioncombatmagic.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadspel.hpp>
#include "oblivionlockpick.hpp"
#include <apps/openmw/mwgui/windowmanagerimp.hpp>

namespace Oblivion
{
    static MWGui::KeySync reconcile(const MWWorld::World& world, ESM::QuickKeys& keys)
    {
        const auto native = world.oblivionPlayerItemHotkeys();
        if (!native)
            return MWGui::KeySync::Unavailable;
        const auto original = keys.mKeys;
        keys.mKeys.resize(9, {ESM::QuickKeys::Type::Unassigned, {}});
        const auto isItem = [](ESM::QuickKeys::Type type) {
            return type == ESM::QuickKeys::Type::Item || type == ESM::QuickKeys::Type::MagicItem;
        };
        for (std::size_t i = 0; i < keys.mKeys.size(); ++i)
        {
            auto& key = keys.mKeys[i];
            if (i == native->size() || (*native)[i].empty())
            {
                if (isItem(key.mType))
                    key = {ESM::QuickKeys::Type::Unassigned, {}};
                continue;
            }
            if (isItem(key.mType) && key.mId == (*native)[i])
                continue;
            const auto previous = std::find_if(original.begin(), original.end(), [&](const auto& candidate) {
                return isItem(candidate.mType) && candidate.mId == (*native)[i];
            });
            key = {previous == original.end() ? ESM::QuickKeys::Type::Item : previous->mType, (*native)[i]};
        }
        if (keys.mKeys.size() != original.size())
            return MWGui::KeySync::Changed;
        for (std::size_t i = 0; i < original.size(); ++i)
            if (keys.mKeys[i].mType != original[i].mType || keys.mKeys[i].mId != original[i].mId)
                return MWGui::KeySync::Changed;
        return MWGui::KeySync::Unchanged;
    }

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
        keys.mReconcile = [&world](ESM::QuickKeys& saved) { return reconcile(world, saved); };
        windows.setItemFrameFallback(sItemFrameFallback);
        windows.configure(std::move(ui));
    }
}
