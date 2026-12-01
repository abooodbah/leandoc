// The first-run panel and the default app button: which parts the panel
// holds, when it appears, and the Windows Settings page that lets the user
// make LeanDoc the default for Word documents. Header only and free of
// platform calls, so tests/hosts/HostLogicTests.cpp checks it on every
// system. LeanDoc never changes a default itself; it only opens the page
// where the user does.
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "core/UpdateCheck.h"

namespace leandoc::first_run {

// What a host knows when the first page is shown.
struct Situation {
    bool smokeTest = false;
    // A smoke test or any test hook (core/UpdateCheck.h, test mode).
    bool testMode = false;
    // --first-run-store was given: the record lives in that test store.
    bool testStore = false;
    // The first run is already recorded in the store this launch reads.
    bool decided = false;
    // The update check exists here (not in a Store install).
    bool updateCheckAvailable = false;
    // The update check is already on, so there is nothing to ask about it.
    bool updateCheckOn = false;
    // LeanDoc is registered for Word documents (Windows: this copy is the
    // per-user install, or the Store package).
    bool registered = false;
    // LeanDoc already opens .docx.
    bool alreadyDefault = false;
};

struct Offer {
    // This launch records the first run: from then on the panel never
    // appears, whether it was shown or answered.
    bool decide = false;
    bool show = false;
    bool updateCheck = false;
    bool defaultApp = false;
};

// One panel holding both questions: the update check where it exists and
// is still off, and the default app part only for a registered copy that is
// not already the default. It appears once. A smoke test never shows it; in
// test mode it appears only with --first-run-store, so it is never in a test
// hook run, an --exit-after-render run, or a screenshot. When there is
// nothing to ask (a Store install that is already the default, or the update
// check already on where there is no default app part), the first run is
// still recorded, so the panel cannot appear on some later launch. A host
// reads `decided` again just before calling this, and shows the panel only
// when it saved the record, or the panel would come back on every launch.
inline Offer Decide(const Situation& situation) {
    Offer offer;
    if (situation.smokeTest || (situation.testMode && !situation.testStore) || situation.decided) {
        return offer;
    }
    offer.decide = true;
    offer.updateCheck = situation.updateCheckAvailable && !situation.updateCheckOn;
    offer.defaultApp = situation.registered && !situation.alreadyDefault;
    offer.show = offer.updateCheck || offer.defaultApp;
    return offer;
}

// The reader's answer. After any of them the panel never comes back, and
// only Save applies the ticked choices (the reader posts those as
// setUpdateCheck and openDefaultApps).
enum class Choice { Save, Later, Never };

inline std::optional<Choice> ParseChoice(std::string_view text) {
    if (text == "save") {
        return Choice::Save;
    }
    if (text == "later") {
        return Choice::Later;
    }
    if (text == "never") {
        return Choice::Never;
    }
    return std::nullopt;
}

inline const char* ChoiceName(Choice choice) {
    switch (choice) {
        case Choice::Save:
            return "save";
        case Choice::Later:
            return "later";
        case Choice::Never:
            return "never";
    }
    return "";
}

// --- Windows ---------------------------------------------------------------

// installer/install.ps1 registers the per-user install under
// HKCU\Software\RegisteredApplications as "LeanDoc" -> this capabilities
// key, records the executable as HKCU\Software\LeanDoc\ExecutablePath, and
// gives .docx the ProgID LeanDoc.Document.
constexpr const char* kRegisteredAppName = "LeanDoc";
constexpr const char* kCapabilitiesKey = "Software\\LeanDoc\\Capabilities";
constexpr const char* kProgId = "LeanDoc.Document";

// The copy that runs is the registered per-user install: the
// RegisteredApplications value names LeanDoc's capabilities, and the
// installer's executable path is this executable. A portable, Scoop or
// Chocolatey copy is not, even beside an installed one.
inline bool IsRegisteredInstall(std::string_view registeredApplicationsValue,
                                std::string_view registeredExecutable,
                                std::string_view currentExecutable) {
    return !registeredExecutable.empty() &&
           update::FoldWindowsPath(registeredApplicationsValue) ==
               update::FoldWindowsPath(kCapabilitiesKey) &&
           update::FoldWindowsPath(registeredExecutable) == update::FoldWindowsPath(currentExecutable);
}

// Whether the ProgID Windows uses for .docx is LeanDoc's: the installer's
// ProgID, or a Store ProgID (AppX...) whose Application\AppUserModelID is
// this package's application.
inline bool IsDefaultProgId(std::string_view progId, std::string_view progIdAppUserModelId,
                            std::string_view ownAppUserModelId) {
    if (update::FoldWindowsPath(progId) == update::FoldWindowsPath(kProgId)) {
        return true;
    }
    return !ownAppUserModelId.empty() && progIdAppUserModelId == ownAppUserModelId;
}

// The Settings page for LeanDoc's default apps: by registered application
// name for the per-user install, by application user model ID for the Store
// package. An ID with characters outside a package family name and an
// application ID gives no address, so nothing opens.
inline std::string DefaultAppsUri(bool packaged, std::string_view appUserModelId) {
    if (!packaged) {
        return std::string("ms-settings:defaultapps?registeredAppUser=") + kRegisteredAppName;
    }
    if (appUserModelId.empty() || appUserModelId.size() > 256) {
        return {};
    }
    for (const char character : appUserModelId) {
        const bool allowed = (character >= 'A' && character <= 'Z') ||
                             (character >= 'a' && character <= 'z') ||
                             (character >= '0' && character <= '9') || character == '.' ||
                             character == '_' || character == '-' || character == '!';
        if (!allowed) {
            return {};
        }
    }
    return "ms-settings:defaultapps?registeredAUMID=" + std::string(appUserModelId);
}

// --- Test hook ---------------------------------------------------------------

// --first-run-store=VALUE keeps the first-run record in a test store, with
// the same values as --update-check-store: HKCU\Software\LeanDoc-tests\VALUE
// on Windows, the defaults suite VALUE on macOS, the key file at VALUE (group
// [FirstRun]) on Linux.
constexpr std::string_view kTestStoreFlag = "--first-run-store=";

inline std::optional<std::string> ParseTestStoreFlag(std::string_view argument,
                                                     update::TestStoreKind kind,
                                                     std::string_view ownName = {}) {
    if (!update::StartsWith(argument, kTestStoreFlag)) {
        return std::nullopt;
    }
    return update::ParseTestStoreValue(argument.substr(kTestStoreFlag.size()), kind, ownName);
}

}  // namespace leandoc::first_run
