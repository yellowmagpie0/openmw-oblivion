#ifndef OPENMW_COMPONENTS_ESM4_FATIGUEEXPENDITURE_H
#define OPENMW_COMPONENTS_ESM4_FATIGUEEXPENDITURE_H

namespace ESM4
{
    // Expenditure accepts negative changes only.
    float fatigueExpenditureDebit(float currentFatigue, float requestedDelta, bool eligible = true);
}

#endif
