#include "element.hpp"

#include <MyGUI_Gui.h>
#include <stdexcept>

#include "registerscriptsettings.hpp"
#include "widget.hpp"

namespace LuaUi
{
    std::shared_ptr<Element::RuntimeDomain> Element::sRuntimeDomain = std::make_shared<RuntimeDomain>();
    Element::RetainedRuntime::Data* Element::sRetainedRuntime = nullptr;

    struct Element::RetainedRuntime::Data
    {
        std::map<Element*, std::shared_ptr<Element>> mGame;
        std::map<Element*, std::shared_ptr<Element>> mMenu;
        std::vector<sol::table> mPages;
        std::shared_ptr<RuntimeDomain> mDomain = std::make_shared<RuntimeDomain>();
        bool mDetached = false;
        bool mOriginalSelected = false;
        Data() { mDomain->mSelected = false; }
        static void park()
        {
            for (auto* map : { &sGameElements, &sMenuElements })
                for (auto& [_, element] : *map)
                    if (element->mRoot)
                    {
                        element->mRuntimeVisible = element->mRoot->widget()->getVisible();
                        element->mRoot->setRuntimeParked(true);
                    }
            for (auto* map : { &sGameElements, &sMenuElements })
                for (auto& [_, element] : *map)
                    if (element->mRoot) element->mRoot->widget()->setVisible(false);
        }
        static void unpark()
        {
            for (auto* map : { &sGameElements, &sMenuElements })
                for (auto& [_, element] : *map)
                    if (element->mRoot) element->mRoot->widget()->setVisible(element->mRuntimeVisible);
            for (auto* map : { &sGameElements, &sMenuElements })
                for (auto& [_, element] : *map)
                    if (element->mRoot) element->mRoot->setRuntimeParked(false);
        }
        void swap()
        {
            park();
            sRuntimeDomain->mSelected = false;
            sRuntimeDomain->mFrozen = false;
            sGameElements.swap(mGame);
            sMenuElements.swap(mMenu);
            exchangeSettingsPages(mPages);
            sRuntimeDomain.swap(mDomain);
            sRuntimeDomain->mSelected = true;
            sRuntimeDomain->mFrozen = false;
            unpark();
        }
        void release()
        {
            mDomain->mRetired = true;
            mDomain->mSelected = false;
            for (auto* map : { &mGame, &mMenu })
                for (auto& [_, element] : *map) element->destroyImpl();
            mPages.clear(); mGame.clear(); mMenu.clear();
            sRetainedRuntime = nullptr;
        }
    };
    void Element::requireSelectedRuntime()
    {
        if (!sRuntimeDomain->mSelected || sRuntimeDomain->mFrozen || sRuntimeDomain->mRetired)
            throw std::logic_error("Lua UI runtime is frozen or retired");
    }
    void Element::requireMutableRuntime() const
    {
        if (!mRuntimeDomain->mSelected || mRuntimeDomain->mFrozen || mRuntimeDomain->mRetired)
            throw std::logic_error("Lua UI element runtime is parked, frozen or retired");
    }
    Element::RetainedRuntime Element::retainRuntime()
    {
        requireSelectedRuntime();
        if (sRetainedRuntime) throw std::logic_error("Lua UI runtime is already retained");
        auto data = std::make_unique<RetainedRuntime::Data>();
        sRetainedRuntime = data.get();
        sRuntimeDomain->mFrozen = true;
        return RetainedRuntime(std::move(data));
    }
    Element::RetainedRuntime::RetainedRuntime(std::unique_ptr<Data> data) : mData(std::move(data)) {}
    Element::RetainedRuntime::~RetainedRuntime()
    { if (mData && !restore()) std::terminate(); }
    Element::RetainedRuntime::RetainedRuntime(RetainedRuntime&&) noexcept = default;
    Element::RetainedRuntime& Element::RetainedRuntime::operator=(RetainedRuntime&& other) noexcept
    {
        if (this != &other)
        {
            if (mData && !restore()) std::terminate();
            mData = std::move(other.mData);
        }
        return *this;
    }
    bool Element::RetainedRuntime::detach() noexcept
    {
        if (!mData || mData->mDetached) return false;
        mData->swap(); mData->mDetached = true;
        return true;
    }
    bool Element::RetainedRuntime::exchange() noexcept
    {
        if (!mData || !mData->mDetached) return false;
        mData->swap(); mData->mOriginalSelected = !mData->mOriginalSelected;
        return true;
    }
    bool Element::RetainedRuntime::restore() noexcept
    {
        if (!mData) return false;
        if (mData->mDetached && !mData->mOriginalSelected) mData->swap();
        sRuntimeDomain->mFrozen = false;
        mData->release(); mData.reset();
        return true;
    }
    void Element::RetainedRuntime::discard() noexcept
    {
        if (!mData) return;
        if (!mData->mDetached) { restore(); return; }
        if (mData->mOriginalSelected) exchange();
        mData->release(); mData.reset();
    }
}
