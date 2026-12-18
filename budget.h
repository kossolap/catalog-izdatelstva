#pragma once

#include "catalog.h"
#include "pricing.h"
#include <functional>

int saveBudgetList(const std::string& catalog, const std::string& destination,
                   PrintRates rates, std::int64_t limit);
int saveBudgetList(const CatalogReader& read, const std::string& destination,
                   PrintRates rates, std::int64_t limit);
void readBudgetList(const std::string& path,
                    const std::function<void(const BookRecord&, PrintCost)>& visit);
void exportBudgetCsv(const std::string& path, const std::string& destination);
