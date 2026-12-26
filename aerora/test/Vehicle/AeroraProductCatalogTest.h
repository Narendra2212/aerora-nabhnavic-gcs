#pragma once

#include "UnitTest.h"

class AeroraProductCatalogTest : public UnitTest
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _shipsWithTheHexacopterAndTheOctocopter();
    void _anAddedProductIsKept();
    void _aProductThatCannotBeAddedSaysWhy();
    void _onlyAddedProductsCanBeRemoved();
    void _anAircraftMatchesByAirframe();
    void _reportedTypesMapToAirframes_data();
    void _reportedTypesMapToAirframes();
    void _damagedSettingsAreSkipped();
};
