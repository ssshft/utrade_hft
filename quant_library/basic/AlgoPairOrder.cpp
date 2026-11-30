#include "AlgoPairOrder.h"
#include "SpreadManager.h"
#include "AccountManager.h"
#include "QuantTrade.h"
#include "Convert.h"


AlgoPairOrder::AlgoPairOrder() : BaseAlgoOrder() {
    algoType = stra::AlgoType_PairTrading;
}

PairOrder AlgoPairOrder::GetTargetPairOrder(stra::TradingType tradingTypeOrder, stra::TradingType tradingTypeOffset, int64_t pairOrderId) {
    PairOrder pairOrder;
    if (fundVerifyFailedFlag && (tradingTypeOffset == stra::OPEN_SHORT || tradingTypeOffset == stra::OPEN_LONG)){
        LOG_WARN("未报单: 验资失败标记 fundVerifyFailedFlag 为真，本次禁止开仓 tradingTypeOrder:{} tradingTypeOffset:{} pairInstrumentKey:{}",
                 stra::TradingTypeEnum2Str[tradingTypeOrder], stra::TradingTypeEnum2Str[tradingTypeOffset], pairInstrumentKey);
        return pairOrder;
    }

    // check para
    if (!passInfoParameterCheck()) {
        LOG_ERROR("{} contract info parameter error, please check!", pairInstrumentKey);
        return pairOrder;
    }

    bool zeroPriceTickFlag = false;
    double tempOrgSpread = 0;
    if (activePriceTickFlag){
        // 如果主动腿报单有tick调整, 则初始化一个在一档挂单的pairOrder参数
        zeroPriceTickFlag = false;
        tempOrgSpread = 0;
    }
    double expectActiveVolume = GetExpectActiveVolume();
    double lockedSpread = GetLockedSpread();
    dbp::DbpData* pdata = SpreadManager::Instance().GetSpread(pairInstrumentKey);
    if (!pdata) {
        LOG_WARN("cannot get spread pairInstrumentKey:{}", pairInstrumentKey);
        return pairOrder;
    }
    double tempSpread;
    double tempVolume;
    double startSpread;
    double endSpread;
    double startVolume;
    double endVolume;
    bool swch;
    // 判断价格波动是否在接受范围内
    if ((ttPriceTrendProtectFlag && tradingTypeOrder == stra::TAKER_TAKER) || (mtPriceTrendProtectFlag && tradingTypeOrder == stra::MAKER_TAKER)) {
        double midPrice = (pdata->activeAskPrice[0] + pdata->activeBidPrice[0]) / 2;
        if (tradingTypeOffset == stra::OPEN_SHORT || tradingTypeOffset == stra::CLOSE_LONG) {
            // activeDirection = L
            //if (midPrice / pdata->activePriceTema - 1 < -0.005) {
            if (midPrice / pdata->activePriceTema - 1 < -0.003) {
                LOG_INFO("midPrice / pdata->activePriceTema - 1 < -0.003  midPrice:{}  activePriceTema:{}", midPrice, pdata->activePriceTema);
                return pairOrder;
            }
        } 
        else if(tradingTypeOffset == stra::OPEN_LONG || tradingTypeOffset == stra::CLOSE_SHORT){
            // activeDirection = S
            //if (midPrice / pdata->activePriceTema - 1 > 0.005) {
            if (midPrice / pdata->activePriceTema - 1 > 0.003) {
                LOG_INFO("midPrice / pdata->activePriceTema - 1 > 0.003  midPrice:{}  activePriceTema:{}", midPrice, pdata->activePriceTema);
                return pairOrder;
            }
        }
    }

    // ask --- bid
    if ((pdata->passiveAskPrice[0] / pdata->passiveBidPrice[0] - 1 > 0.0015) && (pdata->passiveAskPrice[0] - pdata->passiveBidPrice[0] > 2.5 * passiveInfo.tickSize)) {
        LOG_INFO("ask --- bid too big! instrumentKey:{} passiveAskPrice1:{} passiveBidPrice1:{}", pairInstrumentKey, pdata->passiveAskPrice[0], pdata->passiveBidPrice[0]);
        return pairOrder;
    }

    // filter passive amount < active amount
    /*
    if (tradingTypeOrder == stra::MAKER_TAKER) {
        if (tradingTypeOffset == stra::OPEN_SHORT) {
            double activeBidAmount1 = 0.0;
            if (activeInfo.calcType == 0) {
                activeBidAmount1 = pdata->activeBidVolume[0] * pdata->activeBidPrice[0] * activeInfo.value;
            }
            else if (activeInfo.calcType == 1) {
                activeBidAmount1 = pdata->activeBidVolume[0] * activeInfo.value;
            }

            double passiveBidAmount1 = 0.0;
            if (passiveInfo.calcType == 0) {
                passiveBidAmount1 = pdata->passiveBidVolume[0] * pdata->passiveBidPrice[0] * passiveInfo.value;
            }
            else if (passiveInfo.calcType == 1) {
                passiveBidAmount1 = pdata->passiveBidVolume[0] * passiveInfo.value;
            }

            if (activeBidAmount1 >= passiveBidAmount1) {
                LOG_INFO("pdata->activeBidAmount1 >= pdata->passiveBidAmount1 instrumentKey:{} tradingTypeOffset:{} activeBidAmount1:{} passiveBidAmount1:{}", pairInstrumentKey, stra::TradingTypeEnum2Str[tradingTypeOffset], activeBidAmount1, passiveBidAmount1);
                return pairOrder;
            }
        }
        else if (tradingTypeOffset == stra::OPEN_LONG) {
            double activeAskAmount1 = 0.0;
            if (activeInfo.calcType == 0) {
                activeAskAmount1 = pdata->activeAskVolume[0] * pdata->activeAskPrice[0] * activeInfo.value;
            }
            else if (activeInfo.calcType == 1) {
                activeAskAmount1 = pdata->activeAskVolume[0] * activeInfo.value;
            }

            double passiveAskAmount1 = 0.0;
            if (passiveInfo.calcType == 0) {
                passiveAskAmount1 = pdata->passiveAskVolume[0] * pdata->passiveAskPrice[0] * passiveInfo.value;
            }
            else if (passiveInfo.calcType == 1) {
                passiveAskAmount1 = pdata->passiveAskVolume[0] * passiveInfo.value;
            }
            
            if (activeAskAmount1 >= passiveAskAmount1) {
                LOG_INFO("pdata->activeAskAmount1 >= pdata->passiveAskAmount1 instrumentKey:{} tradingTypeOffset:{} activeAskAmount1:{} passiveAskAmount1:{}", pairInstrumentKey, stra::TradingTypeEnum2Str[tradingTypeOffset], activeAskAmount1, passiveAskAmount1);
                return pairOrder;
            }
        }
    }
    */


    if (tradingTypeOrder == stra::TAKER_TAKER) {
        if (tradingTypeOffset == stra::OPEN_SHORT) {
            startSpread = ttOSStartSpread;
            endSpread = ttOSEndSpread;
            startVolume = ttOSStartVolume;
            endVolume = ttOSEndVolume;
            swch = ttOSSwitch;
        } 
        else if (tradingTypeOffset == stra::CLOSE_SHORT) {
            startSpread = ttCSStartSpread;
            endSpread = ttCSEndSpread;
            startVolume = ttCSStartVolume;
            endVolume = ttCSEndVolume;
            swch = ttCSSwitch;
        } 
        else if (tradingTypeOffset == stra::OPEN_LONG) {
            startSpread = ttOLStartSpread;
            endSpread = ttOLEndSpread;
            startVolume = ttOLStartVolume;
            endVolume = ttOLEndVolume;
            swch = ttOLSwitch;
        } 
        else if (tradingTypeOffset == stra::CLOSE_LONG) {
            startSpread = ttCLStartSpread;
            endSpread = ttCLEndSpread;
            startVolume = ttCLStartVolume;
            endVolume = ttCLEndVolume;
            swch = ttCLSwitch;
        }
    } 
    else if (tradingTypeOrder == stra::MAKER_TAKER) {
        if (tradingTypeOffset == stra::OPEN_SHORT) {
            startSpread = mtOSStartSpread;
            endSpread = mtOSEndSpread;
            startVolume = mtOSStartVolume;
            endVolume = mtOSEndVolume;
            swch = mtOSSwitch;
        } 
        else if (tradingTypeOffset == stra::CLOSE_SHORT) {
            startSpread = mtCSStartSpread;
            endSpread = mtCSEndSpread;
            startVolume = mtCSStartVolume;
            endVolume = mtCSEndVolume;
            swch = mtCSSwitch;
        } 
        else if (tradingTypeOffset == stra::OPEN_LONG) {
            startSpread = mtOLStartSpread;
            endSpread = mtOLEndSpread;
            startVolume = mtOLStartVolume;
            endVolume = mtOLEndVolume;
            swch = mtOLSwitch;
        } 
        else if (tradingTypeOffset == stra::CLOSE_LONG) {
            startSpread = mtCLStartSpread;
            endSpread = mtCLEndSpread;
            startVolume = mtCLStartVolume;
            endVolume = mtCLEndVolume;
            swch = mtCLSwitch;
        }
    }
    if (!swch){
        // 如果开关关闭则返回空配对单
         LOG_INFO("swch is false! tradingTypeOrder:{} tradingTypeOffset:{} startSpread:{} endSpread:{} startVolume:{} endVolume:{}", stra::TradingTypeEnum2Str[tradingTypeOrder], stra::TradingTypeEnum2Str[tradingTypeOffset], startSpread, endSpread, startVolume, endVolume);
        return pairOrder;
    }
    if (tradingTypeOrder == stra::TAKER_TAKER) {
        double tradingFs = takerTakerFs;
        double tempSpreadAdj = 0;
        if (activePriceTickFlag) {
            tempSpreadAdj = max(activePriceTickNum, 0) * activeInfo.tickSize * 2 / (pdata->activeBidPrice[0] + pdata->activeAskPrice[0]);
        }
        if (tradingTypeOffset == stra::OPEN_SHORT || tradingTypeOffset == stra::CLOSE_LONG) {
            if (targetSpreadType == stra::TargetSpredPrice_NOW) { // ? 1代表什么
                tempSpread = pdata->spreadAskBid - tradingFs - tempSpreadAdj;
                if (activePriceTickFlag){
                    tempOrgSpread = pdata->spreadAskBid - tradingFs;
                }
            } 
            else if (targetSpreadType == stra::TargetSpredPrice_NOW_MEAN) { // ? 2代表什么
                tempSpread = min(pdata->spreadAskBid, pdata->spreadAskBidTema) - tradingFs - tempSpreadAdj;
                if (activePriceTickFlag){
                    tempOrgSpread = min(pdata->spreadAskBid, pdata->spreadAskBidTema) - tradingFs;
                }
            }

            if (activeVolumeCalcualteType == stra::ActiveVolumeCalcualteType_PassiveVolumePct) {
                tempVolume = GetActiveVolumeByPassiveVolume(pdata->passiveBidVolume[0], pdata->passiveBidPrice[0]) * passiveVolumePct;
            } 
            else {
                tempVolume = -1;
            }
        } 
        else if (tradingTypeOffset == stra::CLOSE_SHORT || tradingTypeOffset == stra::OPEN_LONG) {
            if (targetSpreadType == stra::TargetSpredPrice_NOW) { // ? 1代表什么
                tempSpread = pdata->spreadBidAsk + tradingFs + tempSpreadAdj;
                if (activePriceTickFlag){
                    tempOrgSpread = pdata->spreadBidAsk + tradingFs;
                }
            } 
            else if (targetSpreadType == stra::TargetSpredPrice_NOW_MEAN) { // ? 2代表什么
                tempSpread = max(pdata->spreadBidAsk, pdata->spreadBidAskTema) + tradingFs + tempSpreadAdj;
                if (activePriceTickFlag){
                    tempOrgSpread = max(pdata->spreadBidAsk, pdata->spreadBidAskTema) + tradingFs;
                }
            }

            if (activeVolumeCalcualteType == stra::ActiveVolumeCalcualteType_PassiveVolumePct) {
                tempVolume = GetActiveVolumeByPassiveVolume(pdata->passiveAskVolume[0], pdata->passiveAskPrice[0]) * passiveVolumePct;
            } 
            else {
                tempVolume = -1;
            }
        }
    } 
    else if (tradingTypeOrder == stra::MAKER_TAKER) {
        double tradingFs = makerTakerFs;
        double tempSpreadAdj = 0;
        // 为了在maker报单向前挂时不损失价差
        if (activePriceTickFlag){
            double tempTickNum = max(min((pdata->activeAskPrice[0] - pdata->activeBidPrice[0]) / activeInfo.tickSize - 1, (double)activePriceTickNum), 0.0);
            tempSpreadAdj = tempTickNum * activeInfo.tickSize * 2 / (pdata->activeBidPrice[0] + pdata->activeAskPrice[0]);
        }

        if (tradingTypeOffset == stra::OPEN_SHORT || tradingTypeOffset == stra::CLOSE_LONG) {
            if (targetSpreadType == stra::TargetSpredPrice_NOW) { // ? 1代表什么
                tempSpread = pdata->spreadBidBid - tradingFs - tempSpreadAdj;
                if (activePriceTickFlag){
                    tempOrgSpread = pdata->spreadBidBid - tradingFs;
                }
            } 
            else if (targetSpreadType == stra::TargetSpredPrice_NOW_MEAN) { // ? 2代表什么
                tempSpread = min(pdata->spreadBidBid, pdata->spreadBidBidTema) - tradingFs - tempSpreadAdj;
                if (activePriceTickFlag){
                    tempOrgSpread = min(pdata->spreadBidBid, pdata->spreadBidBidTema) - tradingFs;
                }
            }

            if (activeVolumeCalcualteType == stra::ActiveVolumeCalcualteType_PassiveVolumePct) {
                tempVolume = GetActiveVolumeByPassiveVolume(pdata->passiveBidVolume[0], pdata->passiveBidPrice[0]) * passiveVolumePct;
            } else {
                tempVolume = -1;
            }
        } 
        else if (tradingTypeOffset == stra::CLOSE_SHORT || tradingTypeOffset == stra::OPEN_LONG) {
            if (targetSpreadType == stra::TargetSpredPrice_NOW) { // ? 1代表什么
                tempSpread = pdata->spreadAskAsk + tradingFs + tempSpreadAdj;
                if (activePriceTickFlag){
                    tempOrgSpread = pdata->spreadAskAsk + tradingFs;
                }
            } 
            else if (targetSpreadType == stra::TargetSpredPrice_NOW_MEAN) { // ? 2代表什么
                tempSpread = max(pdata->spreadAskAsk, pdata->spreadAskAskTema) + tradingFs + tempSpreadAdj;
                if (activePriceTickFlag){
                    tempOrgSpread = max(pdata->spreadAskAsk, pdata->spreadAskAskTema) + tradingFs;
                }
            }

            if (activeVolumeCalcualteType == stra::ActiveVolumeCalcualteType_PassiveVolumePct) {
                tempVolume = GetActiveVolumeByPassiveVolume(pdata->passiveAskVolume[0], pdata->passiveAskPrice[0]) * passiveVolumePct;
            } 
            else {
                tempVolume = -1;
            }
        }
    }

    if (activeInfo.calcType == 0) {
        double midPrice = (pdata->activeBidPrice[0] + pdata->activeAskPrice[0]) / 2;
        if (midPrice > 0 && activeInfo.value > 0) {
            // double volume = 100 / midPrice / activeInfo.value;
            double volume = minOrderAmount / midPrice / activeInfo.value;
            tempVolume = max(tempVolume, volume);
        }
    } 
    else if (activeInfo.calcType == 1) {
        if (activeInfo.value > 0) {
            // double volume = 100 / activeInfo.value;
            double volume = minOrderAmount / activeInfo.value;
            tempVolume = max(tempVolume, volume);
        }
    }

    LOG_INFO("tradingTypeOrder:{} tradingTypeOffset:{} tempSpread:{} startSpread:{} endSpread:{}  expectActiveVolume:{} activeInstrumentKey:{}  passiveInstrumentKey:{}", stra::TradingTypeEnum2Str[tradingTypeOrder], stra::TradingTypeEnum2Str[tradingTypeOffset], tempSpread, startSpread, endSpread, expectActiveVolume, activeInstrumentKey, passiveInstrumentKey);

    double targetActiveVolume = 0;
    Direction activeDirection;
    Direction passiveDirection;
    double targetVolume;
    double activeTargetPrice;
    double passiveTargetPrice;
    OrderType acOrderType;
    OrderType paOrderType;
    if (tradingTypeOffset == stra::OPEN_SHORT) {
        if (tempSpread < startSpread) {
            targetActiveVolume = 0;
        } 
        else if (tempSpread > endSpread) {
            targetActiveVolume = endVolume;
        } 
        else {
            targetActiveVolume = startVolume + (endVolume - startVolume) * (tempSpread - startSpread) / (endSpread - startSpread);
        }

        if (activePriceTickFlag){
            if (targetActiveVolume < expectActiveVolume && tempOrgSpread > tempSpread){
                zeroPriceTickFlag = true;
                if (tempOrgSpread < startSpread) {
                    targetActiveVolume = 0;
                } 
                else if (tempOrgSpread > endSpread) {
                    targetActiveVolume = endVolume;
                } 
                else {
                    targetActiveVolume = startVolume + (endVolume - startVolume) * (tempOrgSpread - startSpread) / (endSpread - startSpread);
                }
            }
        }
        if (targetActiveVolume > expectActiveVolume && targetActiveVolume > 0) {
            activeDirection = DT_LONG;
            passiveDirection = DT_SHORT;
            if (tradingTypeOrder == stra::TAKER_TAKER) {
                targetVolume = min(targetActiveVolume - expectActiveVolume, ttTargetVolume);
                if (tempVolume > stra::MIN_FLOAT){
                    targetVolume = min(tempVolume, targetVolume);
                }
                activeTargetPrice = pdata->activeAskPrice[0];
                passiveTargetPrice = pdata->passiveAskPrice[0];
                acOrderType = activeOrderType;
                paOrderType = passiveOrderType;
            } 
            else if (tradingTypeOrder == stra::MAKER_TAKER) {
                targetVolume = min(targetActiveVolume - expectActiveVolume, mtTargetVolume);
                if (tempVolume > stra::MIN_FLOAT){
                    targetVolume = min(tempVolume, targetVolume);
                }
                activeTargetPrice = pdata->activeBidPrice[0];
                passiveTargetPrice = pdata->passiveBidPrice[0];
                acOrderType = OT_POST_ONLY;
                paOrderType = passiveOrderType;
            } 
            else {
                LOG_INFO("not support tradingTypeOrder:{}", stra::TradingTypeEnum2Str[tradingTypeOrder]);
                return pairOrder;
            }
        } 
        else {
            LOG_INFO("tradingTypeOrder:{} tradingTypeOffset:{} targetActiveVolume <= expectActiveVolume or targetActiveVolume <= 0. targetActiveVolume:{} expectActiveVolume:{}  activeInstrumentKey:{}  passiveInstrumentKey:{}", stra::TradingTypeEnum2Str[tradingTypeOrder], stra::TradingTypeEnum2Str[tradingTypeOffset], targetActiveVolume, expectActiveVolume, activeInstrumentKey, passiveInstrumentKey);
            return pairOrder;
        }
    } 
    else if (tradingTypeOffset == stra::CLOSE_SHORT) {
        if (tempSpread > startSpread) {
            targetActiveVolume = startVolume;
        } 
        else if (tempSpread < endSpread) {
            targetActiveVolume = endVolume;
        } 
        else {
            targetActiveVolume = startVolume + (endVolume - startVolume) * (tempSpread - startSpread) / (endSpread - startSpread);
        } 

        if (profitSwitch) {
            double profitRate = lockedSpread - tempSpread;
            if (profitRate < profitPct) {
                targetActiveVolume = max(startVolume, targetActiveVolume);
            }
        }

        if (activePriceTickFlag){
            if (targetActiveVolume > expectActiveVolume && tempOrgSpread < tempSpread){
                zeroPriceTickFlag = true;
                if (tempOrgSpread > startSpread) {
                    targetActiveVolume = startVolume;
                } 
                else if (tempOrgSpread < endSpread) {
                    targetActiveVolume = endVolume;
                } 
                else {
                    targetActiveVolume = startVolume + (endVolume - startVolume) * (tempOrgSpread - startSpread) / (endSpread - startSpread);
                }

                if (profitSwitch) {
                    double profitRate = lockedSpread - tempOrgSpread;
                    if (profitRate < profitPct) {
                        targetActiveVolume = max(startVolume, targetActiveVolume);
                    }
                }
            }
        }

        LOG_INFO("CLOSE SHORT targetActiveVolume:{} expectActiveVolume:{} tempSpread:{} startSpread:{}", targetActiveVolume, expectActiveVolume, tempSpread, startSpread);

        if (targetActiveVolume < expectActiveVolume && tempSpread <= startSpread ) {
            activeDirection = DT_SHORT;
            passiveDirection = DT_LONG;

            if (tradingTypeOrder == stra::TAKER_TAKER) {
                targetVolume = min(expectActiveVolume - targetActiveVolume, ttTargetVolume);
                if (tempVolume > stra::MIN_FLOAT){
                    targetVolume = min(tempVolume, targetVolume);
                }
                activeTargetPrice = pdata->activeBidPrice[0];
                passiveTargetPrice = pdata->passiveAskPrice[0];
                acOrderType = activeOrderType;
                paOrderType = passiveOrderType; 
            } 
            else if (tradingTypeOrder == stra::MAKER_TAKER) {
                targetVolume = min(expectActiveVolume - targetActiveVolume, mtTargetVolume);
                if (tempVolume > stra::MIN_FLOAT){
                    targetVolume = min(tempVolume, targetVolume);
                }
                activeTargetPrice = pdata->activeAskPrice[0];
                passiveTargetPrice = pdata->passiveAskPrice[0];
                acOrderType = OT_POST_ONLY;
                paOrderType = passiveOrderType; 
            } 
            else {
                LOG_INFO("not support tradingTypeOrder:{}", stra::TradingTypeEnum2Str[tradingTypeOrder]);
                return pairOrder;
            }
        } 
        else {
            LOG_INFO("tradingTypeOrder:{} tradingTypeOffset:{} targetActiveVolume <= expectActiveVolume. targetActiveVolume:{} expectActiveVolume:{}  activeInstrumentKey:{}  passiveInstrumentKey:{}", stra::TradingTypeEnum2Str[tradingTypeOrder], stra::TradingTypeEnum2Str[tradingTypeOffset], targetActiveVolume, expectActiveVolume, activeInstrumentKey, passiveInstrumentKey);
            return pairOrder;
        }

    } else if (tradingTypeOffset == stra::OPEN_LONG) {
        if (tempSpread > startSpread) {
            targetActiveVolume = 0;
        } 
        else if (tempSpread < endSpread) {
            targetActiveVolume = endVolume;
        } 
        else {
            targetActiveVolume = startVolume + (endVolume - startVolume) * (tempSpread - startSpread) / (endSpread - startSpread);
        }

        if (activePriceTickFlag){
            if (targetActiveVolume > expectActiveVolume && tempOrgSpread < tempSpread){
                zeroPriceTickFlag = true;
                if (tempOrgSpread > startSpread) {
                    targetActiveVolume = 0;
                } 
                else if (tempOrgSpread < endSpread) {
                    targetActiveVolume = endVolume;
                } 
                else {
                    targetActiveVolume = startVolume + (endVolume - startVolume) * (tempOrgSpread - startSpread) / (endSpread - startSpread);
                }
            }
        }
        if (targetActiveVolume < expectActiveVolume && targetActiveVolume < 0) {
            activeDirection = DT_SHORT;
            passiveDirection = DT_LONG;

            if (tradingTypeOrder == stra::TAKER_TAKER) {
                targetVolume = min(expectActiveVolume - targetActiveVolume, ttTargetVolume);
                if (tempVolume > stra::MIN_FLOAT){
                    targetVolume = min(tempVolume, targetVolume);
                }
                activeTargetPrice = pdata->activeBidPrice[0];
                passiveTargetPrice = pdata->passiveAskPrice[0];
                acOrderType = activeOrderType;
                paOrderType = passiveOrderType; 
            } 
            else if (tradingTypeOrder == stra::MAKER_TAKER) {
                targetVolume = min(expectActiveVolume - targetActiveVolume, mtTargetVolume);
                if (tempVolume > stra::MIN_FLOAT){
                    targetVolume = min(tempVolume, targetVolume);
                }
                activeTargetPrice = pdata->activeAskPrice[0];
                passiveTargetPrice = pdata->passiveAskPrice[0];
                acOrderType = OT_POST_ONLY;
                paOrderType = passiveOrderType; 
            } 
            else {
                LOG_INFO("not support tradingTypeOrder:{}", stra::TradingTypeEnum2Str[tradingTypeOrder]);
                return pairOrder;
            }
        } 
        else {
             LOG_INFO("tradingTypeOrder:{} tradingTypeOffset:{} targetActiveVolume <= expectActiveVolume or targetActiveVolume <= 0. targetActiveVolume:{} expectActiveVolume:{}  activeInstrumentKey:{}  passiveInstrumentKey:{}", stra::TradingTypeEnum2Str[tradingTypeOrder], stra::TradingTypeEnum2Str[tradingTypeOffset], targetActiveVolume, expectActiveVolume, activeInstrumentKey, passiveInstrumentKey);
            return pairOrder;
        }

    } 
    else if (tradingTypeOffset == stra::CLOSE_LONG) {
        if (tempSpread < startSpread) {
            targetActiveVolume = startVolume;
        } 
        else if (tempSpread > endSpread) {
            targetActiveVolume = endVolume;
        } 
        else {
            targetActiveVolume = startVolume + (endVolume - startVolume) * (tempSpread - startSpread) / (endSpread - startSpread);
        }

        if (profitSwitch) {
            double profitRate = tempSpread - lockedSpread;
            if (profitRate < profitPct) {
                targetActiveVolume = min(startVolume, targetActiveVolume);
            }
        }
        if (activePriceTickFlag){
            if (targetActiveVolume < expectActiveVolume && tempOrgSpread > tempSpread){
                zeroPriceTickFlag = true;
                if (tempOrgSpread < startSpread) {
                    targetActiveVolume = startVolume;
                } 
                else if (tempOrgSpread > endSpread) {
                    targetActiveVolume = endVolume;
                } 
                else {
                    targetActiveVolume = startVolume + (endVolume - startVolume) * (tempOrgSpread - startSpread) / (endSpread - startSpread);
                }

                if (profitSwitch) {
                    double profitRate = tempOrgSpread - lockedSpread;
                    if (profitRate < profitPct) {
                        targetActiveVolume = min(startVolume, targetActiveVolume);
                    }
                }
            }
        }
        if (targetActiveVolume > expectActiveVolume && tempSpread >= startSpread) {
            activeDirection = DT_LONG;
            passiveDirection = DT_SHORT;

            if (tradingTypeOrder == stra::TAKER_TAKER) {
                targetVolume = min(targetActiveVolume - expectActiveVolume, ttTargetVolume);
                if (tempVolume > stra::MIN_FLOAT){
                    targetVolume = min(tempVolume, targetVolume);
                }
                activeTargetPrice = pdata->activeAskPrice[0];
                passiveTargetPrice = pdata->passiveBidPrice[0];
                acOrderType = activeOrderType;
                paOrderType = passiveOrderType; 
            } 
            else if (tradingTypeOrder == stra::MAKER_TAKER) {
                targetVolume = min(targetActiveVolume - expectActiveVolume, mtTargetVolume);
                if (tempVolume > stra::MIN_FLOAT){
                    targetVolume = min(tempVolume, targetVolume);
                }
                activeTargetPrice = pdata->activeBidPrice[0];
                passiveTargetPrice = pdata->passiveBidPrice[0];
                acOrderType = OT_POST_ONLY;
                paOrderType = passiveOrderType; 
            } 
            else {
                LOG_INFO("not support tradingTypeOrder:{}", stra::TradingTypeEnum2Str[tradingTypeOrder]);
                return pairOrder;
            }
        } 
        else {
            LOG_INFO("tradingTypeOrder:{} tradingTypeOffset:{} targetActiveVolume <= expectActiveVolume. targetActiveVolume:{} expectActiveVolume:{}  activeInstrumentKey:{}  passiveInstrumentKey:{}", stra::TradingTypeEnum2Str[tradingTypeOrder], stra::TradingTypeEnum2Str[tradingTypeOffset], targetActiveVolume, expectActiveVolume, activeInstrumentKey, passiveInstrumentKey);
            return pairOrder;
        }
    }

    targetVolume = round(targetVolume / activeInfo.lotSize) * activeInfo.lotSize;
    if (targetVolume < stra::MIN_FLOAT) {
        LOG_WARN("未报单: 取整后报单量 {} < 最小报单量，放弃本次报单 tradingTypeOrder:{} tradingTypeOffset:{} activeInstrumentKey:{}", targetVolume, stra::TradingTypeEnum2Str[tradingTypeOrder], stra::TradingTypeEnum2Str[tradingTypeOffset], activeInstrumentKey);
        return pairOrder;
    }
    
    pairOrder.activeBidPrice1 = pdata->activeBidPrice[0];
    pairOrder.activeBidVolume1 = pdata->activeBidVolume[0];
    pairOrder.activeAskPrice1 = pdata->activeAskPrice[0];
    pairOrder.activeAskVolume1 = pdata->activeAskVolume[0];
    pairOrder.passiveBidPrice1 = pdata->passiveBidPrice[0];
    pairOrder.passiveBidVolume1 = pdata->passiveBidVolume[0];
    pairOrder.passiveAskPrice1 = pdata->passiveAskPrice[0];
    pairOrder.passiveAskVolume1 = pdata->passiveAskVolume[0];

    pairOrder.pairId = pairOrderId;
    strncpy(pairOrder.baseAsset, baseAsset, stra::ASSET_LEN);
    pairOrder.targetVolume = targetVolume;
    strncpy(pairOrder.activeInstrumentKey, activeInstrumentKey, stra::INST_KEY_LEN);
    pairOrder.activeDirection = activeDirection;
    pairOrder.activeOrderType = acOrderType;
    // pairOrder.activePriceType = activePriceType;
    if (pairOrder.activeOrderType == OT_POST_ONLY){
        pairOrder.activePricePct = activePriceMakerPct;
    } 
    else {
        pairOrder.activePricePct = activePriceTakerPct;
    }

    pairOrder.activeAccountId = activeAccountId;
    pairOrder.activeTargetPrice = activeTargetPrice;

    strncpy(pairOrder.passiveInstrumentKey, passiveInstrumentKey, stra::INST_KEY_LEN);
    pairOrder.passiveDirection = passiveDirection;
    pairOrder.passiveOrderType = paOrderType;
    // pairOrder.passivePriceType = passivePriceType;
    if (pairOrder.passiveOrderType == OT_POST_ONLY){
        pairOrder.passivePricePct = passivePriceMakerPct;
    } 
    else {
        pairOrder.passivePricePct = passivePriceTakerPct;
    }

    pairOrder.passiveAccountId = passiveAccountId;
    pairOrder.passiveTargetPrice = passiveTargetPrice;

    pairOrder.pairTotalVolume = pairTotalVolume;
    pairOrder.pairActiveTotalPrice = pairActiveTotalPrice;
    pairOrder.pairPassiveTotalPrice = pairPassiveTotalPrice;

    pairOrder.algoPairId = algoOrderId;
    // pairOrder.pairOrderType = tradingTypeOffset;
    pairOrder.tradingTypeOrder = tradingTypeOrder;
    pairOrder.tradingTypeOffset = tradingTypeOffset;
    strncpy(pairOrder.strategyName, algoStrategyName, stra::NAME_LEN);

    pairOrder.activePriceTickFlag = activePriceTickFlag;
    if (activePriceTickFlag){
        if (zeroPriceTickFlag){
            // 这个时候超价报单不满足价差条件，只能在0档报单，pairOrder自动在0档报单
            pairOrder.activePriceTickNum = 0;
        }
        else{
            pairOrder.activePriceTickNum = activePriceTickNum;
        }
    }
    else {
        pairOrder.activePriceTickNum = activePriceTickNum;
    }
    pairOrder.passivePriceTickFlag = passivePriceTickFlag;
    pairOrder.passivePriceTickNum = passivePriceTickNum;
    if (tradingTypeOrder == stra::MAKER_TAKER){
        pairOrder.rebalanceFlag = mtRebalanceFlag;
    }
    else {
        pairOrder.rebalanceFlag = ttRebalanceFlag;
    }
    pairOrder.createTime = crypto::getCurrentTime();
    pairOrder.updateTime = crypto::getCurrentTime();

    if (tradingTypeOrder == stra::TAKER_TAKER) {
        if (tradingTypeOffset == stra::OPEN_LONG) {
            pairOrder.pairTargetSpread = ttOLStartSpread;
            pairOrder.pairTargetSpreadProfit = ttCLStartSpread - ttOLStartSpread;
        } 
        else if (tradingTypeOffset == stra::CLOSE_SHORT) {
            pairOrder.pairTargetSpread = ttCSStartSpread;
            pairOrder.pairTargetSpreadProfit = ttOSStartSpread - ttCSStartSpread;
        } 
        else if (tradingTypeOffset == stra::OPEN_SHORT) {
            pairOrder.pairTargetSpread = ttOSStartSpread;
            pairOrder.pairTargetSpreadProfit = ttOSStartSpread - ttCSStartSpread;
        } 
        else if (tradingTypeOffset == stra::CLOSE_LONG) {
            pairOrder.pairTargetSpread = ttCLStartSpread;
            pairOrder.pairTargetSpreadProfit = ttCLStartSpread - ttOLStartSpread;
        }
    }
    else if (tradingTypeOrder == stra::MAKER_TAKER) {
        if (tradingTypeOffset == stra::OPEN_LONG) {
            pairOrder.pairTargetSpread = mtOLStartSpread;
            pairOrder.pairTargetSpreadProfit = mtCLStartSpread - mtOLStartSpread;
        } 
        else if (tradingTypeOffset == stra::CLOSE_SHORT) {
            pairOrder.pairTargetSpread = mtCSStartSpread;
            pairOrder.pairTargetSpreadProfit = mtOSStartSpread - mtCSStartSpread;
        } 
        else if (tradingTypeOffset == stra::OPEN_SHORT) {
            pairOrder.pairTargetSpread = mtOSStartSpread;
            pairOrder.pairTargetSpreadProfit = mtOSStartSpread - mtCSStartSpread;
        } 
        else if (tradingTypeOffset == stra::CLOSE_LONG) {
            pairOrder.pairTargetSpread = mtCLStartSpread;
            pairOrder.pairTargetSpreadProfit = mtCLStartSpread - mtOLStartSpread;
        }
    }

    pairOrder.Init(smc);
    strncpy(pairOrder.pairInstrumentKey, pairInstrumentKey, stra::INST_KEY_LEN);

    return pairOrder;
}

PairOrder AlgoPairOrder::CreatePairOrder(stra::TradingType tradingType) {
    PairOrder pairOrder;
    int64_t pairOrderId = GenerateStrategyPairId();
    double expectVolume = GetExpectActiveVolume();
    LOG_INFO("tradingType:{}  pairOrderId:{}  expectVolume:{}  minVolume:{} ttTargetVolume:{}  mtTargetVolume:{}", stra::TradingTypeEnum2Str[tradingType], pairOrderId, expectVolume, minVolume, ttTargetVolume, mtTargetVolume);
    LOG_INFO("ttOSSwitch:{} ttCSSwitch:{} ttOLSwitch:{} ttCLSwitch:{}", ttOSSwitch, ttCSSwitch, ttOLSwitch, ttCLSwitch);
    LOG_INFO("mtOSSwitch:{} mtCSSwitch:{} mtOLSwitch:{} mtCLSwitch:{}", mtOSSwitch, mtCSSwitch, mtOLSwitch, mtCLSwitch);
    if (tradingType == stra::TAKER_TAKER) {
        if (expectVolume >= minVolume - stra::MIN_FLOAT) {
            if (ttOSSwitch && ttCSSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_SHORT, pairOrderId);
                if (pairOrder.algoPairId <= stra::MIN_FLOAT) {
                    pairOrder = GetTargetPairOrder(tradingType, stra::CLOSE_SHORT, pairOrderId);
                }
            } 
            else if (ttOSSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_SHORT, pairOrderId);
            } 
            else if (ttCSSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::CLOSE_SHORT, pairOrderId);
            } 
            else {
                LOG_INFO("未报单: TAKER_TAKER: 开空/平空开关均关闭(ttOSSwitch/ttCSSwitch 都为 false) -> 不报单");
            }
        } 
        else if (expectVolume <= -minVolume + stra::MIN_FLOAT) {
            if (ttOLSwitch && ttCLSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_LONG, pairOrderId);
                if (pairOrder.algoPairId <= stra::MIN_FLOAT) {
                    pairOrder = GetTargetPairOrder(tradingType, stra::CLOSE_LONG, pairOrderId);
                }
            } 
            else if (ttOLSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_LONG, pairOrderId);
            } 
            else if (ttCLSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::CLOSE_LONG, pairOrderId);
            } 
            else {
                LOG_INFO("未报单: TAKER_TAKER: 开多/平多开关均关闭(ttOLSwitch/ttCLSwitch 都为 false) -> 不报单");
            }
        } 
        else {
            if (ttOSSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_SHORT, pairOrderId);
            }
            if (pairOrder.pairId <= 0) {
                if (ttOLSwitch) {
                    pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_LONG, pairOrderId);
                }       
                else {
                    LOG_INFO("未报单: TAKER_TAKER: 开多/平多开关均关闭(ttOSSwitch/ttOLSwitch 都为 false) -> 不报单");
                }
            }
        }
    } 
    else if (tradingType == stra::MAKER_TAKER) {
        if (expectVolume >= minVolume - stra::MIN_FLOAT) {
            if (mtOSSwitch && mtCSSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_SHORT, pairOrderId);
                if (pairOrder.algoPairId <= stra::MIN_FLOAT) {
                    pairOrder = GetTargetPairOrder(tradingType, stra::CLOSE_SHORT, pairOrderId);
                }
            } 
            else if (mtOSSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_SHORT, pairOrderId);
            } 
            else if (mtCSSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::CLOSE_SHORT, pairOrderId);
            } 
            else {
                LOG_INFO("未报单: MAKER_TAKER: 开空/平空开关均关闭(mtOSSwitch/mtCSSwitch 都为 false) -> 不报单");
            }
        } 
        else if (expectVolume <= -minVolume + stra::MIN_FLOAT) {
            if (mtOLSwitch && mtCLSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_LONG, pairOrderId);
                if (pairOrder.algoPairId <= stra::MIN_FLOAT) {
                    pairOrder = GetTargetPairOrder(tradingType, stra::CLOSE_LONG, pairOrderId);
                }
            } 
            else if (mtOLSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_LONG, pairOrderId);
            } 
            else if (mtCLSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::CLOSE_LONG, pairOrderId);
            } 
            else {
                LOG_INFO("未报单: MAKER_TAKER: 开多/平多开关均关闭(mtOLSwitch/mtCLSwitch 都为 false) -> 不报单");
            }
        } 
        else {
            if (mtOSSwitch) {
                pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_SHORT, pairOrderId);
            }
            if (pairOrder.pairId <= 0) {
                if (mtOLSwitch) {
                    pairOrder = GetTargetPairOrder(tradingType, stra::OPEN_LONG, pairOrderId);
                }
                else {
                    LOG_INFO("未报单: TAKER_TAKER: 开多/平多开关均关闭(mtOSSwitch/mtOLSwitch 都为 false) -> 不报单");
                }
            }
        }
    }
    return pairOrder;
}

