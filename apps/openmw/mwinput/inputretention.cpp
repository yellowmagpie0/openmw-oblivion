#include "inputmanagerimp.hpp"

#include <osgViewer/ViewerEventHandlers>
#include <stdexcept>
#include <tuple>

#include <components/sdlutil/sdlinputwrapper.hpp>

#include "actionmanager.hpp"
#include "bindingsmanager.hpp"
#include "controllermanager.hpp"
#include "controlswitch.hpp"
#include "gyromanager.hpp"
#include "keyboardmanager.hpp"
#include "mousemanager.hpp"
#include "sensormanager.hpp"

namespace MWInput
{
    namespace
    {
        template<class... T>
        void exchangeFields(std::tuple<T...>& state, T&... fields) noexcept
        {
            const auto outgoing = std::make_tuple(fields...);
            std::tie(fields...) = state;
            state = outgoing;
        }
    }

    struct InputManager::RetainedRuntime::Data
    {
        InputManager* owner;
        BindingsManager::RuntimeHandle bindings;
        SDLUtil::InputWrapper::RuntimeState wrapper;
        ControlSwitch switches;
        float idleTime = 0;
        bool controlsDisabled = false;
        std::tuple<float, float, int, bool, bool, float, float, int, int> mouse;
        std::tuple<bool, bool, bool, bool, bool, bool> controller{true, true, false, false, false, false};
        DirectionalQuickKeys quickKeys;
        bool gyroGuiCursor = true;
        osg::Vec3f gyroValues;
        float gyroTimer = 0;
        bool detached = false;
        bool originalSelected = true;

        explicit Data(InputManager& input)
            : owner(&input), bindings(input.mBindingsManager->prepareRuntime())
            , wrapper(input.mInputWrapper->prepareRuntime())
            , mouse(input.mMouseManager->mGuiCursorX, input.mMouseManager->mGuiCursorY,
                  0, false, true, -1.f, -1.f, 0, 0)
        {
        }

        bool select() noexcept
        {
            if (!owner || owner->mActiveCalls || !owner->mBindingsManager->exchangeRuntime(*bindings))
                return false;
            auto& input = *owner;
            input.mControlSwitch->mSwitches.swap(switches.mSwitches);
            std::swap(input.mActionManager->mTimeIdle, idleTime);
            std::swap(input.mControlsDisabled, controlsDisabled);
            auto& m = *input.mMouseManager;
            exchangeFields(mouse, m.mGuiCursorX, m.mGuiCursorY, m.mMouseWheel, m.mMouseLookEnabled, m.mGuiCursorEnabled,
                m.mLastWarpX, m.mLastWarpY, m.mMouseMoveX, m.mMouseMoveY);
            auto& c = *input.mControllerManager;
            exchangeFields(controller, c.mGamepadGuiCursorEnabled, c.mGuiCursorEnabled, c.mJoystickLastUsed, c.mGamepadMousePressed,
                c.mLeftTriggerGuiPressed, c.mRightTriggerGuiPressed);
            std::swap(quickKeys, c.mQuickKeys);
            std::swap(input.mGyroManager->mGuiCursorEnabled, gyroGuiCursor);
            std::swap(input.mSensorManager->mGyroValues, gyroValues);
            std::swap(input.mSensorManager->mGyroUpdateTimer, gyroTimer);
            input.mInputWrapper->exchangeRuntime(wrapper);
            originalSelected = !originalSelected;
            return true;
        }
    };

    InputManager::RetainedRuntime::RetainedRuntime(std::unique_ptr<Data> data) : mData(std::move(data)) {}
    InputManager::RetainedRuntime::~RetainedRuntime() { if (mData && mData->owner && !restore()) std::terminate(); }
    InputManager::RetainedRuntime::RetainedRuntime(RetainedRuntime&&) noexcept = default;
    InputManager::RetainedRuntime& InputManager::RetainedRuntime::operator=(RetainedRuntime&& other) noexcept
    {
        if (this != &other)
        {
            if (mData && mData->owner && !restore()) std::terminate();
            mData = std::move(other.mData);
        }
        return *this;
    }
    InputManager::RetainedRuntime InputManager::retainRuntime()
    {
        if (mRetainedRuntime || mActiveCalls) throw std::logic_error("Input runtime retention requires idle users");
        auto data = std::make_unique<RetainedRuntime::Data>(*this);
        mRetainedRuntime = data.get();
        return RetainedRuntime(std::move(data));
    }
    void InputManager::requireMutableRuntime() const
    {
        if (mRetainedRuntime && !mRetainedRuntime->detached)
            throw std::logic_error("Input runtime is prepared but not detached");
    }
    bool InputManager::RetainedRuntime::detach() noexcept
    {
        if (!mData || !mData->owner || mData->detached || !mData->select()) return false;
        mData->detached = true;
        return true;
    }
    bool InputManager::RetainedRuntime::exchange() noexcept
    {
        return mData && mData->detached && mData->select();
    }
    bool InputManager::RetainedRuntime::restore() noexcept
    {
        if (!mData || !mData->owner || mData->owner->mActiveCalls) return false;
        if (mData->detached && !mData->originalSelected && !mData->select()) return false;
        mData->owner->mRetainedRuntime = nullptr;
        mData.reset();
        return true;
    }
    void InputManager::RetainedRuntime::discard() noexcept
    {
        if (!mData || !mData->owner) return;
        if (mData->owner->mActiveCalls) std::terminate();
        if (!mData->detached) { restore(); return; }
        if (mData->originalSelected && !mData->select()) std::terminate();
        mData->owner->mRetainedRuntime = nullptr;
        mData.reset();
    }

    InputManager::~InputManager()
    {
        if (mRetainedRuntime) mRetainedRuntime->owner = nullptr;
    }
}
