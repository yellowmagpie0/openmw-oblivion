#pragma once

#include <components/esm3/loadclas.hpp>
#include <components/esm4/loadclas.hpp>

namespace MWWorld
{
    // Fill the shared dialog's major column, then use only the required minor slots.
    // Use the same layout for character creation, actor values and skill training.
    template <class Skills, class Visitor>
    void visitOblivionMajors(Skills& skills, Visitor visit)
    {
        constexpr auto majors = std::tuple_size_v<decltype(ESM4::Class::Data::mMajorSkills)>;
        static_assert(majors <= 2 * std::tuple_size_v<decltype(ESM::Class::CLDTstruct::mSkills)>);
        for (std::size_t i = 0; i < majors; ++i)
        {
            const bool majorColumn = i < skills.size();
            visit(i, skills[i % skills.size()][majorColumn]);
        }
    }
}
