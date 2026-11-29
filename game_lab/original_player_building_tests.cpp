// SPDX-License-Identifier: MIT
#include "original_player_building.hpp"
#include <climits>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
static void need(bool b,const char* message){if(!b)throw std::runtime_error(message);}
int main(){
    OriginalBuildingUpdateContext city(OriginalBuildingUpdateScope::AdmittedTicks,true);
    city.treasury=100;city.accounting.emplace();auto& a=*city.accounting;a.buckets.emplace();
    a.buckets->expense10534=7;a.expensesOther=12;a.wagesPaid=3;a.incomeOther=20;
    a.taxReceived=4;a.taxOther=1;a.treasuryStart=80;a.incomeReceived=9;a.expensesPaid=2;
    need(originalPlayerBuildingCharge(city,16),"construction charge accepted");
    need(*city.treasury==84&&a.buckets->expense10534==23&&a.expensesOther==28&&
         a.income==25&&a.expenses==31&&a.profit==-6&&a.actualProfit==7&&a.treasuryForecast==74,
         "construction charge updates bucket and derived ledger");
    const auto before=city;need(!originalPlayerBuildingCharge(city,-1)&&city.treasury==before.treasury&&
        city.accounting->buckets->expense10534==before.accounting->buckets->expense10534,"negative price is atomic");
    city.accounting->buckets.reset();const auto money=city.treasury;
    need(!originalPlayerBuildingCharge(city,1)&&city.treasury==money,"missing bucket is atomic");
    city.accounting->buckets.emplace();city.treasury=INT32_MIN;
    need(originalPlayerBuildingCharge(city,1)&&*city.treasury==INT32_MAX,"original 32-bit arithmetic wraps");
    std::cout<<"{\"passed\":true,\"construction_ledger_checks\":4}\n";
}
