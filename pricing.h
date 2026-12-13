#pragma once

#include "record.h"
#include <cstdint>

struct PrintRates
{
    int blackAndWhite = 100;
    int color = 500;
};

struct PrintCost
{
    std::int64_t copy;
    std::int64_t run;
};

PrintCost printingCost(const BookRecord& book, PrintRates rates);
std::int64_t printingCopyCost(const BookRecord& book, PrintRates rates);
