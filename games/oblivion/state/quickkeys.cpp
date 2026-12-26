#include <games/oblivion/state/saveversion.hpp>
#include "quickkeys.hpp"
#include "../ui/windows.hpp"
#include "../ui/hotkeys.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/quickkeyresources.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/world/magicaltar.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm3/loadspel.hpp>
#include <components/esm3/quickkeys.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <components/resource/resourcesystem.hpp>

#include <MyGUI_RenderManager.h>

#include <algorithm>
#include <set>

namespace Oblivion
{
    void prepareQuickKeys(const ESM::QuickKeys& keys, const MWWorld::ESMStore& incoming,
        const ESM4::RuntimeState* native)
    {
        const auto& environment = MWBase::Environment::get();
        const auto& content = environment.getWorld()->getStore();
        const auto& vfs = *environment.getResourceSystem()->getVFS();
        std::set<std::string> textures;
        const auto addFrame = [&](const std::string& name) {
            textures.insert(MWGui::QuickKeyResources::frame(name, sItemFrameFallback, vfs));
        };
        const auto addItem = [&](const ESM::RefId& id, ESM::QuickKeys::Type type) {
            if (id.empty() || !content.findForRestore(id, incoming))
                return; // Removed shortcuts are skipped during restoration too.
            MWWorld::ManualRef reference(content, id, 0, &incoming);
            const auto& item = reference.getPtr();
            textures.insert(std::string(MWGui::QuickKeyResources::inventoryIcon(
                item.getClass().getInventoryIcon(item), vfs).value()));
            if (type == ESM::QuickKeys::Type::MagicItem)
                addFrame("textures\\menu_icon_select_magic_magic.dds");
            else
                addFrame(item.getClass().getEnchantment(item).empty()
                    ? "textures\\menu_icon_barter.dds" : "textures\\menu_icon_magic_barter.dds");
        };
        for (std::size_t i = 0; i < std::min(keys.mKeys.size(), QuickKeyCount); ++i)
        {
            const auto& key = keys.mKeys[i];
            if (key.mType == ESM::QuickKeys::Type::Item || key.mType == ESM::QuickKeys::Type::MagicItem)
                addItem(key.mId, key.mType);
            else if (key.mType == ESM::QuickKeys::Type::Magic)
            {
                const auto* spell = content.searchForRestore<ESM::Spell>(key.mId, incoming);
                if (!spell)
                    continue;
                // The wheel resolves native icons from MGEF, just as for
                // content spells. It doesn't use the shared magic frame.
                if (const auto generated = MWWorld::OblivionInventory::sharedKey(key.mId);
                    generated && MWWorld::customSpell(content, *generated, &incoming))
                    continue;
                if (spell->mEffects.mList.empty())
                    throw std::runtime_error("Quickkey resource spell has no effects");
                const auto* effect = content.get<ESM::MagicEffect>().searchStatic(
                    spell->mEffects.mList.front().mData.mEffectID);
                if (!effect)
                    throw std::runtime_error("Quickkey resource spell effect does not exist");
                textures.insert(std::string(Misc::ResourceHelpers::correctBigIconPath(effect->mIcon.getNormalized(), vfs).value()));
                addFrame("textures\\menu_icon_select_magic.dds");
            }
        }
        // Modern native slots can reconstruct absent/stale KEYS records. Warm
        // their item presentation as well, without touching the outgoing GUI
        // bindings, inventory, native hotkeys, or temporary-reference registry.
        if (native && native->mVersion >= ESM4::SaveVersion::InventoryExtras)
        {
            const ESM::FormKeyResolver resolver(environment.getWorld()->getContentFiles());
            for (const auto& item : native->mPlayer.mInventory)
            {
                if (item.mCount <= 0 || item.mHotkey < 0)
                    continue;
                const auto generated = MWWorld::OblivionInventory::sharedId(item.mBase);
                const auto form = generated ? std::optional<ESM::FormId>{} : resolver.toFormId(item.mBase);
                if (!generated && !form)
                    throw std::runtime_error("Native quickkey resource identity cannot be resolved");
                addItem(generated ? *generated : MWWorld::OblivionProfileServices::sharedItemId(content, ESM::RefId(*form)),
                    ESM::QuickKeys::Type::Item);
            }
        }
        // MyGUI owns the decoded textures across World cleanup. Missing images
        // keep ImageManager's existing warning-image compatibility behavior.
        for (const auto& texture : textures)
            MyGUI::RenderManager::getInstance().getTexture(texture);
    }
}
