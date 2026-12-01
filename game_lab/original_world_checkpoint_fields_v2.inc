// SPDX-License-Identifier: MIT
// Explicit v2 schema generated from the declarations at 52dcd3c. v2 writes each
// frozen v1 record, then its worldExtra record; records new in v2 are complete.
// Field IDs and order are frozen. Transients (V2_TRANSIENT) must be empty on save.
template<class V,class T> void worldExtra(V&,T&){}
template<class V> void worldExtra(V& v,OriginalFigure& x);
template<class V> void worldExtra(V& v,OriginalFigurePopulation& x);
template<class V> void worldExtra(V& v,OriginalFigureSavedServices& x);
template<class V> void worldExtra(V& v,OriginalFigureBuildingLink::CropDelivery& x);
template<class V> void worldExtra(V& v,OriginalFigureBuildingLink& x);
template<class V> void worldExtra(V& v,OriginalFigureStoragePolicy& x);
template<class V> void worldExtra(V& v,OriginalFigureUpdateContext& x);
template<class V> void worldExtra(V& v,OriginalBuildingImageInputs& x);
template<class V> void worldExtra(V& v,OriginalBuildingUpdateInputs& x);
template<class V> void worldExtra(V& v,OriginalBuildingFormation& x);
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::Accounting& x);
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::Labor& x);
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::Trade::Partner::Relation& x);
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::Trade::Partner& x);
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::CycleTail& x);
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::DisasterServices& x);
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext& x);
template<class V> void worldExtra(V& v,OriginalCombinedProcessInputs& x);
template<class V> void worldExtra(V& v,OriginalCombinedState& x);
template<class V> void worldFields(V& v,OriginalFigureSavedServices::TraderLedger& x);
template<class V> void worldFields(V& v,OriginalFigureBuildingLink::CanalConstruction& x);
template<class V> void worldFields(V& v,OriginalFigureTradeBridge::Partner& x);
template<class V> void worldFields(V& v,OriginalFigureTradeBridge& x);
template<class V> void worldFields(V& v,OriginalBuildingUpdateContext::Accounting::Buckets& x);
template<class V> void worldFields(V& v,OriginalBuildingUpdateContext::Trade::Partner::ResourceAccess& x);
template<class V> void worldFields(V& v,OriginalBuildingUpdateContext::CycleTail::PopulationHistory& x);
template<class V> void worldFields(V& v,OriginalBuildingUpdateContext::HouseRegistry& x);
template<class V> void worldFields(V& v,OriginalBuildingMonumentRecord& x);
template<class V> void worldFields(V& v,OriginalBuildingSentimentTaxTable& x);
template<class V> void worldFields(V& v,OriginalPostFigureRecordScalars& x);
template<class V> void worldFields(V& v,OriginalCanalMaterialRequest& x);
template<class V> void worldFields(V& v,OriginalCanalCartOrder& x);
template<class V> void worldFields(V& v,OriginalPalaceTimberOrder& x);
template<class V> void worldFields(V& v,OriginalPalaceWork& x);
template<class V> void worldFields(V& v,OriginalCanalWork& x);
template<class V> void worldFields(V& v,OriginalScenarioGoal& x);
template<class V> void worldFields(V& v,OriginalCampaignIdentity& x);
template<class V> void worldExtra(V& v,OriginalFigure& x){const auto fields=v.evolvingRecord(7,8,x.palaceCompletedJobs?8:7);v.field(1,x.traderTransactionMode);v.field(2,x.traderTransactionTimer);v.field(3,x.traderSold);v.field(4,x.traderLedgerIndex);v.field(5,x.marketPickupCount);v.field(6,x.marketPickupSources);v.field(7,x.marketPickupAmounts);if(fields>=8)v.field(8,x.palaceCompletedJobs);}
template<class V> void worldExtra(V& v,OriginalFigurePopulation& x){v.record(1);v.field(1,x.rehousedExcess);}
template<class V> void worldExtra(V& v,OriginalFigureSavedServices& x){v.record(1);v.field(1,x.traderLedgers);}
template<class V> void worldExtra(V& v,OriginalFigureBuildingLink::CropDelivery& x){v.record(3);v.field(1,x.progress);v.field(2,x.monthly);v.field(3,x.harvestYield);}
template<class V> void worldExtra(V& v,OriginalFigureBuildingLink& x){v.record(9);v.field(1,x.canalConstruction);v.field(2,x.canalPartWorker);v.field(3,x.canalCampWorkers);v.field(4,x.stallSupplier);v.field(5,x.marketFoodPolicy);v.field(6,x.marketFoodGrade);v.field(7,x.nextBuilding);v.field(8,x.quarryCartCount);v.field(9,x.traderPriceBonus);}
template<class V> void worldExtra(V& v,OriginalFigureStoragePolicy& x){v.record(1);v.field(1,x.tradeCursor);}
template<class V> void worldExtra(V& v,OriginalFigureUpdateContext& x){v.record(29);v.field(1,x.routeTerrainClasses);v.field(2,x.quarryRoadDistance);v.field(3,x.stoneArrivalDestinationHypothesis);v.field(4,x.tradeBridge);v.field(5,x.wellRankedReturn);v.field(6,x.house6RoadVirtualHypothesis);v.field(7,x.flameSpeed3EligibleHypothesis);v.field(8,x.animalRegion);v.field(9,x.animalRegistry);v.field(10,x.effectViewportCenter);v.field(11,x.effectViewportRequired);v.field(12,x.inspectorFireRegistry);v.field(13,x.inspectorFireFields);v.field(14,x.canalWorkDuration);v.field(15,x.canalWorkPhase);v.field(16,x.canalWaitingParts);v.field(17,x.canalAssignedJobs);v.field(18,x.canalTravelJobs);v.field(19,x.canalActiveJobs);v.field(20,x.canalJobRoads);v.field(21,x.canalCompletionRoots);v.field(22,x.traderStationGoodsHypothesis);v.field(23,x.traderExportLimitHypothesis);v.field(24,x.stationPartialReturnHypothesis);v.field(25,x.stallFoodPickupEmptyHypothesis);v.field(26,x.stallParents);v.field(27,x.marketClockReads);v.field(28,x.marketClockCursor);v.field(29,x.traderScenarioNetworkMode);}
template<class V> void worldExtra(V& v,OriginalBuildingImageInputs& x){v.record(1);v.field(1,x.fillArt);}
template<class V> void worldExtra(V& v,OriginalBuildingUpdateInputs& x){v.record(3);v.field(1,x.serialLowWord);v.field(2,x.sentimentFoodDelay);v.field(3,x.sentimentBuildingWeight);}
template<class V> void worldExtra(V& v,OriginalBuildingFormation& x){v.record(1);v.field(1,x.animalCenter);}
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::Accounting& x){v.record(1);v.field(1,x.buckets);}
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::Labor& x){v.record(13);v.field(1,x.sentimentReached350);v.field(2,x.previousSentiment);v.field(3,x.monthlyFoodConsumed);v.field(4,x.debtMonths);v.field(5,x.monthlyTimerActive);v.field(6,x.monthlyTimerRemaining);v.field(7,x.sentimentTaxable);v.field(8,x.sentimentShortages);v.field(9,x.sentimentReason);v.field(10,x.sentimentEventAdjustment);v.field(11,x.sentimentHouseRating);v.field(12,x.sentimentBuildingPercent);v.field(13,x.sentimentNoticeDirty);}
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::Trade::Partner::Relation& x){v.record(2);v.field(1,x.price);v.field(2,x.previousPrice);}
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::Trade::Partner& x){v.record(3);v.field(1,x.quotaUsed);v.field(2,x.basePrice);v.field(3,x.access);}
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::CycleTail& x){v.record(13);v.field(1,x.populationHistory);v.field(2,x.healthHighPopulation);v.field(3,x.healthHerbalistPopulation);v.field(4,x.healthScratch11392);v.field(5,x.healthScratch12067);v.field(6,x.monthlyProduction);v.field(7,x.previousMonthArrivals);v.field(8,x.monthlyStatistics);v.field(9,x.annualUiFlag);v.field(10,x.annualManagerFlag);v.field(11,x.annualHouseRegistryFlag);v.field(12,x.annualHousePopulation);v.field(13,x.annualElitePopulation);}
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext::DisasterServices& x){v.record(3);v.field(1,x.fireNotices);v.field(2,x.fireNoticeCooldown);v.field(3,x.destroyedSlotUnreservedHypothesis);}
template<class V> void worldExtra(V& v,OriginalBuildingUpdateContext& x){v.record(21);v.field(1,x.inactiveHouseRegistryHypothesis);v.field(2,x.freshFigureHeapZero);v.field(3,x.farmerClockReads);v.field(4,x.farmerClockCursor);v.field(5,x.serviceCombinedRating);v.field(6,x.stationNetworkMode);v.field(7,x.warehouseFoodFlags);v.field(8,x.warehouseResourceFlags);v.field(9,x.houseRegistry);v.field(10,x.monumentRegistry);v.field(11,x.monumentDefinitions);v.field(12,x.monthlyRolloverHypotheses);v.field(13,x.partnerEventHypotheses);v.field(14,x.landTraderDispatch);v.field(15,x.scenarioPartnerConflict);v.field(16,x.previousYearProduction);v.field(17,x.sentimentHypotheses);v.field(18,x.sentimentTaxTable);v.field(19,x.scenarioMonthCounter);v.field(20,x.harvestFestivalDeity);v.field(21,x.harvestYieldHostRounding);}
template<class V> void worldExtra(V& v,OriginalCombinedProcessInputs& x){v.record(18);v.field(1,x.freshFigureHeapZero);v.field(2,x.animalSpawnMissHypothesis);v.field(3,x.animalRegistryOrderHypothesis);v.field(4,x.singleMillFoodHypothesis);v.field(5,x.stationCargoDeniedHypothesis);v.field(6,x.stallFoodPickupEmptyHypothesis);v.field(7,x.wellRankedReturn);v.field(8,x.house6RoadVirtualHypothesis);v.field(9,x.traderExportLimitHypothesis);v.field(10,x.stationPartialReturnHypothesis);v.field(11,x.destroyedSlotUnreservedHypothesis);v.field(12,x.inactiveHouseRegistryHypothesis);v.field(13,x.sentimentHypotheses);v.field(14,x.partnerEventHypotheses);v.field(15,x.landTraderDispatch);v.field(16,x.monthlyRolloverHypotheses);v.field(17,x.savedFlameAnimationFromCell);v.field(18,x.savedRuinRoadIdentity);}
template<class V> void worldExtra(V& v,OriginalCombinedState& x){v.record(5);v.field(1,x.canalWork);v.field(2,x.resourceRedraws);v.field(3,x.activeGoals);v.field(4,x.goalCompletionObserved);v.field(5,x.palaceWork);}
template<class V> void worldFields(V& v,OriginalFigureSavedServices::TraderLedger& x){v.record(6);v.field(1,x.sold);v.field(2,x.purchased);v.field(3,x.soldGoods);v.field(4,x.purchasedGoods);v.field(5,x.income);v.field(6,x.expense);}
template<class V> void worldFields(V& v,OriginalFigureBuildingLink::CanalConstruction& x){const auto fields=v.evolvingRecord(7,9,x.palaceRedrawDelay?9:x.palaceLaborBalance?8:7);v.field(1,x.phase);v.field(2,x.animationTick);v.field(3,x.workTicks);v.field(4,x.crossingHeight);v.field(5,x.materialBalance);v.field(6,x.remainingResetFieldsZero);v.field(7,x.resourceFlags);if(fields>=8)v.field(8,x.palaceLaborBalance);if(fields>=9)v.field(9,x.palaceRedrawDelay);}
template<class V> void worldFields(V& v,OriginalFigureTradeBridge::Partner& x){v.record(13);v.field(1,x.kind);v.field(2,x.faction);v.field(3,x.blocked);v.field(4,x.enabled);v.field(5,x.relationState);v.field(6,x.buys);v.field(7,x.sells);v.field(8,x.quota);v.field(9,x.quotaBonus);v.field(10,x.quotaUsed);v.field(11,x.basePrice);v.field(12,x.price);v.field(13,x.previousPrice);}
template<class V> void worldFields(V& v,OriginalFigureTradeBridge& x){const auto fields=v.evolvingRecord(5,6,x.importExpense?6:5);v.field(1,x.partners);v.field(2,x.currentFaction);v.field(3,x.exportIncome);v.field(4,x.changed);v.field(5,x.noGodPriceEffects);if(fields>=6)v.field(6,x.importExpense);}
template<class V> void worldFields(V& v,OriginalBuildingUpdateContext::Accounting::Buckets& x){v.record(29);v.field(1,x.tribute);v.field(2,x.otherIncome11440);v.field(3,x.otherIncome11061);v.field(4,x.exports);v.field(5,x.expense11400);v.field(6,x.expense11161);v.field(7,x.expense10534);v.field(8,x.expense10514);v.field(9,x.imports);v.field(10,x.priorTax);v.field(11,x.priorWages);v.field(12,x.priorExports);v.field(13,x.priorImports);v.field(14,x.priorExpense10514);v.field(15,x.priorExpense11400);v.field(16,x.priorExpense11161);v.field(17,x.priorExpense10534);v.field(18,x.priorIncome11440);v.field(19,x.priorIncome11061);v.field(20,x.priorTribute);v.field(21,x.taxScratchA);v.field(22,x.taxScratchB);v.field(23,x.misc11125);v.field(24,x.priorMisc11121);v.field(25,x.reset11109);v.field(26,x.reset11113);v.field(27,x.reset11133);v.field(28,x.reset11137);v.field(29,x.reset10526);}
template<class V> void worldFields(V& v,OriginalBuildingUpdateContext::Trade::Partner::ResourceAccess& x){v.record(4);v.field(1,x.buy);v.field(2,x.sell);v.field(3,x.production);v.field(4,x.sourceGrid);}
template<class V> void worldFields(V& v,OriginalBuildingUpdateContext::CycleTail::PopulationHistory& x){v.record(3);v.field(1,x.values);v.field(2,x.cursor);v.field(3,x.count);}
template<class V> void worldFields(V& v,OriginalBuildingUpdateContext::HouseRegistry& x){v.record(2);v.field(1,x.population);v.field(2,x.date);}
template<class V> void worldFields(V& v,OriginalBuildingMonumentRecord& x){v.record(9);v.field(1,x.slot);v.field(2,x.type);v.field(3,x.state);v.field(4,x.part);v.field(5,x.identity);v.field(6,x.phase);v.field(7,x.stage);v.field(8,x.orientation);v.field(9,x.completionAnnounced);}
template<class V> void worldFields(V& v,OriginalBuildingSentimentTaxTable& x){v.record(2);v.field(1,x.rates);v.field(2,x.values);}
template<class V> void worldFields(V& v,OriginalPostFigureRecordScalars& x){v.record(7);v.field(1,x.field0x10);v.field(2,x.field0x14);v.field(3,x.field0x18);v.field(4,x.field0x1C);v.field(5,x.field0x20);v.field(6,x.field0x24);v.field(7,x.field0x28);}
template<class V> void worldFields(V& v,OriginalCanalMaterialRequest& x){v.record(5);v.field(1,x.part);v.field(2,x.stage);v.field(3,x.resource);v.field(4,x.amount);v.field(5,x.carts);}
template<class V> void worldFields(V& v,OriginalCanalCartOrder& x){v.record(3);v.field(1,x.cart);v.field(2,x.warehouse);v.field(3,x.loaded);}
template<class V> void worldFields(V& v,OriginalCanalWork& x){v.record(23);v.field(1,x.plannedParts);v.field(2,x.phaseZeroDurations);v.field(3,x.phaseOneDurations);v.field(4,x.phaseTwoDurations);v.field(5,x.phaseOnePlan);v.field(6,x.phaseTwoPlan);v.field(7,x.phaseThreePlan);v.field(8,x.phaseFourPlan);v.field(9,x.phaseOneWorkerStage);v.field(10,x.profile);v.field(11,x.waitingParts);v.field(12,x.waitingPhases);v.field(13,x.assignedJobs);v.field(14,x.travelJobs);v.field(15,x.activeJobs);v.field(16,x.containersBound);v.field(17,x.materialRequests);v.field(18,x.cartOrders);v.field(19,x.isolatedPhaseOneImage);v.field(20,x.phaseTwoImageBase);v.field(21,x.completedImageBase);v.field(22,x.roadParts);v.field(23,x.redraws);}
template<class V> void worldFields(V& v,OriginalScenarioGoal& x){v.record(4);v.field(1,x.kind);v.field(2,x.selector);v.field(3,x.target);v.field(4,x.current);}
template<class V> void worldFields(V& v,OriginalCampaignIdentity& x){v.record(2);v.field(1,x.relativePath);v.field(2,x.currentMission);}
template<class V> void worldFields(V& v,OriginalCampaignEntryServices& x){v.record(3);v.field(1,x.waterMode);v.field(2,x.allocationSerial);v.field(3,x.serviceGrid);}
template<class V> void worldFields(V& v,OriginalCampaignOpeningBinding& x){v.record(6);v.field(1,x.assets);v.field(2,x.mission);v.field(3,x.difficulty);v.field(4,x.missionClock);v.field(5,x.initialSession);v.field(6,x.transition);}
template<class V> void worldFields(V& v,OriginalPlayerBuiltScene& x){v.record(5);v.field(1,x.seed);v.field(2,x.footprints);v.field(3,x.liveTypeCounts);v.field(4,x.slotTypes);v.field(5,x.liveSizedRecords);}
template<class V> void worldFields(V& v,OriginalPalaceTimberOrder& x){v.record(3);v.field(1,x.cart);v.field(2,x.warehouse);v.field(3,x.parts);}
template<class V> void worldFields(V& v,OriginalPalaceWork& x){const auto fields=v.evolvingRecord(4,20,x.stageOnePhaseThreeImages?20:x.stageTwoDurations?19:x.stageOnePhaseTwoImages?18:x.stageOneDurations?17:!x.stageOneActive.empty()?16:!x.stageOneTravel.empty()?15:x.stageOneJobs?14:x.foundationCenterImage?13:x.foundationPhaseOneImages?12:x.foundationPositions?11:x.foundationDurations?10:!x.carpenterActive.empty()?9:!x.carpenterTravel.empty()?8:x.timberJobs?7:!x.timberBalances.empty()?6:!x.timberOrders.empty()?5:4);v.field(1,x.timberParts);v.field(2,x.automaticParts);v.field(3,x.timberQueue);v.field(4,x.profile);if(fields>=5)v.field(5,x.timberOrders);if(fields>=6)v.field(6,x.timberBalances);if(fields>=7)v.field(7,x.timberJobs);if(fields>=8)v.field(8,x.carpenterTravel);if(fields>=9)v.field(9,x.carpenterActive);if(fields>=10)v.field(10,x.foundationDurations);if(fields>=11)v.field(11,x.foundationPositions);if(fields>=12)v.field(12,x.foundationPhaseOneImages);if(fields>=13)v.field(13,x.foundationCenterImage);if(fields>=14)v.field(14,x.stageOneJobs);if(fields>=15)v.field(15,x.stageOneTravel);if(fields>=16)v.field(16,x.stageOneActive);if(fields>=17)v.field(17,x.stageOneDurations);if(fields>=18)v.field(18,x.stageOnePhaseTwoImages);if(fields>=19)v.field(19,x.stageTwoDurations);if(fields>=20)v.field(20,x.stageOnePhaseThreeImages);}
