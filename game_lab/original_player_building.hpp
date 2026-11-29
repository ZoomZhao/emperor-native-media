// SPDX-License-Identifier: MIT
#pragma once
#include "original_building_update.hpp"

namespace game_lab {
// 4B25CF -> 591AC0(price,4) -> 591BC0. The caller determines the price
// from the installed building model and applies this to a private candidate.
// Missing ledger inputs and negative prices publish no writes.
inline bool originalPlayerBuildingCharge(OriginalBuildingUpdateContext& city,int32_t price){
    if(price<0||!city.treasury||!city.accounting||!city.accounting->buckets)return false;
    auto accounting=*city.accounting;
    auto& bucket=accounting.buckets->expense10534;
    bucket=originalBuildingAdd32(bucket,price);
    accounting.expensesOther=originalBuildingAdd32(accounting.expensesOther,price);
    accounting.income=originalBuildingAdd32(accounting.incomeOther,originalBuildingAdd32(accounting.taxReceived,accounting.taxOther));
    accounting.expenses=originalBuildingAdd32(accounting.expensesOther,accounting.wagesPaid);
    accounting.actualProfit=originalBuildingSub32(accounting.incomeReceived,accounting.expensesPaid);
    accounting.profit=originalBuildingSub32(accounting.income,accounting.expenses);
    accounting.treasuryForecast=originalBuildingAdd32(accounting.treasuryStart,accounting.profit);
    const auto treasury=originalBuildingSub32(*city.treasury,price);
    *city.accounting=std::move(accounting);*city.treasury=treasury;
    return true;
}
} // namespace game_lab
