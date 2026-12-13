#include "pricing.h"
#include <limits>
#include <stdexcept>

std::int64_t printingCopyCost(const BookRecord& book, PrintRates rates)
{
    if (rates.blackAndWhite < 0 || rates.color < 0 || book.blackAndWhitePages < 0 ||
        book.colorPages < 0 || book.printRun <= 0)
        throw std::runtime_error("Проверьте тарифы, страницы и тираж.");
    return std::int64_t(book.blackAndWhitePages) * rates.blackAndWhite +
                      std::int64_t(book.colorPages) * rates.color;
}

PrintCost printingCost(const BookRecord& book, PrintRates rates)
{
    const auto copy = printingCopyCost(book, rates);
    if (copy > std::numeric_limits<std::int64_t>::max() / book.printRun)
        throw std::runtime_error("Стоимость тиража слишком велика.");
    return {copy, copy * book.printRun};
}

