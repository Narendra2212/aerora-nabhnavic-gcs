#include "AeroraWindowsKeyProtector.h"

// The header includes QtSystemDetection before its own guard, so Q_OS_WIN is defined by the time
// this is tested.
#ifdef Q_OS_WIN

#include <QtCore/QScopeGuard>

// dpapi.h declares CryptProtectData; it needs windows.h first for the base types.
// clang-format off
#include <windows.h>
#include <dpapi.h>
// clang-format on

namespace {

/// Wraps a DATA_BLOB whose buffer DPAPI allocated, so the LocalFree cannot be forgotten on an early
/// return. DPAPI allocates the output buffer with LocalAlloc and the caller owns it.
class LocalAllocatedBlob
{
public:
    LocalAllocatedBlob() = default;

    ~LocalAllocatedBlob()
    {
        if (blob.pbData) {
            // Zero before releasing. On the unprotect path this buffer holds plaintext key
            // material, and LocalFree returns it to the heap without clearing it.
            SecureZeroMemory(blob.pbData, blob.cbData);
            LocalFree(blob.pbData);
        }
    }

    LocalAllocatedBlob(const LocalAllocatedBlob&) = delete;
    LocalAllocatedBlob& operator=(const LocalAllocatedBlob&) = delete;

    DATA_BLOB blob{};
};

/// A DATA_BLOB view over @a bytes. DPAPI does not modify its input, but its struct is not const, so
/// the const_cast is confined here rather than repeated at each call site.
DATA_BLOB inputBlob(const QByteArray& bytes)
{
    DATA_BLOB blob{};
    blob.cbData = static_cast<DWORD>(bytes.size());
    blob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(bytes.constData()));

    return blob;
}

}  // namespace

bool AeroraWindowsKeyProtector::protect(const QByteArray& plaintext, QByteArray& outProtected)
{
    // Cleared first and on every failure path, so a caller that ignores the return value cannot
    // read a stale blob from a previous call and treat it as this one's output.
    outProtected.clear();

    if (plaintext.isEmpty()) {
        // Refused rather than wrapped. An empty protected blob is indistinguishable from a failed
        // unwrap at the call site, and nothing here has a legitimate empty key to store.
        return false;
    }

    DATA_BLOB input = inputBlob(plaintext);
    LocalAllocatedBlob output;

    const QString description = QString::fromLatin1(blobDescription);
    const std::wstring descriptionBuffer = description.toStdWString();

    if (!CryptProtectData(&input,
                          descriptionBuffer.c_str(),
                          nullptr,  // no secondary entropy; see the header for why
                          nullptr,
                          nullptr,  // no prompt: this runs off the UI thread and must not block
                          CRYPTPROTECT_UI_FORBIDDEN,
                          &output.blob)) {
        return false;
    }

    outProtected = QByteArray(reinterpret_cast<const char*>(output.blob.pbData),
                              static_cast<qsizetype>(output.blob.cbData));

    return true;
}

bool AeroraWindowsKeyProtector::unprotect(const QByteArray& protectedBlob, QByteArray& outPlaintext)
{
    outPlaintext.clear();

    if (protectedBlob.isEmpty()) {
        return false;
    }

    DATA_BLOB input = inputBlob(protectedBlob);
    LocalAllocatedBlob output;

    // CryptUnprotectData fails on a truncated or altered blob because DPAPI authenticates it, so a
    // tampered chain anchor is rejected here rather than being unwrapped into something plausible.
    if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output.blob)) {
        return false;
    }

    outPlaintext = QByteArray(reinterpret_cast<const char*>(output.blob.pbData),
                              static_cast<qsizetype>(output.blob.cbData));

    return true;
}

bool AeroraWindowsKeyProtector::isAvailable() const
{
    // A real round trip. DPAPI is present on every supported Windows build but fails with no loaded
    // user profile, which is reachable in a service context, so availability is established by
    // doing the work rather than by assuming the API exists.
    AeroraWindowsKeyProtector probe;

    const QByteArray plaintext = QByteArray(availabilityProbe);
    QByteArray wrapped;
    if (!probe.protect(plaintext, wrapped)) {
        return false;
    }

    QByteArray unwrapped;
    if (!probe.unprotect(wrapped, unwrapped)) {
        return false;
    }

    // Compared rather than merely succeeding: a round trip that returned different bytes would pass
    // both calls and corrupt every key it touched.
    return unwrapped == plaintext;
}

QString AeroraWindowsKeyProtector::platformName() const
{
    return QStringLiteral("Windows DPAPI (current user)");
}

#endif  // Q_OS_WIN
