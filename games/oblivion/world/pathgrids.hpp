#pragma once

#include <games/oblivion/rules/pathgriddata.hpp>

namespace MWWorld
{
    class ESMStore;

    void indexGamePathgrids(ESMStore& store);
    ESM4::PathgridService& gamePathgrids(ESMStore& store);
    const ESM4::PathgridService& gamePathgrids(const ESMStore& store);
}
