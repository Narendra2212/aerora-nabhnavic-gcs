#include "AeroraSceneAttachmentUITest.h"

#include <cstdio>

#include <QtCore/QChar>
#include <QtCore/QList>
#include <QtCore/QMetaEnum>
#include <QtCore/QMetaObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSettings>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtTest/QTest>

#include "AeroraActionableControls.h"
#include "AeroraPlanBridge.h"
#include "AeroraProvenance.h"
#include "AeroraTelemetryState.h"
#include "PlanMasterController.h"
#include "QGroundControlQmlGlobal.h"

UT_REGISTER_TEST(AeroraSceneAttachmentUITest, TestLabel::Integration)

namespace {

/// The Analyze entry's button objectName, which upstream builds as
/// `analyzeButton_<QmlComponentInfo title>`. The title comes from
/// AeroraCorePlugin::analyzePages(), so a rename there breaks this and should.
constexpr const char* kAnalyzeEntryButton = "analyzeButton_Aerora Mission Progress";

/// The page root's objectName. Clicking the entry proves the menu item exists; finding this proves
/// the click loaded the page rather than silently loading nothing.
constexpr const char* kPageObjectName = "aeroraMissionProgressPage";

/// SCR-HLP-02's Analyze entry and the flickable inside its loaded page. The title comes from
/// AeroraCorePlugin::analyzePages(), so a rename there breaks this and should.
constexpr const char* kVocabularyEntryButton = "analyzeButton_Aerora State Vocabulary";
constexpr const char* kVocabularyFlickable = "aeroraVocabulary_flickable";

/// How many enumerators AeroraTelemetryState::Class declares, which is how many rows the
/// vocabulary page must render.
///
/// Read from the meta-object rather than written down. A literal here drifts the moment the
/// vocabulary grows a member, and it drifts into a failure that looks like a page defect rather
/// than like an expectation nobody updated. The page builds its rows from the enumeration, so the
/// expectation is built from the enumeration too. `AeroraUiFoundationTest` is what holds the page
/// list itself against the meta-object, in order; this only needs the count.
int stateClassCount()
{
    const QMetaObject* const meta = &AeroraTelemetryState::staticMetaObject;
    const int index = meta->indexOfEnumerator("Class");
    return index < 0 ? 0 : meta->enumerator(index).keyCount();
}

/// SCR-SEC-01 and SCR-HLP-03's Analyze entries and the flickables inside their loaded pages. The
/// titles come from AeroraCorePlugin::analyzePages(), so a rename there breaks these and should.
constexpr const char* kSecurityEntryButton = "analyzeButton_Aerora Security";
constexpr const char* kSecurityFlickable = "aeroraSecurity_flickable";
constexpr const char* kErrorReportEntryButton = "analyzeButton_Aerora Error Report";
constexpr const char* kErrorReportFlickable = "aeroraErrorReport_flickable";
constexpr const char* kProvenanceEntryButton = "analyzeButton_Aerora Build";
constexpr const char* kProvenanceFlickable = "aeroraProvenance_flickable";
constexpr const char* kProductsEntryButton = "analyzeButton_Aerora Products";
constexpr const char* kProductsFlickable = "aeroraProducts_flickable";

/// The one actionable control the Gate_Register records on an Aerora screen reachable from here,
/// and the page content that carries it.
///
/// Requirement 5 criterion 1 records the clipboard copy on SCR-HLP-03 as the single exception to
/// read-only presentation, and criterion 11 forbids a second. The register pins it by objectName so
/// the exception cannot drift onto another control in the same document, and this asserts the same
/// string rather than counting: a count is satisfied by swapping one member for another.
///
/// The hub's navigation button is the other actionable control on the Aerora surface. It is not
/// reachable from this suite - the hub is an Analyze page AeroraVehicleConfigUITest navigates
/// through - and it is recorded in `readOnly.actionableControlSites` rather than as an exception,
/// because `mainWindow.showVehicleConfig()` reaches no outbound command path.
constexpr const char* kRecordedExceptionControl = "aeroraErrorReport_copyButton";

/// The Analyze view's own page-list flickable. Every Aerora entry is appended after the upstream
/// ones, so the list is taller than an offscreen window and an entry has to be scrolled into view
/// before it can be clicked - which is how "Aerora Error Report" first failed, at
/// (97.6, 625.5) in an 800x590 window. Clicking through clickButtonScrolled() rather than
/// clickButton() makes that independent of how many entries precede it.
constexpr const char* kAnalyzeListFlickable = "analyzeView_buttonScroll";

/// Counts the AeroraStateText samples in the visual subtree rooted at @a item.
///
/// Walked through childItems() rather than QObject::findChildren(), and that is the correction that
/// makes this measurable at all. A Repeater's delegates are visual children of the Repeater's
/// parent item, but they are not QObject children of anything in the page: QQmlDelegateModel
/// creates each delegate parentless and QQuickRepeater only calls setParentItem(). A findChildren()
/// sweep from the flickable therefore sees the page's declarative content and none of its rows -
/// which is what the first version of this slot did, and why it counted zero rather than seven.
/// Upstream's own scene helpers walk childItems() for the same reason
/// (test/QmlUITests/QmlUITestBase.cc:45, test/QmlUITests/TopLevelViewsTest.cc:55).
///
/// A sample is identified by its own classLabel property rather than by type name: QGCLabel is an
/// implementation detail of AeroraStateText, and the property is the contract.
///
/// No visibility filter. UNAVAILABLE's sample renders by making itself invisible, so a visible-only
/// count would be six by design - and would hide a seventh row that never instantiated.
int countStateSamples(QQuickItem* item)
{
    if (!item) {
        return 0;
    }

    int count = item->property("classLabel").isValid() ? 1 : 0;

    const QList<QQuickItem*> children = item->childItems();
    for (QQuickItem* const child : children) {
        count += countStateSamples(child);
    }

    return count;
}

/// Appends one line per item of the visual subtree rooted at @a item, for a failure to report with.
///
/// A bare count tells you the rows are missing but not whether they were never created or merely
/// not recognised, and those need different fixes. The dump separates them: an empty page body says
/// the Repeater produced nothing, a body full of rows says the predicate above is wrong.
void describeSubtree(QQuickItem* item, int depth, QStringList& lines)
{
    if (!item) {
        return;
    }

    QString line(depth * 2, QLatin1Char(' '));
    line += QString::fromUtf8(item->metaObject()->className());
    line += QStringLiteral(" name=");
    line += item->objectName().isEmpty() ? QStringLiteral("-") : item->objectName();
    line += item->isVisible() ? QStringLiteral(" visible") : QStringLiteral(" hidden");
    if (item->property("classLabel").isValid()) {
        line += QStringLiteral(" [sample]");
    }
    lines.append(line);

    const QList<QQuickItem*> children = item->childItems();
    for (QQuickItem* const child : children) {
        describeSubtree(child, depth + 1, lines);
    }
}

}  // namespace

void AeroraSceneAttachmentUITest::init()
{
    QmlUITestBase::init();

    // Emitted once per process by AeroraCorePlugin::init() and latched there, so only whichever
    // slot runs first could observe it - asserting it would be asserting something absent for
    // every later slot. Same reasoning as AeroraMissionSyncTest::init().
    ignoreLogMessage("Aerora.CorePlugin", QtWarningMsg,
                     QRegularExpression(QStringLiteral("no platform key protector available")));
    ignoreLogMessage("Aerora.CorePlugin", QtWarningMsg,
                     QRegularExpression(QStringLiteral("command authorization is NOT being enforced")));
    ignoreLogMessage("Aerora.CorePlugin", QtWarningMsg,
                     QRegularExpression(QStringLiteral("allowing commands without authorization")));
}

PlanMasterController* AeroraSceneAttachmentUITest::_sceneController(bool flyView)
{
    // Searched from the window, because the window is what QQmlApplicationEngine::objectCreated
    // hands the production hook. Using the same root keeps this test's view of the scene identical
    // to the one discovery actually sees.
    if (!_window) {
        return nullptr;
    }

    const QList<PlanMasterController*> controllers = _window->findChildren<PlanMasterController*>();
    for (PlanMasterController* const controller : controllers) {
        if (controller->property("flyView").toBool() == flyView) {
            return controller;
        }
    }

    return nullptr;
}

void AeroraSceneAttachmentUITest::_planBridgeAttachesToTheSceneControllers()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    // Both are instantiated eagerly by the main window rather than through a Loader, so both exist
    // by the time objectCreated fires. If either were deferred, discovery would find one
    // controller and the plan side would never be captured.
    PlanMasterController* const planViewController = _sceneController(false /* flyView */);
    PlanMasterController* const flyViewController = _sceneController(true /* flyView */);
    QVERIFY2(planViewController, "the booted scene must contain a Plan view PlanMasterController");
    QVERIFY2(flyViewController, "the booted scene must contain a Fly view PlanMasterController");

    // The assertion this suite exists for: nothing in this test called attachTo(). A bridge being
    // here means AeroraCorePlugin's objectCreated hook ran against the real scene.
    AeroraPlanBridge* const planBridge = AeroraPlanBridge::bridgeFor(planViewController);
    AeroraPlanBridge* const flyBridge = AeroraPlanBridge::bridgeFor(flyViewController);
    QVERIFY2(planBridge, "AeroraCorePlugin must attach a plan bridge to the Plan view controller");
    QVERIFY2(flyBridge, "AeroraCorePlugin must attach a plan bridge to the Fly view controller");

    // Roles the right way round. Reversed, the Fly view's reconstruction of the vehicle's own
    // mission would be reported as the operator's plan and the observer would be comparing the
    // vehicle against itself - the one failure the role split exists to prevent.
    QCOMPARE(planBridge->role(), AeroraPlanBridge::Role::GcsPlan);
    QCOMPARE(flyBridge->role(), AeroraPlanBridge::Role::ResumeCandidate);

    QCOMPARE(planBridge->controller(), planViewController);
    QCOMPARE(flyBridge->controller(), flyViewController);
}

void AeroraSceneAttachmentUITest::_repeatedSceneDiscoveryCreatesNoDuplicateBridges()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    PlanMasterController* const planViewController = _sceneController(false /* flyView */);
    QVERIFY(planViewController);

    AeroraPlanBridge* const before = AeroraPlanBridge::bridgeFor(planViewController);
    QVERIFY(before);
    QCOMPARE(planViewController->findChildren<AeroraPlanBridge*>().size(), qsizetype(1));

    // objectCreated is not single-shot - an engine may load more than one root - so discovery has
    // to be safe to repeat. A second bridge on one controller would report every edit twice into
    // one observer. Re-run against the same root the production hook used.
    QVERIFY2(AeroraPlanBridge::attachToQmlScene(_window) >= 2, "repeat discovery must still find both roles");

    QCOMPARE(AeroraPlanBridge::bridgeFor(planViewController), before);
    QCOMPARE(planViewController->findChildren<AeroraPlanBridge*>().size(), qsizetype(1));
}

void AeroraSceneAttachmentUITest::_missionProgressPageIsReachableFromTheAnalyzeMenu()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    // The operator's actual route. Registration in analyzePages() is asserted by
    // AeroraMissionProgressUITest; what it cannot tell is whether the entry becomes a button a
    // person can reach, which is a property of the Analyze view consuming the registry.
    QVERIFY2(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewAnalyze")),
             "the Analyze view must be reachable from the tool-select dropdown");

    QVERIFY2(clickButtonScrolled(QString::fromUtf8(kAnalyzeEntryButton), QString::fromUtf8(kAnalyzeListFlickable)),
             "the Aerora Mission Progress entry must appear in the Analyze page list");

    // Clicking is not loading. Without this the test would pass against an entry that opens an
    // empty pane, which is exactly the failure analyzePages() cannot report for itself.
    QQuickItem* const page = findVisibleItem(_rootItem, QString::fromUtf8(kPageObjectName), TestTimeout::mediumMs());
    QVERIFY2(page, "clicking the Aerora entry must load the mission progress page");

    // Loaded into the live scene, so these are the readings an operator would be looking at. No
    // vehicle is connected in this slot, so the page must report no observer rather than rendering
    // an empty mission as a captured one.
    QVERIFY2(!page->property("_attached").toBool(),
             "with no vehicle connected the page must report no mission observer");
    QVERIFY2(!page->property("_agreementMatched").toBool(), "an unattached page must never report an agreement match");
}

void AeroraSceneAttachmentUITest::_stateVocabularyPageIsReachableAndRendersEveryClass()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    // No vehicle is connected and none is needed: the page is reference material derived from the
    // state singleton's own enumeration, which is exactly why it is registered without a vehicle
    // gate. Reaching it with nothing connected is the normal case.
    QVERIFY2(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewAnalyze")),
             "the Analyze view must be reachable from the tool-select dropdown");
    QVERIFY2(clickButtonScrolled(QString::fromUtf8(kVocabularyEntryButton), QString::fromUtf8(kAnalyzeListFlickable)),
             "the Aerora State Vocabulary entry must appear in the Analyze page list");

    QQuickItem* const flickable =
        findVisibleItem(_rootItem, QString::fromUtf8(kVocabularyFlickable), TestTimeout::mediumMs());
    QVERIFY2(flickable, "clicking the entry must load the state vocabulary page");

    // Polled, because Repeater delegates instantiate over following frames rather than during the
    // click that loaded the page.
    const bool rendered =
        UnitTest::waitForCondition([flickable]() { return countStateSamples(flickable) == stateClassCount(); },
                                   TestTimeout::mediumMs(), QStringLiteral("every state class to render a sample"));

    if (!rendered) {
        // Dumped to stderr rather than folded into the assertion message: it is tens of lines, and
        // CTest's --output-on-failure already shows it. fprintf rather than a Qt logging macro so
        // the strict-mode log check does not count it as an unexpected message.
        QStringList lines;
        describeSubtree(flickable, 0, lines);
        fprintf(stderr, "AeroraStateVocabularyPage visual subtree:\n%s\n", qPrintable(lines.join(QLatin1Char('\n'))));
        fflush(stderr);
    }

    // One sample per class, including UNAVAILABLE - whose sample is instantiated and deliberately
    // invisible, so it is counted by existence rather than by visibility.
    QVERIFY2(rendered, qPrintable(QStringLiteral("expected %1 rendered state-class samples, found %2")
                                      .arg(stateClassCount())
                                      .arg(countStateSamples(flickable))));
}

void AeroraSceneAttachmentUITest::_securityPosturePageIsReachableAndReportsNotEnforced()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    QVERIFY2(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewAnalyze")),
             "the Analyze view must be reachable from the tool-select dropdown");
    QVERIFY2(clickButtonScrolled(QString::fromUtf8(kSecurityEntryButton), QString::fromUtf8(kAnalyzeListFlickable)),
             "the Aerora Security entry must appear in the Analyze page list");

    QQuickItem* const flickable =
        findVisibleItem(_rootItem, QString::fromUtf8(kSecurityFlickable), TestTimeout::mediumMs());
    QVERIFY2(flickable, "clicking the entry must load the security posture page");

    // The page root carries the reading; the flickable above is its content.
    QQuickItem* const page =
        findVisibleItem(_rootItem, QStringLiteral("aeroraSecurityPosturePage"), TestTimeout::mediumMs());
    QVERIFY2(page, "the security posture page root must be in the scene");

    // P7-SEC-005 in one assertion. No authorization policy is installed in any build shipped so
    // far, so the honest reading is "not enforced" - and the derivation is written against the
    // enforced enumerator and negated, so an enumerator that stopped resolving would also land
    // here rather than claiming enforcement.
    QVERIFY2(page->property("_notEnforced").toBool(),
             "with no authorization policy installed the security screen must report not enforced");
    QVERIFY2(!page->property("_enforced").toBool(), "the screen must not report enforcement that is not happening");

    // And the scope table is populated rather than an empty list under a heading, which would read
    // as "nothing is uncovered".
    QVERIFY2(page->property("_paths").toList().size() >= 4,
             "the screen must enumerate the outbound paths the gate does and does not cover");
}

void AeroraSceneAttachmentUITest::_errorReportPageIsReachableAndAssemblesRealStationState()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    QVERIFY2(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewAnalyze")),
             "the Analyze view must be reachable from the tool-select dropdown");
    QVERIFY2(clickButtonScrolled(QString::fromUtf8(kErrorReportEntryButton), QString::fromUtf8(kAnalyzeListFlickable)),
             "the Aerora Error Report entry must appear in the Analyze page list");

    QQuickItem* const flickable =
        findVisibleItem(_rootItem, QString::fromUtf8(kErrorReportFlickable), TestTimeout::mediumMs());
    QVERIFY2(flickable, "clicking the entry must load the error report page");

    QQuickItem* const page =
        findVisibleItem(_rootItem, QStringLiteral("aeroraErrorReportPage"), TestTimeout::mediumMs());
    QVERIFY2(page, "the error report page root must be in the scene");

    const QString report = page->property("_report").toString();
    QVERIFY2(!report.isEmpty(), "the page must assemble a report rather than leaving the text empty");

    // Asserted against a value rather than against wording: every line of the report is
    // translated, so matching prose here would be matching a locale. The build version is data,
    // and finding it proves the report carries live station state instead of a stub.
    QVERIFY2(report.contains(QGroundControlQmlGlobal::qgcVersion()),
             qPrintable(QStringLiteral("the assembled report must carry the station's build version (%1)")
                            .arg(QGroundControlQmlGlobal::qgcVersion())));
}

void AeroraSceneAttachmentUITest::_provenancePageIsReachableAndReadsTheRegisteredSingleton()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    QVERIFY2(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewAnalyze")),
             "the Analyze view must be reachable from the tool-select dropdown");
    QVERIFY2(clickButtonScrolled(QString::fromUtf8(kProvenanceEntryButton), QString::fromUtf8(kAnalyzeListFlickable)),
             "the Aerora Build entry must appear in the Analyze page list");

    QQuickItem* const flickable =
        findVisibleItem(_rootItem, QString::fromUtf8(kProvenanceFlickable), TestTimeout::mediumMs());
    QVERIFY2(flickable, "clicking the entry must load the provenance page");

    QQuickItem* const page =
        findVisibleItem(_rootItem, QStringLiteral("aeroraProvenancePage"), TestTimeout::mediumMs());
    QVERIFY2(page, "the provenance page root must be in the scene");

    // The assertion this slot exists for. Every row on the page reads the AeroraProvenance
    // singleton, so a registration that silently did not happen leaves each binding evaluating
    // against `undefined` - and the page then renders as a build with no recorded provenance,
    // which is indistinguishable from an honest answer. Comparing the singleton the page read
    // against a C++ instance of the same type is what separates the two.
    const AeroraProvenance reference;
    const QVariant pageReading = page->property("_commitKnown");
    QVERIFY2(pageReading.isValid(), "the page must expose the reading it took from the singleton");
    QCOMPARE(pageReading.toBool(), reference.isCommitKnown());
}

void AeroraSceneAttachmentUITest::_aProductCanBeAddedAndRemovedOnTheProductsPage()
{
    QSettings().remove(QStringLiteral("AeroraProducts"));

    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    QVERIFY(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewAnalyze")));
    QVERIFY(clickButtonScrolled(QString::fromUtf8(kProductsEntryButton), QString::fromUtf8(kAnalyzeListFlickable)));

    const QString flickable = QString::fromUtf8(kProductsFlickable);
    const QString addButton = QStringLiteral("aeroraProducts_addButton");
    const QString removeButton = QStringLiteral("aeroraProducts_removeButton");
    QVERIFY(findVisibleItem(_rootItem, flickable, TestTimeout::mediumMs()));

    // No name yet, so the page has to say what is missing and add nothing.
    QVERIFY(clickButtonScrolled(addButton, flickable));
    QVERIFY(verifyVisibility(QStringLiteral("aeroraProducts_problem"), true, QStringLiteral("no name")));
    QVERIFY(verifyVisibility(removeButton, false, QStringLiteral("nothing added")));

    QQuickItem* const nameField = findVisibleItemScrolled(QStringLiteral("aeroraProducts_nameField"), flickable);
    QVERIFY(nameField);
    QVERIFY(nameField->setProperty("text", QStringLiteral("Test Painter")));
    QVERIFY(clickButtonScrolled(addButton, flickable));

    // Only a product the operator added carries a remove button.
    QVERIFY(clickButtonScrolled(removeButton, flickable));
    QVERIFY(verifyVisibility(removeButton, false, QStringLiteral("removed")));
}

void AeroraSceneAttachmentUITest::_onlyTheRecordedControlIsActionableOnAnAeroraPage()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    QVERIFY2(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewAnalyze")),
             "the Analyze view must be reachable from the tool-select dropdown");

    // The four Aerora Analyze pages this suite reaches, each with the content flickable to walk and
    // the actionable controls the Gate_Register records on it. Only SCR-HLP-03 records one.
    //
    // Listed rather than discovered, and that is a deliberate narrowing of what the design asked
    // for. The register's screen set is discovered by the Python half, which reads every Aerora QML
    // document; this walk needs each page *navigated to*, and the route differs per page - an
    // Analyze entry here, the Configure sidebar in AeroraVehicleConfigUITest. A discovered list
    // would have to invent a route for a page it found, which is how a walk starts asserting its
    // own navigation rather than the page.
    struct Page {
        const char* entryButton;
        const char* contentFlickable;
        QStringList recorded;
    };

    const QList<Page> pages{
        {kVocabularyEntryButton, kVocabularyFlickable, {}},
        {kSecurityEntryButton, kSecurityFlickable, {}},
        {kErrorReportEntryButton, kErrorReportFlickable,
         {QString::fromUtf8(kRecordedExceptionControl)}},
        {kProvenanceEntryButton, kProvenanceFlickable, {}},
    };

    // Every actionable control this sweep saw, accumulated across all four pages. The
    // non-emptiness check after the loop reads this rather than re-finding one page's content:
    // the loop leaves the *last* page current, so looking up an earlier page's flickable finds
    // nothing and would report navigation order rather than anything about the walk.
    QStringList found;

    for (const Page& page : pages) {
        const QString entry = QString::fromUtf8(page.entryButton);
        QVERIFY2(clickButtonScrolled(entry, QString::fromUtf8(kAnalyzeListFlickable)),
                 qPrintable(QStringLiteral("%1 must appear in the Analyze page list").arg(entry)));

        QQuickItem* const content =
            findVisibleItem(_rootItem, QString::fromUtf8(page.contentFlickable), TestTimeout::mediumMs());
        QVERIFY2(content, qPrintable(QStringLiteral("clicking %1 must load its page content").arg(entry)));

        // The walk is over the union of the visual and object trees, so a pointer handler is seen:
        // a TapHandler is a QObject child of the item it handles and not a QQuickItem, which is
        // what a childItems() recursion misses. Sorted so the comparison is about membership and
        // not about discovery order.
        QStringList actionable = AeroraActionableControls::actionableControls(content);
        actionable.sort();
        found += actionable;

        QStringList recorded = page.recorded;
        recorded.sort();

        // Set equality, in both directions and by name. Asserted as a set rather than a count
        // because a count is satisfied by swapping one member for another, which is exactly how an
        // exception drifts onto a control nobody signed for. The same shape
        // _exactlyOnePurposeBuiltSeamIsDeclared uses.
        QVERIFY2(actionable == recorded,
                 qPrintable(QStringLiteral("%1 actionable controls changed.\n  recorded: %2\n  "
                                           "rendered: %3\nRequirement 5 criterion 1 admits one "
                                           "exception, the clipboard copy on SCR-HLP-03. A control "
                                           "added here waits on DG-ROL, or is recorded in the "
                                           "Gate_Register with the handler a reviewer read.")
                                .arg(entry, recorded.join(QStringLiteral(", ")),
                                     actionable.join(QStringLiteral(", ")))));
    }

    // The walk must actually find something, or every assertion above passes by walking an empty
    // tree. Asserted over the whole sweep: exactly one actionable control across every Aerora
    // Analyze page this suite reaches, which is Requirement 5 criterion 1's claim read end to end.
    //
    // Accumulated rather than re-found. An earlier draft looked the error report page's content up
    // again after the loop, which fails for a reason that has nothing to do with the posture: the
    // loop ends on the provenance page, so the error report content is no longer in the scene.
    found.sort();
    QVERIFY2(found == QStringList{QString::fromUtf8(kRecordedExceptionControl)},
             qPrintable(QStringLiteral("the sweep must find exactly the one recorded exception, "
                                       "and it found: %1. A walk that reached nothing would "
                                       "satisfy every set-equality assertion above for the wrong "
                                       "reason.")
                            .arg(found.join(QStringLiteral(", ")))));
}
