#pragma once

namespace MWInput
{
    // The original Morrowind settings window shares one binding slot
    // between keyboard and mouse. Other windows may edit them separately.
    enum class BindingDevice
    {
        KeyboardAndMouse,
        Keyboard,
        Mouse,
        Controller,
    };
}
