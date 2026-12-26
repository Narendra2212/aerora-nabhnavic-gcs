#pragma once

#include "UnitTest.h"

/// \brief Verifies that payload and power values are read from the message and wire key the accepted `DG-TLM`
/// record gives them, and that a value the aircraft has not reported never looks like a reading.
class AeroraNamedValueFactGroupTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _everyValueStartsUnreported();
    void _eachValueIsReadFromItsWireKey_data();
    void _eachValueIsReadFromItsWireKey();
    void _otherValuesAreIgnored_data();
    void _otherValuesAreIgnored();
    void _aReportOfNoReadingWithdrawsTheValue();
    void _aValueGoesStaleAndRecovers();
    void _unitsComeFromTheRecord();
};
