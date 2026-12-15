#pragma once

// Before the guard, not inside it: Q_OS_WIN comes from here, so testing it first would test an
// undefined macro and compile the file out on every platform including Windows.
#include <QtCore/QtSystemDetection>

#ifdef Q_OS_WIN

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include "AeroraPlatformKeyProtector.h"

/// \brief The Windows key-protection backend: DPAPI, scoped to the current user.
///
/// `DG-STO.tamper-evidence` settles the backend for each target platform and names DPAPI for
/// Windows. Nothing about the mechanism is chosen here.
///
/// The record the file comment on `AeroraPlatformKeyProtector.h` requires of every backend:
///
/// \li **Storage mechanism** — none of its own. `CryptProtectData` returns an opaque blob which the
///     caller stores wherever it already stores the wrapped material. This class adds no file, no
///     registry key and no database row.
/// \li **Protection applied** — AES via the DPAPI user master key, which is itself derived from the
///     user's logon credential and held by LSA. The key never exists in this process.
/// \li **Availability conditions** — an interactive or service user profile must be loaded. DPAPI
///     fails where no profile exists, which is why `isAvailable()` performs a real round trip
///     rather than returning a compile-time true: a backend that reports available and then fails
///     every write is worse than one that reports unavailable.
/// \li **Failure mode** — every entry point returns false and clears its output. Plaintext is never
///     emitted on a failure path, which the base class requires.
/// \li **Key export implications** — material wrapped here is recoverable only by the same Windows
///     user on the same machine, unless the user's DPAPI master key is backed up with it. There is
///     deliberately no export path: an exportable protected key is an unprotected key with extra
///     steps.
/// \li **Backup implications** — a database backup alone does not carry the key. Restoring a
///     station's audit chain onto a different machine or user account will fail to unprotect the
///     chain anchor, and that is the intended behaviour rather than a defect: a substituted
///     database is what the anchor exists to detect.
/// \li **Deletion behaviour** — deleting the wrapped blob is sufficient. Nothing persists elsewhere,
///     so there is no residue to clear and no second deletion to forget.
/// \li **Test strategy** — `AeroraWindowsKeyProtectorTest` round-trips, rejects a truncated blob,
///     rejects a flipped byte, and asserts plaintext is absent from the wrapped form. It runs on
///     the real API because a mocked DPAPI would assert only that the mock was called.
///
/// \section entropy Why no additional entropy is passed
///
/// `CryptProtectData` accepts optional secondary entropy, and binding it to something the station
/// knows would narrow the unwrap to this application rather than to this user. It is not used, and
/// the reason is the one the credential issuer header already records: with no protected store for
/// *that* value either, the entropy would have to live beside the blob it protects, where an actor
/// who can read one can read the other. Adding it would read as defence in depth and provide none.
/// If a protected location for application entropy ever exists, this is the place to revisit.
class AeroraWindowsKeyProtector final : public AeroraPlatformKeyProtector
{
public:
    AeroraWindowsKeyProtector() = default;

    [[nodiscard]] bool protect(const QByteArray& plaintext, QByteArray& outProtected) override;
    [[nodiscard]] bool unprotect(const QByteArray& protectedBlob, QByteArray& outPlaintext) override;

    /// Whether DPAPI can operate right now, established by wrapping and unwrapping a probe value.
    ///
    /// A real round trip rather than a constant: DPAPI is present on every supported Windows build
    /// but fails without a loaded user profile, and a backend that claimed availability and then
    /// failed every write would hand the installing policy a false premise.
    [[nodiscard]] bool isAvailable() const override;

    /// True. DPAPI protection is held by LSA under the user's logon credential, so material wrapped
    /// here is not readable by another user on the machine or by the same user's files alone.
    [[nodiscard]] bool protectsAtRest() const override { return true; }

    [[nodiscard]] QString platformName() const override;

    /// The probe value `isAvailable()` round-trips. Not secret and not key material: its only job is
    /// to make DPAPI do real work so a failure is observed before anything depends on it.
    static constexpr const char* availabilityProbe = "aerora.dpapi.probe";

    /// The description DPAPI stores alongside the blob, readable by `CryptUnprotectData` callers.
    /// Set so an operator inspecting a blob can tell what produced it; it carries no secret.
    static constexpr const char* blobDescription = "Aerora key material";
};

#endif  // Q_OS_WIN
