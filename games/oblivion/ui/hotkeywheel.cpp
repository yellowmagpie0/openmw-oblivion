#include "hotkeywheel.hpp"
#include "hotkeys.hpp"
#include "tileview.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/presentationrules.hpp>
#include <apps/openmw/mwgui/quickkeyresources.hpp>
#include <apps/openmw/mwgui/quickkeysmenu.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>

#include <MyGUI_RenderManager.h>

#include <format>

namespace Oblivion::Ui
{
    namespace
    {
        std::string tileName(int index) { return std::format("quick_key_{}_image", index + 1); }
    }

    HotkeyWheel::HotkeyWheel(MyGUI::Widget& parent, MWGui::MenuFactory menus, MWGui::QuickKeysMenu& keys)
        : Panel(parent, menus, "menus/main/quickkeys_menu.xml")
        , mKeys(keys)
        , mSelector(*menus.mVfs, tiles(*mView), "selector_image")
    {
        mHost->setDepth(-10);
        // The selector model supplies both metal layers. The numbered
        // paper is a separate PC mesh behind them.
        const MenuModel paper(*menus.mVfs, tiles(*mView), "background_selector_image2");
        mView->set("background_selector_image", "visible", 2);
        mView->set("background_selector_image", "filename", paper.texture("Wheel"));
        mView->set("background_selector_image2", "filename", mSelector.texture("Wheel"));
        mView->set("selector_image", "filename", mSelector.texture("Selector"));
        for (const auto* layer : { "background_selector_image", "background_selector_image2", "selector_image" })
        {
            mView->set(layer, "x", -56);
            mView->set(layer, "y", -56);
            mView->set(layer, "width", 512);
            mView->set(layer, "height", 512);
            mView->set(layer, "zoom", -1);
        }
        for (unsigned i = 0; i < InventoryHotkeyCount; ++i)
        {
            const auto tile = tileName(i);
            mView->set(tile, "zoom", -1);
            bind(tile, [this, i] { choose(i); });
        }
    }

    void HotkeyWheel::choose(int slot)
    {
        mSlot = (slot + int(InventoryHotkeyCount)) % int(InventoryHotkeyCount);
        mUsed = false;
        mHost->setVisible(true);
        refresh();
    }

    void HotkeyWheel::close()
    {
        mSlot = -1;
        Panel::close();
    }

    bool HotkeyWheel::assign(const ESM::QuickKeys::QuickKey& binding)
    {
        if (mSlot < 0)
            return false;
        if (mKeys.setShortcut(mSlot, binding))
            refresh();
        mUsed = true;
        return true;
    }

    void HotkeyWheel::unassign()
    {
        assign({ ESM::QuickKeys::Type::Unassigned, {} });
    }

    void HotkeyWheel::refresh()
    {
        using Type = ESM::QuickKeys::Type;
        auto& world = *MWBase::Environment::get().getWorld();
        const auto player = world.getPlayerPtr();
        const auto* rules = MWGui::presentationRules(world);
        auto& inventory = player.getClass().getInventoryStore(player);
        const auto keys = mKeys.shortcuts();
        std::string label;
        for (std::size_t i = 0; i < InventoryHotkeyCount; ++i)
        {
            const auto& key = keys.mKeys.at(i);
            std::string icon;
            std::string name;
            if (key.mType == Type::Magic && rules)
            {
                auto info = rules->mDisplay(world, key.mId);
                if (!info.mIcon.empty())
                    icon = Misc::ResourceHelpers::correctIconPath(VFS::Path::Normalized(info.mIcon), *mMenus.mVfs).value();
                name = std::move(info.mName);
            }
            else if (key.mType == Type::Item || key.mType == Type::MagicItem)
            {
                const auto item = inventory.findReplacement(key.mId);
                if (!item.isEmpty())
                {
                    name = item.getClass().getName(item);
                    const auto texture = item.getClass().getInventoryIcon(item);
                    if (!texture.empty())
                        icon = MWGui::QuickKeyResources::inventoryIcon(texture, *mMenus.mVfs).value();
                }
            }
            if (static_cast<int>(i) == mSlot)
                label = std::move(name);
            mView->set(tileName(i), "filename", std::move(icon));
        }
        if (label.empty())
        {
            label = mView->string("_quickkey");
            if (label.ends_with(" X"))
                label.resize(label.size() - 2);
            label += " " + std::to_string(mSlot + 1);
        }
        mView->set("quick_key_text", "string", std::move(label));
        mView->set("quick_key_selector", "user0", mSlot + 1);
        mView->set("selector_image", "rotation", -mSelector.sample(mSlot + 1, "Selector", 0).mRotateZ);
        redraw();
    }

    void HotkeyWheel::redraw()
    {
        Panel::redraw();
        const float x = mHost->getWidth() / mView->scale() - 480;
        mView->set("quick_key_selector", "x", x);
        mView->set("quick_key_selector", "y", mHost->getHeight() / mView->scale() / 2 - 200);
        mView->set("quick_key_text", "x", x + 200);
        mView->set("quick_key_text", "y", mHost->getHeight() / mView->scale() / 2 - 235);
        Panel::redraw();
    }
}
