#pragma once

#include "characterdata.hpp"
#include "recordlabels.hpp"
#include "servicetext.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/confirmationdialog.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/loadmisc.hpp>

#include <format>

namespace Oblivion::Ui
{
    inline std::string_view currencyName(const MWWorld::ESMStore& store)
    {
        const auto key = store.findEsm4FormKey("Gold001");
        const auto* gold = key ? store.search<ESM4::MiscItem>(*key) : nullptr;
        return gold ? std::string_view(gold->mFullName) : std::string_view{};
    }

    inline std::string currency(const MWWorld::ESMStore& store, int amount)
    {
        const auto name = currencyName(store);
        return name.empty() ? std::to_string(amount) : std::format("{} {}", amount, name);
    }

    enum class Offer { Buy, Sell, Spell };

    inline std::string offerQuestion(const MWWorld::ESMStore& store, const MWGui::MenuView& menu,
        Offer offer, std::string_view name, int count, int total)
    {
        // The PC executable supplies the whole sentence. Get its verb
        // from a merchant greeting and its preposition from the bribe label.
        const RecordLabels words{ store };
        auto action = words.reply(0x251ff, offer == Offer::Sell ? "Sell" : "Buy");
        const auto link = recordWord(menu.string("_septimsfor"), "for");
        if (offer == Offer::Spell)
        {
            const auto prefix = recordWord(textSetting(store, "sLoadWhilePlaying"), "Are you sure you want to");
            if (!prefix.empty() && !action.empty())
                action = prefix + " " + Misc::StringUtils::lowerCase(action);
        }
        const auto price = currency(store, total);
        if (!action.empty() && !link.empty())
            return tradeQuestion(action, name, count, Misc::StringUtils::lowerCase(link), Misc::StringUtils::lowerCase(price));

        // Localized data may lack those words. Retain the menu's own labels.
        const auto label = offer == Offer::Spell ? "_buy_spell"
            : offer == Offer::Sell ? "_sellingitemsat" : "_buyingitemsat";
        return std::format("{}\n{} {}?", count > 1 ? std::format("{} ({})", name, count) : std::string(name),
            menu.string(label), price);
    }

    inline void insufficientGold(const MWWorld::ESMStore& store, int funds, int price, std::string_view ok = {})
    {
        const auto windows = MWBase::Environment::get().getWindowManager();
        std::string message(windows->getGameSettingString("Interface:NotEnoughGold", {}));
        if (message.empty())
            message = std::format("{} / {}", currency(store, funds), currency(store, price));
        if (ok.empty())
            windows->messageBox(message, MWGui::ShowInDialogueMode_Never);
        else
            windows->interactiveMessageBox(message, { std::string(ok) }, true, 0);
    }

    template <class Service>
    void confirmService(std::string message, Service* service, void (Service::*accept)())
    {
        const auto windows = MWBase::Environment::get().getWindowManager();
        auto* box = windows->getConfirmationDialog();
        box->askForConfirmation(message, std::string(windows->getGameSettingString("sYes", {})),
            std::string(windows->getGameSettingString("sNo", {})));
        box->eventOkClicked.clear();
        box->eventCancelClicked.clear();
        box->eventOkClicked += MyGUI::newDelegate(service, accept);
    }
}
