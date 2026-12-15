#include "AeroraWindowsKeyProtectorTest.h"

#include <QtCore/QByteArray>
#include <QtCore/QtSystemDetection>
#include <QtTest/QTest>

#include "AeroraPlatformKeyProtector.h"
#include "AeroraWindowsKeyProtector.h"

namespace {

#ifdef Q_OS_WIN
/// Stands in for a 32-byte Ed25519 secret. Fixed rather than random so a failure reproduces, and
/// high-entropy-looking so the substring search in _theWrappedBlobDoesNotContainThePlaintext is
/// meaningful: a run of identical bytes could appear in a blob's padding by coincidence.
const QByteArray kKeyMaterial = QByteArray::fromHex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60");
#endif

}  // namespace

void AeroraWindowsKeyProtectorTest::_availabilityIsEstablishedByARealRoundTrip()
{
#ifdef Q_OS_WIN
    const AeroraWindowsKeyProtector protector;

    // A test host runs with a loaded user profile, so DPAPI is expected to work here. Asserted
    // rather than tolerated: if this fails, every case below is vacuous and the reason to know is
    // that the backend would then be installed and fail on first write.
    QVERIFY2(protector.isAvailable(), "DPAPI unavailable on a host with a loaded user profile");
    QVERIFY(protector.protectsAtRest());
    QCOMPARE(protector.platformName(), QStringLiteral("Windows DPAPI (current user)"));
#else
    QSKIP("DPAPI is a Windows mechanism; this suite has no subject on this platform");
#endif
}

void AeroraWindowsKeyProtectorTest::_wrappedMaterialRoundTripsExactly()
{
#ifdef Q_OS_WIN
    AeroraWindowsKeyProtector protector;

    QByteArray wrapped;
    QVERIFY(protector.protect(kKeyMaterial, wrapped));
    QVERIFY(!wrapped.isEmpty());

    QByteArray unwrapped;
    QVERIFY(protector.unprotect(wrapped, unwrapped));

    // Byte-exact, not merely equal in length. A signing key that round-trips to different bytes
    // produces signatures nothing verifies, and the failure would surface as a verification bug
    // somewhere else entirely.
    QCOMPARE(unwrapped, kKeyMaterial);
#else
    QSKIP("DPAPI is a Windows mechanism; this suite has no subject on this platform");
#endif
}

void AeroraWindowsKeyProtectorTest::_theWrappedBlobDoesNotContainThePlaintext()
{
#ifdef Q_OS_WIN
    AeroraWindowsKeyProtector protector;

    QByteArray wrapped;
    QVERIFY(protector.protect(kKeyMaterial, wrapped));

    // The one property that distinguishes protection from encoding. A backend that base64'd its
    // input would pass every round-trip case above and protect nothing, and that is the failure
    // mode a plaintext stub would have had.
    QVERIFY2(!wrapped.contains(kKeyMaterial), "the protected blob carries its own plaintext");

    // And the blob is larger than its input, because DPAPI prepends its own header and MAC. Stated
    // so a backend that returned its input unchanged fails here as well as above.
    QVERIFY(wrapped.size() > kKeyMaterial.size());
#else
    QSKIP("DPAPI is a Windows mechanism; this suite has no subject on this platform");
#endif
}

void AeroraWindowsKeyProtectorTest::_aTruncatedBlobIsRefused()
{
#ifdef Q_OS_WIN
    AeroraWindowsKeyProtector protector;

    QByteArray wrapped;
    QVERIFY(protector.protect(kKeyMaterial, wrapped));

    QByteArray truncated = wrapped;
    truncated.chop(1);

    QByteArray unwrapped;
    QVERIFY(!protector.unprotect(truncated, unwrapped));
    QVERIFY(unwrapped.isEmpty());
#else
    QSKIP("DPAPI is a Windows mechanism; this suite has no subject on this platform");
#endif
}

void AeroraWindowsKeyProtectorTest::_aFlippedByteIsRefused()
{
#ifdef Q_OS_WIN
    AeroraWindowsKeyProtector protector;

    QByteArray wrapped;
    QVERIFY(protector.protect(kKeyMaterial, wrapped));

    // A same-length alteration, which truncation does not cover. This is the case that matters for
    // the chain anchor DG-STO.tamper-evidence describes: an edited blob must be refused, not
    // unwrapped into a plausible head that then fails to match the database for the wrong reason.
    QByteArray altered = wrapped;
    altered[altered.size() / 2] = static_cast<char>(altered[altered.size() / 2] ^ 0x01);
    QCOMPARE(altered.size(), wrapped.size());

    QByteArray unwrapped;
    QVERIFY(!protector.unprotect(altered, unwrapped));
    QVERIFY(unwrapped.isEmpty());
#else
    QSKIP("DPAPI is a Windows mechanism; this suite has no subject on this platform");
#endif
}

void AeroraWindowsKeyProtectorTest::_emptyInputIsRefusedRatherThanWrapped()
{
#ifdef Q_OS_WIN
    AeroraWindowsKeyProtector protector;

    // An empty protected blob is indistinguishable from a failed unwrap at the call site, so
    // wrapping nothing is refused at the entry point instead of producing one.
    QByteArray wrapped;
    QVERIFY(!protector.protect(QByteArray(), wrapped));
    QVERIFY(wrapped.isEmpty());

    QByteArray unwrapped;
    QVERIFY(!protector.unprotect(QByteArray(), unwrapped));
    QVERIFY(unwrapped.isEmpty());
#else
    QSKIP("DPAPI is a Windows mechanism; this suite has no subject on this platform");
#endif
}

void AeroraWindowsKeyProtectorTest::_aFailedCallClearsItsOutput()
{
#ifdef Q_OS_WIN
    AeroraWindowsKeyProtector protector;

    // The base class forbids emitting plaintext on a failure path. A caller reusing one output
    // buffer across calls must not read the previous success as this call's result, which is the
    // shape that turns an ignored return value into a silent key mix-up.
    QByteArray buffer;
    QVERIFY(protector.protect(kKeyMaterial, buffer));
    QVERIFY(!buffer.isEmpty());

    QVERIFY(!protector.protect(QByteArray(), buffer));
    QVERIFY2(buffer.isEmpty(), "a failed protect() left the previous blob in its output");

    // The same property on the unwrap path, where the stale value would be plaintext key material
    // rather than a blob.
    QByteArray plaintextBuffer;
    QVERIFY(protector.unprotect(buffer.isEmpty() ? QByteArray("not a blob") : buffer, plaintextBuffer) == false);
    QVERIFY2(plaintextBuffer.isEmpty(), "a failed unprotect() left plaintext in its output");
#else
    QSKIP("DPAPI is a Windows mechanism; this suite has no subject on this platform");
#endif
}

void AeroraWindowsKeyProtectorTest::_theFactoryReturnsAProtectorThatProtectsAtRest()
{
#ifdef Q_OS_WIN
    // The seam AeroraCorePlugin::_installSigningKeyStore() reads. While this returned nullptr the
    // station logged that signing keys remain stored WITHOUT protection at rest, as in stock
    // QGroundControl, and that warning is what this case retires on Windows.
    const std::unique_ptr<AeroraPlatformKeyProtector> protector =
        AeroraPlatformKeyProtector::createForCurrentPlatform();

    QVERIFY2(protector != nullptr, "the factory returned no protector on a platform with a backend");
    QVERIFY(protector->isAvailable());
    QVERIFY(protector->protectsAtRest());
#else
    // Deliberately asserted rather than skipped: the factory must keep returning nullptr where no
    // backend exists, and a future platform stub that returned a plaintext protector would make
    // protectsAtRest() lie to the installing policy. This is the case that catches that.
    QVERIFY2(AeroraPlatformKeyProtector::createForCurrentPlatform() == nullptr,
             "a platform with no recorded backend returned a protector");
#endif
}

UT_REGISTER_TEST(AeroraWindowsKeyProtectorTest, TestLabel::Unit)
