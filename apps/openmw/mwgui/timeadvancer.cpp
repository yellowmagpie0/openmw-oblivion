#include "timeadvancer.hpp"

namespace MWGui
{
    TimeAdvancer::TimeAdvancer()
        : mRunning(false)
        , mCurHour(0)
        , mHours(1)
        , mInterruptAt(-1)
        , mRemainingTime(sProgressStepDelay)
    {
    }

    void TimeAdvancer::run(int hours, int interruptAt)
    {
        mHours = hours;
        mCurHour = 0;
        mInterruptAt = interruptAt;
        mRemainingTime = sProgressStepDelay;

        mRunning = true;
    }

    void TimeAdvancer::stop()
    {
        mRunning = false;
    }

    void TimeAdvancer::onFrame(float dt)
    {
        if (!mRunning)
            return;

        if (mCurHour == mInterruptAt)
        {
            stop();
            eventInterrupted();
            return;
        }

        mRemainingTime -= dt;

        while (mRunning && mRemainingTime <= 0)
        {
            mRemainingTime += sProgressStepDelay;
            ++mCurHour;

            if (mCurHour <= mHours)
                eventProgressChanged(mCurHour, mHours);
            else
            {
                stop();
                eventFinished();
                return;
            }
        }
    }

    int TimeAdvancer::getHours() const
    {
        return mHours;
    }

    bool TimeAdvancer::isRunning() const
    {
        return mRunning;
    }
}
