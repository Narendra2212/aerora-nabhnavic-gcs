#pragma once

#include "UnitTest.h"

/// \brief Exercises the Windows DPAPI key-protection backend against the real API.
///
/// \section real Why the real API and not a mock
///
/// A mocked DPAPI would assert that this class calls `CryptProtectData`, which is the one thing
/// about it nobody doubts. What needs establishing is that a wrapped blob round-trips, that a
/// tampered one is refused rather than unwrapped into something plausible, and that the plaintext
/// is not sitting inside the blob — and none of those is a property of this code alone.
///
/// This is also the test whose absence was the stated reason the backend did not exist.
/// `AeroraPlatformKeyProtector.h` recorded that a cryptographic backend "could be neither compiled
/// nor tested" while `D-006` left the host NO-GO, and that an untested key-protection backend is
/// worse than none. `D-006` is closed, so the backend is written and this is the test that was
/// missing.
///
/// \section skip Why every case skips rather than fails off Windows
///
/// The whole suite is Windows-only by subject. It is registered on every platform so that a run
/// elsewhere reports skipped cases rather than silently containing nothing, which is the same
/// reason the scene-boot probe is registered everywhere.
class AeroraWindowsKeyProtectorTest : public UnitTest
{
    Q_OBJECT

private slots:
    void _availabilityIsEstablishedByARealRoundTrip();
    void _wrappedMaterialRoundTripsExactly();
    void _theWrappedBlobDoesNotContainThePlaintext();
    void _aTruncatedBlobIsRefused();
    void _aFlippedByteIsRefused();
    void _emptyInputIsRefusedRatherThanWrapped();
    void _aFailedCallClearsItsOutput();
    void _theFactoryReturnsAProtectorThatProtectsAtRest();
};
