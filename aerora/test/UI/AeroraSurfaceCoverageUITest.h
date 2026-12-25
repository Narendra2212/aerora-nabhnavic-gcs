#pragma once

#include "QmlUITestBase.h"

/// \brief Asserts, in the real Plan view, that a Surface Coverage item and its obstructions can be drawn.
///
/// The map visual receives its item from the delegate context of `MissionItemMapVisual.qml`. Losing that
/// binding draws nothing and fails no compile, so only a booted scene catches it.
class AeroraSurfaceCoverageUITest : public QmlUITestBase
{
    Q_OBJECT

protected slots:
    void init() override;

private slots:
    void _surfaceAndObstructionsAreEditableOnThePlanMap();
};
