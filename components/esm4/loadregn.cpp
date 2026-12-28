#include "tes4layout.hpp"
/*
  Copyright (C) 2015-2016, 2018, 2020-2021 cc9cii

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.

  cc9cii cc9c@iinet.net.au

  Much of the information on the data structures are based on the information
  from Tes4Mod:Mod_File_Format and Tes5Mod:File_Formats but also refined by
  trial & error.  See http://en.uesp.net/wiki for details.

*/
#include "loadregn.hpp"

#include <cmath>
#include <stdexcept>

#include "reader.hpp"
//#include "writer.hpp"

void ESM4::Region::load(ESM4::Reader& reader)
{
    *this = {};
    mId = reader.getFormIdFromHeader();
    mFlags = reader.hdr().record.flags;

    while (reader.getSubRecordHeader())
    {
        const ESM4::SubRecordHeader& subHdr = reader.subRecordHeader();
        switch (subHdr.typeId)
        {
            case ESM::fourCC("EDID"):
                reader.getZString(mEditorId);
                break;
            case ESM::fourCC("RCLR"):
                reader.get(mColour);
                break;
            case ESM::fourCC("WNAM"):
                reader.getFormId(mWorldId);
                break;
            case ESM::fourCC("ICON"):
                reader.getZString(mShader);
                break;
            case ESM::fourCC("RPLI"):
                if (subHdr.dataSize != sizeof(std::uint32_t))
                    throw std::runtime_error("ESM4::REGN RPLI has an invalid size");
                reader.get(mAreas.emplace_back().mEdgeFalloff);
                break;
            case ESM::fourCC("RPLD"):
            {
                constexpr auto pointSize = 2 * sizeof(float);
                if (subHdr.dataSize % pointSize != 0)
                    throw std::runtime_error("ESM4::REGN RPLD has an incomplete point");
                if (mAreas.empty() || !mAreas.back().mPoints.empty())
                    mAreas.emplace_back();
                auto& points = mAreas.back().mPoints;
                points.resize(subHdr.dataSize / pointSize);
                for (Point& point : points)
                {
                    reader.get(point.mX);
                    reader.get(point.mY);
                    if (!std::isfinite(point.mX) || !std::isfinite(point.mY))
                        throw std::runtime_error("ESM4::REGN RPLD has a non-finite point");
                }
                break;
            }
            case ESM::fourCC("RDAT"):
                reader.get(mData);
                break;
            case ESM::fourCC("RDMP"):
            {
                if (mData.type != RDAT_Map)
                    throw std::runtime_error("REGN unexpected data type");
                reader.getLocalizedString(mMapName);
                // Later RDAT blocks (for instance, sound) have their own priority.
                mMapPriority = mData.priority;
                break;
            }
            // FO3 only 2: DemoMegatonSound and DC01 (both 0 RDMD)
            // FONV none
            case ESM::fourCC("RDMD"): // music type; 0 default, 1 public, 2 dungeon
            {
                if (subHdr.dataSize != sizeof(mMusicType))
                    throw std::runtime_error("ESM4::REGN RDMD has an invalid size");
                reader.get(mMusicType);
                break;
            }
            case ESM::fourCC("RDMO"): // not seen in FO3/FONV?
            {
                // std::cout << "REGN " << ESM::printName(subHdr.typeId) << " skipping..."
                // << subHdr.dataSize << std::endl;
                reader.skipSubRecordData();
                break;
            }
            case ESM::fourCC("RDSD"): // Possibly the same as RDSA
            {
                if (mData.type != RDAT_Sound)
                    throw std::runtime_error(
                        "ESM4::REGN::load - unexpected data type " + ESM::printName(subHdr.typeId));

                constexpr std::size_t encodedSize = 12;
                if (subHdr.dataSize % encodedSize != 0)
                    throw std::runtime_error("ESM4::REGN RDSD has an invalid size");
                std::size_t numSounds = subHdr.dataSize / encodedSize;
                mSounds.resize(numSounds);
                for (std::size_t i = 0; i < numSounds; ++i)
                {
                    reader.getFormId(mSounds[i].sound);
                    reader.get(mSounds[i].flags);
                    reader.get(mSounds[i].chance);
                }

                break;
            }
            case ESM::fourCC("RDWT"):
            {
                if (mData.type != RDAT_Weather || subHdr.dataSize % Tes4Layout::WeatherChanceSize != 0)
                    throw std::runtime_error("ESM4::REGN RDWT has an invalid data type or size");
                for (std::uint32_t read = 0; read < subHdr.dataSize; read += Tes4Layout::WeatherChanceSize)
                {
                    WeatherChance weather;
                    reader.getFormId(weather.weather);
                    reader.get(weather.chance);
                    mWeather.push_back(weather);
                }
                break;
            }
            case ESM::fourCC("RDGS"): // Only in Oblivion? (ToddTestRegion1) // formId
            case ESM::fourCC("RDSA"):
            case ESM::fourCC("RDOT"): // formId
            case ESM::fourCC("RDID"): // FONV
            case ESM::fourCC("RDSB"): // FONV
            case ESM::fourCC("RDSI"): // FONV
            case ESM::fourCC("NVMI"): // TES5
            case ESM::fourCC("ANAM"): // FO4
            case ESM::fourCC("RLDM"): // FO4
                // RDAT skipping... following is a map
                // RDMP skipping... map name
                //
                // RDAT skipping... following is weather
                // RDWT skipping... weather data
                //
                // RDAT skipping... following is sound
                // RDMD skipping... unknown, maybe music data
                //
                // RDSD skipping... unknown, maybe sound data
                //
                // RDAT skipping... following is grass
                // RDGS skipping... unknown, maybe grass

                reader.skipSubRecordData();
                break;
            default:
                throw std::runtime_error("ESM4::REGN::load - Unknown subrecord " + ESM::printName(subHdr.typeId));
        }
    }
}

// void ESM4::Region::save(ESM4::Writer& writer) const
//{
// }

bool ESM4::Region::contains(double x, double y) const
{
    // RPLD polygons are independent areas. A half-open Y interval
    // counts the ray crossing at a shared vertex just once.
    for (const Area& area : mAreas)
    {
        if (area.mPoints.size() < 3)
            continue;
        bool inside = false;
        Point a = area.mPoints.back();
        for (const Point b : area.mPoints)
        {
            if ((a.mY > y) != (b.mY > y)
                && x < a.mX + (y - a.mY) * (double(b.mX) - a.mX) / (double(b.mY) - a.mY))
                inside = !inside;
            a = b;
        }
        if (inside)
            return true;
    }
    return false;
}

void ESM4::Region::blank()
{
    *this = {};
}
