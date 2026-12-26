#include "quickkeysmenu.hpp"
#include "quickkeyresources.hpp"
#include "presentationrules.hpp"

#include <algorithm>

#include <MyGUI_Button.h>
#include <MyGUI_EditBox.h>
#include <MyGUI_Gui.h>
#include <MyGUI_ImageBox.h>
#include <MyGUI_RenderManager.h>

#include <components/esm3/esmwriter.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm3/quickkeys.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/settings/values.hpp>

#include "../mwworld/class.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/inventorystore.hpp"
#include "../mwbase/world.hpp"
#include "../mwworld/player.hpp"

#include "../mwbase/environment.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwmechanics/spellutil.hpp"

#include "itemselection.hpp"
#include "itemwidget.hpp"
#include "sortfilteritemmodel.hpp"
#include "spellview.hpp"

namespace
{
    void setMagicFrame(MWGui::ItemWidget& button, const std::string& original)
    {
        const auto& environment = MWBase::Environment::get();
        const auto frame = MWGui::QuickKeyResources::frame(original,
            environment.getWindowManager()->itemFrameFallback(), *environment.getResourceSystem()->getVFS());
        const auto* texture = MyGUI::RenderManager::getInstance().getTexture(frame);
        const float scale = texture ? texture->getHeight() / 64.f : 1.f;
        const int diameter = static_cast<int>(44 * scale);
        button.setFrame(frame, frame != original && texture
            ? MyGUI::IntCoord(0, 0, texture->getWidth(), texture->getHeight())
            : MyGUI::IntCoord(0, 0, diameter, diameter));
    }
}

namespace MWGui
{

    QuickKeysMenu::QuickKeysMenu(const QuickKeyBindings& bindings)
        : WindowBase("openmw_quickkeys_menu.layout")
        , mBindings(bindings)
        , mKey(std::vector<keyData>(10))
        , mSelected(nullptr)
        , mActivated(nullptr)
    {
        getWidget(mOkButton, "OKButton");
        getWidget(mInstructionLabel, "InstructionLabel");
        if (!mBindings.mTitle.empty())
        {
            MyGUI::TextBox* title;
            getWidget(title, "Title");
            title->setCaptionWithReplacing(mBindings.mTitle);
            mInstructionLabel->setCaptionWithReplacing(mBindings.mInstructions);
        }

        mMainWidget->setSize(mMainWidget->getWidth(),
            mMainWidget->getHeight() + (mInstructionLabel->getTextSize().height - mInstructionLabel->getHeight()));

        mOkButton->eventMouseButtonClick += MyGUI::newDelegate(this, &QuickKeysMenu::onOkButtonClicked);
        center();

        for (int i = 0; i < 10; ++i)
        {
            mKey[i].index = i + 1;
            getWidget(mKey[i].button, "QuickKey" + MyGUI::utility::toString(i + 1));
            mKey[i].button->eventMouseButtonClick += MyGUI::newDelegate(this, &QuickKeysMenu::onQuickKeyButtonClicked);

            unassign(&mKey[i]);
        }

        if (Settings::gui().mControllerMenus)
        {
            mControllerButtons.mA = "#{Interface:Select}";
            mControllerButtons.mB = "#{Interface:OK}";
        }
    }

    void QuickKeysMenu::clear()
    {
        mActivated = nullptr;

        for (int i = 0; i < 10; ++i)
        {
            unassign(&mKey[i]);
        }

        mTemp.clear();
    }

    inline void QuickKeysMenu::validate(int index)
    {
        MWWorld::Ptr player = MWMechanics::getPlayer();
        MWWorld::InventoryStore& store = player.getClass().getInventoryStore(player);
        switch (mKey[index].type)
        {
            case ESM::QuickKeys::Type::Unassigned:
            case ESM::QuickKeys::Type::HandToHand:
            case ESM::QuickKeys::Type::Magic:
                break;
            case ESM::QuickKeys::Type::Item:
            case ESM::QuickKeys::Type::MagicItem:
            {
                MWWorld::Ptr item = *mKey[index].button->getUserData<MWWorld::Ptr>();
                // Make sure the item is available
                if (item.isEmpty() || item.getCellRef().getCount() < 1)
                {
                    // Try searching for a compatible replacement
                    item = store.findReplacement(mKey[index].id);

                    if (!item.isEmpty())
                        mKey[index].button->setUserData(MWWorld::Ptr(item));

                    break;
                }
            }
        }
    }

    void QuickKeysMenu::onOpen()
    {
        WindowBase::onOpen();
        synchronizeItemHotkeys();

        // Quick key index
        for (int index = 0; index < 10; ++index)
        {
            validate(index);
        }

        if (Settings::gui().mControllerMenus)
        {
            mControllerFocus = 0;
            for (size_t i = 0; i < mKey.size(); i++)
                mKey[i].button->setControllerFocus(i == mControllerFocus);
        }
    }

    void QuickKeysMenu::onClose()
    {
        WindowBase::onClose();

        if (mAssignDialog)
            mAssignDialog->setVisible(false);
        if (mItemSelectionDialog)
            mItemSelectionDialog->setVisible(false);
        if (mMagicSelectionDialog)
            mMagicSelectionDialog->setVisible(false);
    }

    void QuickKeysMenu::unassign(keyData* key, bool clearBinding)
    {
        if (clearBinding && !mRestoringKeys && mBindings.mAssignItem && key->index >= 1
            && key->index <= mBindings.mKeyCount && !key->id.empty())
            mBindings.mAssignItem({}, key->index - 1);
        if (mActivated == key)
            mActivated = nullptr;
        key->button->clearUserStrings();
        key->button->setItem(MWWorld::Ptr());

        while (key->button->getChildCount()) // Destroy number label
            MyGUI::Gui::getInstance().destroyWidget(key->button->getChildAt(0));

        if (key->index == 10)
        {
            key->type = ESM::QuickKeys::Type::HandToHand;

            MyGUI::ImageBox* image = key->button->createWidget<MyGUI::ImageBox>(
                "ImageBox", MyGUI::IntCoord(14, 13, 32, 32), MyGUI::Align::Default);

            image->setImageTexture("icons\\k\\stealth_handtohand.dds");
            image->setNeedMouseFocus(false);
        }
        else
        {
            key->type = ESM::QuickKeys::Type::Unassigned;
            key->id = ESM::RefId();
            key->name.clear();

            MyGUI::TextBox* textBox = key->button->createWidgetReal<MyGUI::TextBox>(
                "SandText", MyGUI::FloatCoord(0, 0, 1, 1), MyGUI::Align::Default);

            textBox->setTextAlign(MyGUI::Align::Center);
            textBox->setCaption(MyGUI::utility::toString(key->index));
            textBox->setNeedMouseFocus(false);
        }
    }

    void QuickKeysMenu::onQuickKeyButtonClicked(MyGUI::Widget* sender)
    {
        int index = -1;
        for (int i = 0; i < 10; ++i)
        {
            if (sender == mKey[i].button || sender->getParent() == mKey[i].button)
            {
                index = i;
                break;
            }
        }
        assert(index != -1);
        if (index < 0)
        {
            mSelected = nullptr;
            return;
        }

        mSelected = &mKey[index];

        if (mSelected->index > mBindings.mKeyCount)
            return;

        // prevent reallocation of zero key from ESM::QuickKeys::Type::HandToHand
        if (mSelected->index == 10)
            return;

        // open assign dialog
        if (!mAssignDialog)
            mAssignDialog = std::make_unique<QuickKeysMenuAssign>(this);

        mAssignDialog->setVisible(true);
    }

    void QuickKeysMenu::onOkButtonClicked(MyGUI::Widget* /*sender*/)
    {
        MWBase::Environment::get().getWindowManager()->removeGuiMode(GM_QuickKeysMenu);
    }

    void QuickKeysMenu::onItemButtonClicked(MyGUI::Widget* /*sender*/)
    {
        if (!mItemSelectionDialog)
        {
            mItemSelectionDialog = std::make_unique<ItemSelectionDialog>(mBindings.mChooseItem);
            mItemSelectionDialog->eventItemSelected += MyGUI::newDelegate(this, &QuickKeysMenu::onAssignItem);
            mItemSelectionDialog->eventDialogCanceled += MyGUI::newDelegate(this, &QuickKeysMenu::onAssignItemCancel);
        }
        mItemSelectionDialog->setVisible(true);
        mItemSelectionDialog->openContainer(MWMechanics::getPlayer());
        mItemSelectionDialog->setFilter(SortFilterItemModel::Filter_OnlyUsableItems);

        mAssignDialog->setVisible(false);
    }

    void QuickKeysMenu::onMagicButtonClicked(MyGUI::Widget* /*sender*/)
    {
        if (!mMagicSelectionDialog)
        {
            mMagicSelectionDialog = std::make_unique<MagicSelectionDialog>(this);
        }
        mMagicSelectionDialog->setVisible(true);
        mMagicSelectionDialog->setActiveControllerWindow(true);

        mAssignDialog->setVisible(false);
    }

    void QuickKeysMenu::onUnassignButtonClicked(MyGUI::Widget* /*sender*/)
    {
        unassign(mSelected);
        mAssignDialog->setVisible(false);
    }

    void QuickKeysMenu::onCancelButtonClicked(MyGUI::Widget* /*sender*/)
    {
        mAssignDialog->setVisible(false);
    }

    bool QuickKeysMenu::assignItemHotkey(const ESM::RefId& id)
    {
        if (mRestoringKeys || !mBindings.mAssignItem)
            return true;
        if (!mBindings.mAssignItem(id, mSelected->index - 1))
            return false;

        // Inventory-owned bindings allow one slot per item. Clear stale views
        // without writing through to the inventory a second time.
        for (auto& key : mKey)
            if (&key != mSelected && key.id == id
                && (key.type == ESM::QuickKeys::Type::Item || key.type == ESM::QuickKeys::Type::MagicItem))
                unassign(&key, false);
        return true;
    }

    void QuickKeysMenu::assignItem(MWWorld::Ptr item)
    {
        assert(mSelected);
        if (!assignItemHotkey(item.getCellRef().getRefId()))
            return;

        while (mSelected->button->getChildCount()) // Destroy number label
            MyGUI::Gui::getInstance().destroyWidget(mSelected->button->getChildAt(0));

        mSelected->type = ESM::QuickKeys::Type::Item;
        mSelected->id = item.getCellRef().getRefId();
        mSelected->name = item.getClass().getName(item);

        mSelected->button->setItem(item, ItemWidget::Barter);
        mSelected->button->setUserString("ToolTipType", "ItemPtr");
        mSelected->button->setUserData(item);

        if (mItemSelectionDialog)
            mItemSelectionDialog->setVisible(false);
    }

    void QuickKeysMenu::onAssignItem(MWWorld::Ptr item)
    {
        assignItem(item);
        MWBase::Environment::get().getWindowManager()->playSound(item.getClass().getDownSoundId(item));
    }

    void QuickKeysMenu::onAssignItemCancel()
    {
        mItemSelectionDialog->setVisible(false);
    }

    void QuickKeysMenu::onAssignMagicItem(MWWorld::Ptr item)
    {
        assert(mSelected);
        if (!assignItemHotkey(item.getCellRef().getRefId()))
            return;

        while (mSelected->button->getChildCount()) // Destroy number label
            MyGUI::Gui::getInstance().destroyWidget(mSelected->button->getChildAt(0));

        mSelected->type = ESM::QuickKeys::Type::MagicItem;
        mSelected->id = item.getCellRef().getRefId();
        mSelected->name = item.getClass().getName(item);

        setMagicFrame(*mSelected->button, "textures\\menu_icon_select_magic_magic.dds");
        mSelected->button->setIcon(item);

        mSelected->button->setUserString("ToolTipType", "ItemPtr");
        mSelected->button->setUserData(MWWorld::Ptr(item));

        if (mMagicSelectionDialog)
            mMagicSelectionDialog->setVisible(false);
    }

    ESM::QuickKeys QuickKeysMenu::shortcuts()
    {
        synchronizeItemHotkeys();
        ESM::QuickKeys result;
        for (int i = 0; i < mBindings.mKeyCount; ++i)
            result.mKeys.push_back({ mKey[i].type, mKey[i].id });
        return result;
    }

    bool QuickKeysMenu::setShortcut(int slot, const ESM::QuickKeys::QuickKey& binding)
    {
        using Type = ESM::QuickKeys::Type;
        if (slot < 0 || slot >= mBindings.mKeyCount || slot >= 9)
            return false;
        synchronizeItemHotkeys();
        auto& key = mKey[slot];
        if (binding.mType == Type::Unassigned || (binding.mType == key.type && binding.mId == key.id))
        {
            unassign(&key);
            return true;
        }
        if (binding.mId.empty())
            return false;

        mSelected = &key;
        if (binding.mType == Type::Magic)
            onAssignMagic(binding.mId);
        else if (binding.mType == Type::Item || binding.mType == Type::MagicItem)
        {
            const auto player = MWMechanics::getPlayer();
            auto& store = player.getClass().getInventoryStore(player);
            const auto item = store.findReplacement(binding.mId);
            if (item.isEmpty())
                return false;
            if (binding.mType == Type::MagicItem)
                onAssignMagicItem(item);
            else
                onAssignItem(item);
        }
        return key.type == binding.mType && key.id == binding.mId;
    }

    void QuickKeysMenu::onAssignMagic(const ESM::RefId& spellId)
    {
        assert(mSelected);
        auto& world = *MWBase::Environment::get().getWorld();
        if (const auto* rules = presentationRules(world))
        {
            const auto display = rules->mDisplay(world, spellId);
            if (display.mName.empty())
                return;
            // Replacing an inventory-owned binding clears the same slot
            // in the inventory. Spells themselves are owned by KEYS.
            unassign(mSelected);
            if (!mRestoringKeys)
                for (auto& key : mKey)
                    if (key.type == ESM::QuickKeys::Type::Magic && key.id == spellId)
                        unassign(&key, false);
            mSelected->type = ESM::QuickKeys::Type::Magic;
            mSelected->id = spellId;
            mSelected->name = display.mName;
            mSelected->button->setUserString("Spell", spellId.serialize());
            if (mMagicSelectionDialog)
                mMagicSelectionDialog->setVisible(false);
            return;
        }
        if (!mBindings.mSpellUnavailable.empty())
        {
            MWBase::Environment::get().getWindowManager()->messageBox(mBindings.mSpellUnavailable);
            return;
        }
        while (mSelected->button->getChildCount()) // Destroy number label
            MyGUI::Gui::getInstance().destroyWidget(mSelected->button->getChildAt(0));

        const MWWorld::ESMStore& esmStore = *MWBase::Environment::get().getESMStore();
        const ESM::Spell* spell = esmStore.get<ESM::Spell>().find(spellId);

        mSelected->type = ESM::QuickKeys::Type::Magic;
        mSelected->id = spellId;
        mSelected->name = spell->mName;

        mSelected->button->setItem(MWWorld::Ptr());
        mSelected->button->setUserString("ToolTipType", "Spell");
        mSelected->button->setUserString("Spell", spellId.serialize());

        // use the icon of the first effect
        const ESM::MagicEffect* effect
            = esmStore.get<ESM::MagicEffect>().find(spell->mEffects.mList.front().mData.mEffectID);

        const VFS::Path::Normalized iconPath = Misc::ResourceHelpers::correctBigIconPath(
            effect->mIcon.getNormalized(), *MWBase::Environment::get().getResourceSystem()->getVFS());

        setMagicFrame(*mSelected->button, "textures\\menu_icon_select_magic.dds");
        mSelected->button->setIcon(iconPath);

        if (mMagicSelectionDialog)
            mMagicSelectionDialog->setVisible(false);
    }

    void QuickKeysMenu::onAssignMagicCancel()
    {
        mMagicSelectionDialog->setVisible(false);
    }

    void QuickKeysMenu::updateActivatedQuickKey()
    {
        // there is no delayed action, nothing to do.
        if (!mActivated)
            return;

        activateQuickKey(mActivated->index);
    }

    void QuickKeysMenu::activateQuickKey(int index)
    {
        assert(index >= 1 && index <= 10);

        if (index > mBindings.mKeyCount)
            return;

        synchronizeItemHotkeys();
        keyData* key = &mKey[index - 1];

        MWWorld::Ptr player = MWMechanics::getPlayer();
        MWWorld::InventoryStore& store = player.getClass().getInventoryStore(player);
        const MWMechanics::CreatureStats& playerStats = player.getClass().getCreatureStats(player);

        validate(index - 1);

        // Delay action executing,
        // if player is busy for now (casting a spell, attacking someone, etc.)
        bool isDelayNeeded = MWBase::Environment::get().getMechanicsManager()->isAttackingOrSpell(player)
            || playerStats.getKnockedDown() || playerStats.getHitRecovery();

        bool isReturnNeeded = playerStats.isParalyzed() || playerStats.isDead();

        if (isReturnNeeded)
        {
            return;
        }
        else if (isDelayNeeded)
        {
            mActivated = key;
            return;
        }
        else
        {
            mActivated = nullptr;
        }

        if (key->type == ESM::QuickKeys::Type::Item || key->type == ESM::QuickKeys::Type::MagicItem)
        {
            MWWorld::Ptr item = *key->button->getUserData<MWWorld::Ptr>();

            MWWorld::ContainerStoreIterator it = store.begin();
            for (; it != store.end(); ++it)
            {
                if (*it == item)
                    break;
            }

            // Is the quickkey item not in the inventory?
            if (it == store.end())
            {
                MWBase::Environment::get().getWindowManager()->messageBox("#{sQuickMenu5} " + key->name);
                return;
            }

            if (key->type == ESM::QuickKeys::Type::Item)
            {
                if (!store.isEquipped(item.getCellRef().getRefId()))
                    MWBase::Environment::get().getWindowManager()->useItem(item);
                MWWorld::ConstContainerStoreIterator rightHand
                    = store.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
                // change draw state only if the item is in player's right hand
                if (rightHand != store.end() && item == *rightHand)
                {
                    MWBase::Environment::get().getWorld()->getPlayer().setDrawState(MWMechanics::DrawState::Weapon);
                }
            }
            else if (key->type == ESM::QuickKeys::Type::MagicItem)
            {
                // equip, if it can be equipped and isn't yet equipped
                if (!item.getClass().getEquipmentSlots(item).first.empty() && !store.isEquipped(item))
                {
                    MWBase::Environment::get().getWindowManager()->useItem(item);

                    // make sure that item was successfully equipped
                    if (!store.isEquipped(item))
                        return;
                }

                store.setSelectedEnchantItem(it);
                // to reset WindowManager::mSelectedSpell immediately
                MWBase::Environment::get().getWindowManager()->setSelectedEnchantItem(*it);

                MWBase::Environment::get().getWorld()->getPlayer().setDrawState(MWMechanics::DrawState::Spell);
            }
        }
        else if (key->type == ESM::QuickKeys::Type::Magic)
        {
            const ESM::RefId& spellId = key->id;

            auto& world = *MWBase::Environment::get().getWorld();
            if (const auto* rules = presentationRules(world))
            {
                // Recheck active grants at use time. A removed power can
                // remain in an old KEYS record without remaining castable.
                std::vector<Spell> known;
                rules->mList(world, player, {}, known);
                if (std::ranges::any_of(known, [&](const Spell& spell) {
                        return spell.mType != Spell::Type_EnchantedItem && spell.mId == spellId;
                    }))
                {
                    store.setSelectedEnchantItem(store.end());
                    auto windows = MWBase::Environment::get().getWindowManager();
                    windows->setSelectedSpell(spellId, rules->mCastChance.value_or(100));
                    windows->updateSpellWindow();
                }
                return;
            }

            // Make sure the player still has this spell
            MWMechanics::CreatureStats& stats = player.getClass().getCreatureStats(player);
            MWMechanics::Spells& spells = stats.getSpells();

            if (!spells.hasSpell(spellId))
            {
                MWBase::Environment::get().getWindowManager()->messageBox("#{sQuickMenu5} " + key->name);
                return;
            }

            store.setSelectedEnchantItem(store.end());
            MWBase::Environment::get().getWindowManager()->setSelectedSpell(
                spellId, int(MWMechanics::getSpellSuccessChance(spellId, player)));
            MWBase::Environment::get().getWorld()->getPlayer().setDrawState(MWMechanics::DrawState::Spell);
        }
        else if (key->type == ESM::QuickKeys::Type::HandToHand)
        {
            store.unequipSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            MWBase::Environment::get().getWorld()->getPlayer().setDrawState(MWMechanics::DrawState::Weapon);
        }

        // Updates the state of equipped/not equipped (skin) in spellwindow
        MWBase::Environment::get().getWindowManager()->updateSpellWindow();
    }

    bool QuickKeysMenu::onControllerButtonEvent(const SDL_ControllerButtonEvent& arg)
    {
        if (arg.button == SDL_CONTROLLER_BUTTON_A)
            onQuickKeyButtonClicked(mKey[mControllerFocus].button);
        if (arg.button == SDL_CONTROLLER_BUTTON_B)
            onOkButtonClicked(mOkButton);
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_UP || arg.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN)
            mControllerFocus = (mControllerFocus + 5) % 10;
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT)
        {
            if (mControllerFocus == 0)
                mControllerFocus = 4;
            else if (mControllerFocus == 5)
                mControllerFocus = 9;
            else
                mControllerFocus--;
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)
        {
            if (mControllerFocus == 4)
                mControllerFocus = 0;
            else if (mControllerFocus == 9)
                mControllerFocus = 5;
            else
                mControllerFocus++;
        }

        for (size_t i = 0; i < mKey.size(); i++)
            mKey[i].button->setControllerFocus(i == mControllerFocus);

        return true;
    }

    // ---------------------------------------------------------------------------------------------------------

    QuickKeysMenuAssign::QuickKeysMenuAssign(QuickKeysMenu* parent)
        : WindowModal("openmw_quickkeys_menu_assign.layout")
        , mParent(parent)
    {
        getWidget(mLabel, "Label");
        getWidget(mItemButton, "ItemButton");
        getWidget(mMagicButton, "MagicButton");
        getWidget(mUnassignButton, "UnassignButton");
        getWidget(mCancelButton, "CancelButton");
        if (!parent->mBindings.mAssign.empty())
        {
            mLabel->setCaptionWithReplacing(parent->mBindings.mAssign);
            mItemButton->setCaptionWithReplacing(parent->mBindings.mItem);
            mMagicButton->setCaptionWithReplacing(parent->mBindings.mMagic);
            mUnassignButton->setCaptionWithReplacing(parent->mBindings.mUnassign);
        }

        mItemButton->eventMouseButtonClick += MyGUI::newDelegate(mParent, &QuickKeysMenu::onItemButtonClicked);
        mMagicButton->eventMouseButtonClick += MyGUI::newDelegate(mParent, &QuickKeysMenu::onMagicButtonClicked);
        mUnassignButton->eventMouseButtonClick += MyGUI::newDelegate(mParent, &QuickKeysMenu::onUnassignButtonClicked);
        mCancelButton->eventMouseButtonClick += MyGUI::newDelegate(mParent, &QuickKeysMenu::onCancelButtonClicked);

        int maxWidth = mLabel->getTextSize().width + 24;
        maxWidth = std::max(maxWidth, mItemButton->getTextSize().width + 24);
        maxWidth = std::max(maxWidth, mMagicButton->getTextSize().width + 24);
        maxWidth = std::max(maxWidth, mUnassignButton->getTextSize().width + 24);
        maxWidth = std::max(maxWidth, mCancelButton->getTextSize().width + 24);

        mMainWidget->setSize(maxWidth + 24, mMainWidget->getHeight());
        mLabel->setSize(maxWidth, mLabel->getHeight());

        mItemButton->setCoord((maxWidth - mItemButton->getTextSize().width - 24) / 2 + 8, mItemButton->getTop(),
            mItemButton->getTextSize().width + 24, mItemButton->getHeight());
        mMagicButton->setCoord((maxWidth - mMagicButton->getTextSize().width - 24) / 2 + 8, mMagicButton->getTop(),
            mMagicButton->getTextSize().width + 24, mMagicButton->getHeight());
        mUnassignButton->setCoord((maxWidth - mUnassignButton->getTextSize().width - 24) / 2 + 8,
            mUnassignButton->getTop(), mUnassignButton->getTextSize().width + 24, mUnassignButton->getHeight());
        mCancelButton->setCoord((maxWidth - mCancelButton->getTextSize().width - 24) / 2 + 8, mCancelButton->getTop(),
            mCancelButton->getTextSize().width + 24, mCancelButton->getHeight());

        if (Settings::gui().mControllerMenus)
        {
            mDisableGamepadCursor = true;
            mItemButton->setStateSelected(true);
            mControllerButtons.mA = "#{Interface:Select}";
            mControllerButtons.mB = "#{Interface:Cancel}";
        }

        center();
    }

    bool QuickKeysMenuAssign::onControllerButtonEvent(const SDL_ControllerButtonEvent& arg)
    {
        if (arg.button == SDL_CONTROLLER_BUTTON_A)
        {
            if (mControllerFocus == 0)
                mParent->onItemButtonClicked(mItemButton);
            else if (mControllerFocus == 1)
                mParent->onMagicButtonClicked(mMagicButton);
            else if (mControllerFocus == 2)
                mParent->onUnassignButtonClicked(mUnassignButton);
            else if (mControllerFocus == 3)
                mParent->onCancelButtonClicked(mCancelButton);
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_B)
            mParent->onCancelButtonClicked(mCancelButton);
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_UP)
            mControllerFocus = wrap(mControllerFocus, 4, -1);
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN)
            mControllerFocus = wrap(mControllerFocus, 4, 1);

        mItemButton->setStateSelected(mControllerFocus == 0);
        mMagicButton->setStateSelected(mControllerFocus == 1);
        mUnassignButton->setStateSelected(mControllerFocus == 2);
        mCancelButton->setStateSelected(mControllerFocus == 3);

        return true;
    }

    void QuickKeysMenu::write(ESM::ESMWriter& writer)
    {
        synchronizeItemHotkeys();
        writer.startRecord(ESM::REC_KEYS);

        ESM::QuickKeys keys;

        // NB: The quick key with index 9 always has Hand-to-Hand type and must not be saved
        for (int i = 0; i < 9; ++i)
        {
            ItemWidget* button = mKey[i].button;

            const ESM::QuickKeys::Type type = mKey[i].type;

            ESM::QuickKeys::QuickKey key;
            key.mType = type;

            switch (type)
            {
                case ESM::QuickKeys::Type::Unassigned:
                case ESM::QuickKeys::Type::HandToHand:
                    break;
                case ESM::QuickKeys::Type::Item:
                case ESM::QuickKeys::Type::MagicItem:
                {
                    MWWorld::Ptr item = *button->getUserData<MWWorld::Ptr>();
                    key.mId = item.getCellRef().getRefId();
                    break;
                }
                case ESM::QuickKeys::Type::Magic:
                    key.mId = mKey[i].id;
                    break;
            }

            keys.mKeys.push_back(key);
        }

        keys.save(writer);

        writer.endRecord(ESM::REC_KEYS);
    }

    void QuickKeysMenu::synchronizeItemHotkeys()
    {
        if (!mBindings.mReconcile)
            return;
        ESM::QuickKeys keys;
        for (int i = 0; i < 9; ++i)
            keys.mKeys.push_back({mKey[i].type, mKey[i].id});
        if (mBindings.mReconcile(keys) == KeySync::Changed)
            restoreKeys(std::move(keys));
    }

    void QuickKeysMenu::readRecord(ESM::ESMReader& reader, uint32_t type)
    {
        if (type != ESM::REC_KEYS)
            return;

        ESM::QuickKeys keys;
        keys.load(reader);
        restoreKeys(std::move(keys));
    }

    void QuickKeysMenu::restoreKeys(ESM::QuickKeys keys)
    {
        const auto sync = mBindings.mReconcile ? mBindings.mReconcile(keys) : KeySync::Unavailable;
        struct ResetFlag
        {
            bool& mFlag;
            bool mPrevious;
            ~ResetFlag() { mFlag = mPrevious; }
        } reset{mRestoringKeys, mRestoringKeys};
        mRestoringKeys = sync != KeySync::Unavailable;

        MWWorld::Ptr player = MWMechanics::getPlayer();
        MWWorld::InventoryStore& store = player.getClass().getInventoryStore(player);

        auto assign = [this](ESM::QuickKeys::Type keyType, MWWorld::Ptr item) {
            if (keyType == ESM::QuickKeys::Type::Item)
                assignItem(item);
            else // if (quickKey.mType == ESM::QuickKeys::Type::MagicItem)
                onAssignMagicItem(item);
        };

        int i = 0;
        for (ESM::QuickKeys::QuickKey& quickKey : keys.mKeys)
        {
            // NB: The quick key with index 9 always has Hand-to-Hand type and must not be loaded
            if (i >= 9)
                return;

            mSelected = &mKey[i];

            switch (quickKey.mType)
            {
                case ESM::QuickKeys::Type::Magic:
                    if (presentationRules(*MWBase::Environment::get().getWorld())
                        || MWBase::Environment::get().getESMStore()->get<ESM::Spell>().search(quickKey.mId))
                        onAssignMagic(quickKey.mId);
                    break;
                case ESM::QuickKeys::Type::Item:
                case ESM::QuickKeys::Type::MagicItem:
                {
                    // Find the item by id
                    MWWorld::Ptr item = store.findReplacement(quickKey.mId);
                    if (item.isEmpty())
                    {
                        unassign(mSelected);
                        if (!quickKey.mId.empty())
                        {
                            // Fallback to a temporary object for UI display purposes
                            if (MWBase::Environment::get().getESMStore()->find(quickKey.mId) != 0)
                            {
                                // Tie temporary item lifetime to this window
                                mTemp.emplace_back(*MWBase::Environment::get().getESMStore(), quickKey.mId, 0);
                                assign(quickKey.mType, mTemp.back().getPtr());
                            }
                            else
                                Log(Debug::Warning) << "Failed to load quick key " << (i + 1)
                                                    << ": could not find object " << quickKey.mId;
                        }
                    }
                    else
                        assign(quickKey.mType, item);

                    break;
                }
                case ESM::QuickKeys::Type::Unassigned:
                case ESM::QuickKeys::Type::HandToHand:
                    unassign(mSelected);
                    break;
            }

            ++i;
        }
    }

    // ---------------------------------------------------------------------------------------------------------

    MagicSelectionDialog::MagicSelectionDialog(QuickKeysMenu* parent)
        : WindowModal("openmw_magicselection_dialog.layout")
        , mParent(parent)
    {
        getWidget(mCancelButton, "CancelButton");
        getWidget(mMagicList, "MagicList");
        mCancelButton->eventMouseButtonClick += MyGUI::newDelegate(this, &MagicSelectionDialog::onCancelButtonClicked);

        mMagicList->setShowCostColumn(false);
        mMagicList->setHighlightSelected(false);
        mMagicList->eventSpellClicked += MyGUI::newDelegate(this, &MagicSelectionDialog::onModelIndexSelected);

        if (Settings::gui().mControllerMenus)
        {
            mControllerButtons.mA = "#{Interface:Select}";
            mControllerButtons.mB = "#{Interface:Cancel}";
        }

        center();
    }

    void MagicSelectionDialog::onCancelButtonClicked(MyGUI::Widget* /*sender*/)
    {
        exit();
    }

    bool MagicSelectionDialog::exit()
    {
        mParent->onAssignMagicCancel();
        return true;
    }

    void MagicSelectionDialog::onOpen()
    {
        WindowModal::onOpen();

        mMagicList->setModel(new SpellModel(MWMechanics::getPlayer()));
    }

    void MagicSelectionDialog::onModelIndexSelected(SpellModel::ModelIndex index)
    {
        const Spell& spell = mMagicList->getModel()->getItem(index);
        if (spell.mType == Spell::Type_EnchantedItem)
            mParent->onAssignMagicItem(spell.mItem);
        else
            mParent->onAssignMagic(spell.mId);
    }

    bool MagicSelectionDialog::onControllerButtonEvent(const SDL_ControllerButtonEvent& arg)
    {
        if (arg.button == SDL_CONTROLLER_BUTTON_B)
            onCancelButtonClicked(mCancelButton);
        else
            mMagicList->onControllerButton(arg.button);

        return true;
    }

    void MagicSelectionDialog::setActiveControllerWindow(bool active)
    {
        if (!Settings::gui().mControllerMenus)
            return;

        mMagicList->setActiveControllerWindow(active);
        WindowBase::setActiveControllerWindow(active);
    }
}
