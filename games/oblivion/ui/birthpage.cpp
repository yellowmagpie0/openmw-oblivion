#include "choices.hpp"
#include "modewindow.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <components/esm4/loadbsgn.hpp>

#include <algorithm>

namespace Oblivion::Ui
{
    namespace
    {
        class BirthWindow final : public ModeWindow
        {
            std::vector<ESM::RefId> mIds;

            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<Choices>(*mMainWidget, mMenus, [this] {
                    auto& env = MWBase::Environment::get();
                    const auto index = static_cast<Choices&>(*mPanel).checked().front();
                    const auto& store = env.getWorld()->getStore();
                    const auto* sign = store.get<ESM4::BirthSign>().search(mIds.at(index));
                    if (!sign || !confirmChoice(store, mPanel->view(), CharacterChoice::BirthSign, sign->mFullName))
                        return;
                    env.getMechanicsManager()->setPlayerBirthsign(mIds.at(index));
                    env.getWindowManager()->popGuiMode();
                });
            }

        public:
            using ModeWindow::ModeWindow;
            bool exit() override { return false; }

            void setPtr(const MWWorld::Ptr&) override
            {
                auto& world = *MWBase::Environment::get().getWorld();
                const auto& signs = world.getStore().get<ESM4::BirthSign>();
                std::vector<const ESM4::BirthSign*> options;
                for (const auto& sign : signs)
                    if (!sign.mFullName.empty() && signs.search(sign.mId) == &sign)
                        options.push_back(&sign);
                // The sign list follows the resolved records, including
                // the original ordering of Lady, Mage, Thief and Atronach.
                std::ranges::sort(options, [](const auto* a, const auto* b) { return a->mId < b->mId; });
                std::vector<CharacterField> entries;
                std::vector<int> checked;
                mIds.clear();
                for (const auto* sign : options)
                {
                    if (world.getPlayer().getBirthSign() == ESM::RefId(sign->mId))
                        checked.push_back(static_cast<int>(mIds.size()));
                    mIds.emplace_back(sign->mId);
                    entries.push_back({ sign->mFullName, sign->mDescription, sign->mIcon });
                }
                auto& list = static_cast<Choices&>(*mPanel);
                list.configure(ChoiceType::BirthSign, std::move(entries), {}, std::move(checked));
            }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createBirthWindow(MWGui::MenuFactory menus)
    {
        return std::make_unique<BirthWindow>(menus);
    }
}
