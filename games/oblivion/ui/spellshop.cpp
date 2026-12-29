#include "dialogue.hpp"
#include "effectpopup.hpp"
#include "haggle.hpp"
#include "modewindow.hpp"
#include "service.hpp"
#include "windows.hpp"

#include <apps/openmw/mwgui/referenceinterface.hpp>
#include <apps/openmw/mwgui/tradewindow.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/containerstore.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/merchantterms.hpp>
#include <games/oblivion/world/spellmerchant.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;

        class SpellShop final : public ListPanel, public ReferenceInterface
        {
            struct Entry
            {
                MWWorld::SpellOffer mOffer;
                std::string mName;
                std::string mCost;
                std::string mIcon;
                std::vector<EffectLine> mEffects;
            };

            std::vector<Entry> mEntries;
            std::optional<MWWorld::SpellOffer> mPending;
            EffectPopup mPopup;
            std::unique_ptr<HaggleDialog> mHaggle;
            TradeWindow& mTrade;
            int mGold = 0;

            static MWWorld::World& world()
            {
                return dynamic_cast<MWWorld::World&>(*Environment::get().getWorld());
            }

            void populate() override
            {
                mPopup.hide();
                mEntries.clear();
                const auto& store = world().getStore();
                const auto player = world().getPlayerPtr();
                mGold = player.getClass().getContainerStore(player).count(MWWorld::ContainerStore::sGoldId);
                mView->set("player_money_text", "string", std::to_string(mGold));
                for (const auto& offer : MWWorld::spellOffers(world(), mPtr, mTrade.getHagglePosition()))
                {
                    const auto& spell = *store.search<ESM4::Spell>(offer.mSpell);
                    const auto info = MWWorld::describeOblivionPlayerSpell(world(), spell);
                    mEntries.push_back({ offer, spell.mFullName,
                        info.mCost ? std::format("{:.0f}", std::floor(*info.mCost)) : std::to_string(spell.mData->mCost),
                        mPopup.icon(info.mIcon), mPopup.describe(spell.mEffects, EffectPopup::Details::Spell) });
                }
                std::ranges::stable_sort(mEntries, [](const Entry& a, const Entry& b) {
                    return Misc::StringUtils::ciLess(a.mName, b.mName);
                });
                mCount = static_cast<int>(mEntries.size());
                mView->set("spell_button_haggle", "user1", mCount ? 2 : 1);
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                const auto& entry = mEntries[index];
                mView->set(tile, "user1", entry.mIcon);
                mView->set(tile, "user3", entry.mName);
                mView->set(tile, "user5", entry.mCost);
                mView->set(tile, "user9", entry.mOffer.mPrice);
                mView->set(tile + "/spell_gold_cost", "red", entry.mOffer.mPrice > mGold ? 220 : 117);
            }

            void hover(int index) override
            {
                if (index < 0 || index >= mCount)
                    return;
                const auto& entry = mEntries[index];
                mPopup.show(*mView, "spell_background", rowName(index - mTop), entry.mEffects,
                    spellRequirement(world(), entry.mOffer.mSpell, entry.mName));
            }

            void leave() override { mPopup.hide(); }

            void haggle()
            {
                if (!mCount || mPtr.isEmpty())
                    return;
                const auto terms = MWWorld::merchantTerms(world(), mPtr);
                if (!terms)
                    return;
                leave();
                if (!mHaggle)
                    mHaggle = std::make_unique<HaggleDialog>(mMenus, [this](int position) {
                        mTrade.setHagglePosition(position);
                        populate();
                        redraw();
                    });
                mHaggle->show(mPtr.getClass().getName(mPtr), *terms, mTrade.getHagglePosition());
            }

            void buy()
            {
                const auto order = std::exchange(mPending, {});
                if (!order || mPtr.isEmpty() || !mHost->getInheritedVisible())
                    return;
                const bool accepted = MWWorld::purchaseSpell(world(), mPtr, *order);
                if (mPtr.isEmpty())
                    return;
                playMenuResponse(mPtr, accepted ? "BarterBuyItem" : "BarterFail", !accepted);
                populate();
                redraw();
                if (mCount)
                    selectRow(mSelected);
                else
                    setFocus("spell_button_exit");
            }

            void activate(int index) override
            {
                if (index < 0 || index >= mCount || mPtr.isEmpty())
                    return;
                leave();
                const auto& entry = mEntries[index];
                const auto& store = world().getStore();
                if (entry.mOffer.mPrice > mGold)
                {
                    playMenuResponse(mPtr, "BarterFail", true);
                    insufficientGold(store, mGold, entry.mOffer.mPrice, mView->string("_ok"));
                    return;
                }
                mPending = entry.mOffer;
                confirmService(offerQuestion(store, *mView, Offer::Spell, entry.mName, 1, entry.mOffer.mPrice),
                    this, &SpellShop::buy);
            }

            void onReferenceUnavailable() override
            {
                Environment::get().getWindowManager()->removeGuiMode(GM_SpellBuying);
            }

        public:
            SpellShop(MyGUI::Widget& parent, MenuFactory menus)
                : ListPanel(parent, menus, "menus/dialog/spell_purchase.xml")
                , mPopup(*mHost, menus)
                , mTrade(*Environment::get().getWindowManager()->getTradeWindow())
            {
                makeList("spell_item_template", "spell_buy_list", 8, "spell_buy_list_scroll_bar");
                bind("spell_button_haggle", [this] { haggle(); });
                bind("spell_button_exit", [this] { onReferenceUnavailable(); });
            }

            void prepare(const MWWorld::Ptr& actor)
            {
                clear();
                mPtr = actor;
                populate();
                redraw();
            }

            void clear() override
            {
                ListPanel::clear();
                mPtr = {};
                mEntries.clear();
                mPending.reset();
                mPopup.hide();
                if (mHaggle && mHaggle->isVisible())
                    mHaggle->setVisible(false);
            }

            void redraw() override
            {
                ListPanel::redraw();
                if (mHaggle && mHaggle->isVisible())
                    mHaggle->onResChange(mHost->getWidth(), mHost->getHeight());
            }

            void update(float) override { checkReferenceAvailable(); }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                if (code != MyGUI::KeyCode::H)
                    return ListPanel::key(code, repeat);
                if (!repeat)
                    haggle();
                return true;
            }

            bool controller(int button) override
            {
                if (button != SDL_CONTROLLER_BUTTON_Y)
                    return ListPanel::controller(button);
                haggle();
                return true;
            }
        };

        class SpellShopWindow final : public ModeWindow
        {
            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<SpellShop>(*mMainWidget, mMenus);
            }

        public:
            using ModeWindow::ModeWindow;
            void setPtr(const MWWorld::Ptr& actor) override { static_cast<SpellShop&>(*mPanel).prepare(actor); }
            std::string_view getWindowIdForLua() const override { return "SpellBuying"; }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createSpellShopWindow(MWGui::MenuFactory menus)
    {
        return std::make_unique<SpellShopWindow>(menus);
    }
}
