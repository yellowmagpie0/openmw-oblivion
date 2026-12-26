#pragma once

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/confirmationdialog.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/loadmisc.hpp>

#include <format>

namespace Oblivion::Ui
{
    inline std::string currency(const MWWorld::ESMStore& store, int amount)
    {
        const auto key = store.findEsm4FormKey("Gold001");
        const auto* gold = key ? store.search<ESM4::MiscItem>(*key) : nullptr;
        return gold ? std::format("{} {}", amount, gold->mFullName) : std::to_string(amount);
    }

    template <class Service>
    void confirmService(std::string message, Service* service, void (Service::*accept)())
    {
        auto* box = MWBase::Environment::get().getWindowManager()->getConfirmationDialog();
        box->askForConfirmation(message);
        box->eventOkClicked.clear();
        box->eventCancelClicked.clear();
        box->eventOkClicked += MyGUI::newDelegate(service, accept);
    }
}
