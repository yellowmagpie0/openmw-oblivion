#pragma once

#include <components/esm/formkey.hpp>
#include <components/esm4/nativeidle.hpp>

namespace MWWorld
{
    struct IdleLoadEvent
    {
        ESM::FormRecordMetadata mMetadata;
        ESM4::NativeIdleRegistrationEvent mRegistration;
        bool mIsTES4 = false;
    };
}
