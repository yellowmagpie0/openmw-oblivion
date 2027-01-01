#include "cellstate.hpp"

#include <cmath>

#include "esmreader.hpp"
#include "esmwriter.hpp"

namespace ESM
{

    void CellState::load(ESMReader& esm)
    {
        mWaterLevel = 0;
        esm.getHNOT(mWaterLevel, "WLVL");

        mHasFogOfWar = false;
        esm.getHNOT(mHasFogOfWar, "HFOW");

        mLastRespawn.mDay = 0;
        mLastRespawn.mHour = 0;
        if (esm.peekNextSub("RESP"))
            mLastRespawn.load(esm, "RESP");

        mOblivionInteriorDeparture.reset();
        if (esm.peekNextSub("NDEP"))
        {
            TimeStamp departure{};
            departure.load(esm, "NDEP");
            if (departure.mDay < 0 || !std::isfinite(departure.mHour)
                || departure.mHour < 0 || departure.mHour >= 24)
                esm.fail("Invalid Oblivion interior departure time");
            mOblivionInteriorDeparture = departure;
        }
    }

    void CellState::save(ESMWriter& esm) const
    {
        if (mIsInterior)
            esm.writeHNT("WLVL", mWaterLevel);

        esm.writeHNT("HFOW", mHasFogOfWar);

        esm.writeHNT("RESP", mLastRespawn);
        if (mOblivionInteriorDeparture)
            esm.writeHNT("NDEP", *mOblivionInteriorDeparture);
    }

}
