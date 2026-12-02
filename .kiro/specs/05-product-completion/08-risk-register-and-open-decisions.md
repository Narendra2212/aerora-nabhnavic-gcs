# Risk Register and Unresolved Decisions

Owner: **Tab 1**. Every risk, every open decision, every blocker, with a named owner.

Status vocabulary: [00-README](00-README.md#status-vocabulary).

## Contents

- [1. Blockers](#1-blockers)
- [2. Open decisions](#2-open-decisions)
- [3. New open decisions raised by the benchmark](#3-new-open-decisions-raised-by-the-benchmark)
- [4. Risk register](#4-risk-register)
- [5. Risks the overlay already mitigates](#5-risks-the-overlay-already-mitigates)
- [6. Honesty risks](#6-honesty-risks)
- [7. Decision escalation](#7-decision-escalation)

## 1. Blockers

**Two.** `D-005` and `Q-029` have since resolved and their rows are kept rather than deleted, so the
register reads as a history instead of only as a snapshot.

| ID | Blocker | Owner | Stops | Status |
| --- | --- | --- | --- | --- |
| ~~`D-006`~~ | **Build host.** Was: no `cmake`, `ninja`, `qmake`, `ctest`, `qmllint`, `clang-format`, `clang-tidy`, `pre-commit` or `just`; `C:\Qt` absent; disk insufficient and no administrator elevation | **User** | Was local compile, lint, launch and any claim needing a running application | **LARGELY RESOLVED on one host.** A Windows host now carries MSVC 14.44, Windows SDK 10.0.26100 and Qt 6.11.1, and the overlay **builds, launches and passes its suites there** — see [§1.1](#11-what-a-real-build-host-established). What remains is **hardware**, which this never was: no autopilot, no radio, no flight |
| `D-007` | **Product authorization.** External evidence required | **External** | Every product feature (`P7-PROF-003`) | `EXTERNAL EVIDENCE REQUIRED` |
| ~~`D-005`~~ | **Aerora git origin.** `origin` stays `https://github.com/mavlink/qgroundcontrol.git` and has never been pushed to | **User** | — | **RESOLVED.** An `aerora` remote is configured and `aerora/phase7-product-completion` is published on it |
| ~~`Q-029`~~ | **Operator role set** | **Product + operations** | — | **RESOLVED.** `DG-ROL` is `CLOSED`; the role set is settled and signed in `closures/DG-ROL.role-set.json`. See below |

### 1.1 What a real build host established

A Windows deployment host was provisioned and the overlay built on it. This is the first execution
outside a hosted CI runner, and it produced facts rather than only a green tick.

| Evidence | Detail |
| --- | --- |
| Build | 2557 targets, zero failed steps, `QGroundControl.exe` 128.2 MB Debug. Configure logs `Custom build directory detected: aerora`, so the overlay is active — `R7-02` checked locally, not just in CI |
| Suites | **Aerora Unit 37/37 and Integration 6/6** pass on the host. The wider `-L Unit` label is 366 tests at 96%, and all 16 failures are upstream QGC (no Bluetooth adapter, NTRIP TLS, a resource-audit timeout, four `CMake.*` config meta-tests), none Aerora |
| Runtime store | The running application creates its six-table schema at `<savePath>/aerora/aerora.db`, `user_version=1`, `journal_mode=wal`, and writes one `Sessions` row: `customBuild=1`, `authzEnforced=0`, `baseCommit`/`overlayCommit` both the built commit. **That row is `R7-02` and honesty risk 4 evidenced at runtime** rather than argued |
| Teardown | A clean close sets `endedUtcMs` and checkpoints the WAL (4 KB → 64 KB), so `cleanup()` and `_teardownPersistence()` are exercised |
| Startup self-report | The application logs, unprompted, `no platform key protector available: MAVLink signing keys remain stored WITHOUT protection at rest` and `command authorization is NOT being enforced` |
| Interface | The Fly view renders and the toolbar shows **"Command authorization: not enforced"** — `SCR-SHL-03` observed, not inferred. **Disconnected only**: no vehicle was attached, because the recommended simulator does not run on this platform (see the note below), so no vehicle-dependent screen has been seen populated |
| `clang-tidy` | **0 diagnostics** over all 57 overlay compilation units, with a positive control proving the harness reports: the same invocation returns 17 on upstream `NTRIPConnectionStats.cc`. Version 19.1.1 locally against the `analysis.llvm_version: 18` CI pins |
| `cppcheck` | **36 findings, none at `error` or `warning` severity** — 14 `returnByReference`, 11 `useStlAlgorithm`, 3 `shadowFunction`, 3 `ignoredReturnErrorCode`, 3 `CastIntegerToAddressAtReturn`, 1 `knownEmptyContainer`, and style or performance throughout. The three classes that could have been real were each run down and none is a defect — see [§1.2](#12-what-cppcheck-found-and-what-it-did-not) |
| `qmllint` | First run ever: **205 warnings, all `unqualified`, all in `aerora/`**. Reduced to 83, then to **0** when `D-UI-08` was decided — 76 suppressed inside the four setup-page delegates, 7 fixed. See [§4.2](#42-which-qmllint-harness-is-authoritative) |
| `clazy` | **Not run.** It is a clang plugin that has to be built against LLVM development libraries, which is why `build-config.json` pins `clazy_revision` and `clazy_sha256` for CI to build it. Infeasible on this host; it stays never-executed |
| `pre-commit --all-files` | **Cannot complete on Windows**, and the cause is the host rather than the overlay: the `vale-sync` hook is `language: golang`, so pre-commit builds a Go environment that vendors the Docker module, whose `testdata` filenames run past 260 characters. With `LongPathsEnabled=0` it fails identically on every attempt with `WinError 3`. `SKIP` does not help, because the half-created cache is scanned before any hook runs. The gate's authority is the Linux `Aerora Lint` leg, which runs these hooks over `aerora/` on every push and is green |

**What this does not establish.** Every number above is a Debug build against `MockLink` on one
developer host. Nothing ran against an autopilot or a radio, nothing flew, and
`isAuthorizationEnforced()` is still `false`. The ceiling moves from "compiled and CI-tested" to
"built, launched and observed on a host" — a real rung, and still below anything that may be called
verified.

Two local deviations from the CI configuration, both recorded because a local green is not a CI
green: `QGC_ENABLE_GST_VIDEOSTREAMING=OFF` (the SDK is an 880 MB download) and
`QGC_USE_CACHE=OFF` (ccache 4.10.2 cannot handle MSVC `/Yc` precompiled headers, and
`CMAKE_CXX_COMPILER_LAUNCHER` is cached so the flag alone does not clear it — a fresh binary
directory is required).

Practical notes for the next person provisioning a host, each of which cost time: **aqtinstall
3.3.0 cannot install Qt 6.11.x** because Qt changed its repository layout (6.8.1 publishes
`qt6_681/qt6_681/`, 6.11.1 publishes `qt6_6111/qt6_6111_msvc2022_64/`, and the released aqt
requests the doubled path and 404s) — the upstream development build handles it. The Visual Studio
installer **silently installs the compiler without a Windows SDK when not elevated**, reporting
`iselevated: False` and exit 1603 or 5007. And with `QGC_ENABLE_GST_VIDEOSTREAMING=OFF`,
`test/VideoManager/GStreamer/CMakeLists.txt` has no `QGC_ENABLE_GST_VIDEOSTREAMING` guard where
`src/VideoManager/VideoReceiver/GStreamer/CMakeLists.txt` does, so `GStreamerTest`'s slots are
moc'd while their bodies compile away and the application fails to link with ten `LNK2019`s. That
last one is an upstream QGC defect; it is recorded here rather than patched, because no shipped or
CI configuration builds with GStreamer off.

**`tools/simulation/mock_vehicle.py` does not run on Windows**, which matters because it is the
recommended way to populate the vehicle-dependent screens. It opens its link as
`udpout:{host}:{port}` (line 123), and a pymavlink `udpout` socket connects to the destination
without binding a local address. Sending works — the script prints its position and reports itself
running — and then the first `handle_commands()` call dies in `recvfrom()` with
`OSError: [WinError 10022]`, `WSAEINVAL` for a receive on an unbound socket, which Linux permits and
Windows does not. It fails on every loop iteration, so the mode cannot work rather than being
flaky. A `udpin` link or an explicit bind would fix it; that is an upstream tool defect and is
recorded rather than patched. The consequence for this register is that **the ten screens have still
not been driven with vehicle data**, and the `§1.1` interface evidence is limited to what a
disconnected station renders.

### 1.2 What `cppcheck` found, and what it did not

Run with `--library=qt` — without it the output is dominated by `unknownMacro` "errors" for
`QGC_LOGGING_CATEGORY`, `Q_ENUM` and `Q_DECLARE_LOGGING_CATEGORY`, which are the tool not knowing Qt
rather than anything about the code. With the Qt macros understood: **36 findings over
`aerora/src`, none at `error` or `warning` severity.**

Three classes could have been real. None was, and the reasoning is recorded so the next run does not
re-investigate them:

| Finding | Verdict |
| --- | --- |
| `CastIntegerToAddressAtReturn` ×3 — "returning an integer in a function with pointer return type" at `AeroraStateValue.h:152`, `AeroraFactGroupBase.h:166`, `AeroraFreshness.h:119` | **False positive.** All three are plain pointer getters returning a pointer member — `Fact *fact()`, `AeroraFreshness *_freshnessEvaluator()`, `RuntimeScheduler *scheduler()`. Without full include resolution cppcheck cannot type the member, assumes an integer, and flags the return |
| `knownEmptyContainer` — "iterating over container `declaredIndicators()` that is always empty" at `AeroraToolIndicators.cc:60` | **Correct, and intentional.** `declaredIndicators()` returns `{}` literally: the overlay declares no *vehicle* tool indicator, and its one indicator reaches the toolbar through the non-vehicle `toolBarIndicators()` registry. Empty by construction, in the same shape as the overlay's other empty-by-default registries |
| `ignoredReturnErrorCode` ×3 — `QSqlQuery::prepare()` unchecked at `AeroraVehicleStore.cc:72`, `:84`, `:105` | **Real, already handled one step later.** Each `prepare()` is followed by an `exec()` that *is* checked, and whose failure path calls `recordWriteFailure()` with `lastError().text()`. A failed `prepare()` surfaces there with a better message than a separate check would give. Checking both would add three branches that can only fire together |

So two independent C++ analysers now report the overlay clean: `clang-tidy` at zero, and `cppcheck`
at zero defects. Neither is evidence that the code is correct — they are evidence that it is free of
the classes those tools detect, which is a narrower claim and the only one available from static
analysis.

### Why `D-006` is listed first

It was listed first because it blocked every *claim*: 105 C++ files and 4 QML files had never been
through a compiler or a linter, 14 tests had never run, and the honest ceiling for all Phase 7 work
was `IMPLEMENTED-UNCOMPILED`.

**Three Aerora CI legs have since changed what it blocks, and the row above is narrowed rather than
closed.** `aerora-lint.yml`, `aerora-linux.yml` and `aerora-windows.yml` build the overlay and run
its registered suites on both platforms — 34 `Unit` and 9 `Integration` entries green on the latest
Linux run — so "never compiled, never executed" is no longer true of the overlay. What `D-006` still
blocks is unchanged and is not small: no build on the deployment host, no linter or QML tooling
locally, no running application to look at, and therefore no claim that rests on observing the
software behave. Every CI run is a Debug build against `MockLink` on a hosted runner, so the gap that
remains is not compilation but **execution against real hardware**.

The ceiling moved accordingly: from "reviewed source" to "compiled and CI-tested against a simulated
vehicle". That is a real rung, and it is still several below anything that may be called verified.

### `Q-029` was a blocker as well as a decision, and it has resolved

It was both, and its effect was a hard stop: `AeroraCorePlugin::authorizeMavCommand()` returns `true`
and warns once, and `isAuthorizationEnforced()` reports `false`. The station was honest about it,
which was the best available position, and it meant **the product's second differentiator did not
exist yet** ([02 §7.2](02-gcs-reference-benchmark.md#72-operator-roles-permissions-and-a-command-audit-trail)).

`DG-ROL` has since closed over both parts. The role set is settled and signed, `ADR-014` is selected
as Option C and signed, and both accepted records carry a `guardPermissions` verdict permitting
`isAuthorizationEnforced()` to become true. What remains is the three installables the predicate
reads — identity provider, role resolver and a configured policy — which is implementation rather
than decision. [15](15-operator-identity-and-the-single-role-deployment.md) records what specifies
each, and the one input still owed by Product: what authenticates an operator, as distinct from what
identifies them.

The source still reports `false` and that is still correct. It changes when something is installed,
not when a document says it may be.

## 2. Open decisions

Carried from Phase 6 plus Phase 7 additions. 23 entries.

### Product decisions

| ID | Decision | Blocks | Status |
| --- | --- | --- | --- |
| ~~`Q-029`~~ | Operator role set | — | **SETTLED AND SIGNED.** Four roles, `closures/DG-ROL.role-set.json`, Product and operations, 2026-11-05. See [§1](#1-blockers) and [15](15-operator-identity-and-the-single-role-deployment.md) |
| `Q-021` / `Q-023` | Aerora complex item and mission command set | 5 screens, journeys 6.1 and 6.5 | `OPEN` |
| ~~`Q-036`~~ | Freshness budget values | `P7-MOD-013`, `P7-TEL-002`, `SCR-TEL-03` content | **SETTLED AND SIGNED.** `closures/DG-FRS.freshness-budget.json`, Product, 2026-11-05: `Attitude`, `Position` and `System` each take **ten times the expected update interval of the class**, resolved to microseconds at configuration time, so no absolute number is compiled in; `Configuration` carries an explicit exception and resolves to `ObservedFreshnessUnevaluated`. **Not implemented** — nothing calls `AeroraFreshness::setThreshold()`, so every class still reads unevaluated. Found still marked `OPEN` at this reconciliation |
| `Q-024` | Mission/payload command interaction | Fact-group implementation gate | `OPEN` |
| `Q4-004` | Consequences of disabling vendor firmware factories | — | `OPEN` — neither factory disabled |
| ~~`D-DAT-03`~~ | Fleet identity format | — | **SETTLED, SIGNED AND BUILT.** `closures/DG-FLT.identity-format.json`, Product, 2026-11-05: a UUIDv4 minted by the station on first contact from `AUTOPILOT_VERSION.uid2` falling back to `uid`, permanent for the airframe, and derived from the board rather than the MAVLink sysid. `AeroraVehicleStore` implements it and is CI-tested |
| — | Power thresholds, arbitration, tether/battery transition, safety actions | `P7-PWR-003`..`006` | `OPEN` — **none invented**; four `false` flags and `kDefinedThresholdCount == 0` enforce it |
| — | Payload ICD / painting reported-value set | `SCR-LIV-03`, `SCR-MIS-05`/`06`, journey 6.1 | `OPEN` |
| — | Reported-consumable set and an approved consumption model | `SCR-MIS-06` | `OPEN` — [benchmark §7.4](02-gcs-reference-benchmark.md#74-consumable-constrained-multi-pass-work) |
| ~~`P7-AUDIT-003`~~ | Must an unauditable *allow* be denied? | — | **ANSWERED: deny for actuating classes.** `closures/DG-ROL.authorization-scope.json`, Architecture, 2026-11-05 — denied for `payload` and `manual-control`, counted and allowed for `command`, `parameter` and `mission`, so an audit outage cannot start refusing the command to land. Not yet implemented: the two actuating seams are unbuilt, and `AeroraCommandAuthorizer` counts without blocking today |
| `D-NAV-01` | Top-level entry: hub (decided) vs `SelectViewDropdown.qml` fork | Nothing — hub is sufficient | **DECIDED** (hub); fork deferred and available |

### Architecture decisions

| ID | Decision | Owner | Blocks | Status |
| --- | --- | --- | --- | --- |
| ~~`ADR-014`~~ | Outbound authorization scope, Options A/B/C | Architecture | — | **SELECTED: Option C**, signed in `closures/DG-ROL.authorization-scope.json`, Architecture, 2026-11-05. [Doc 30's own ADR-014 status line still reads `OPEN`](../03-implementation-specification/30-outbound-command-security-audit.md#adr-014-outbound-authorization-scope) and is Architecture's to update |
| `P7-DAT-002` | Local persistence design | Tab 1 | 7 screens; carries `Q-037` durability and, since `DG-STO` closed, tamper-evidence as a signed decision rather than a built mechanism | **CLOSED — `DESIGNED`.** [09](09-local-persistence-architecture.md). Seven new decisions `D-DAT-01`..`07` fell out of it; six are now signed and only `D-DAT-06` is open ([below](#new-decisions-raised-by-wp1-c)) |
| `P7-AI-004` | GPU/autonomy interface | Architecture + external | 2 screens, journey 6.4 | `OPEN` — **no endpoint, schema or response may be invented** |
| `D-UI-06` | Multi-station authority | Architecture | `SCR-SHL-03`, `SCR-LIV-07` | `OPEN` — [new, §3](#3-new-open-decisions-raised-by-the-benchmark) |
| — | Authorization lifetime: re-evaluate on retry? | Architecture + Tab 2 | — | `OPEN` — bounded to enqueue time; **no second check added** |
| — | Absorb `aerora/src/Supervisory/` into Telemetry? | **Tab 1** | — | `OPEN` — **deferred**; ownership resolved to Tab 4 instead |

### Engineering decisions

| ID | Decision | Owner | Blocks | Status |
| --- | --- | --- | --- | --- |
| ~~`Q-037`~~ / ~~`Q4-003`~~ | Audit integrity mechanism | Tab 2 | 2 screens, journey 6.6 | **SETTLED AND SIGNED.** `closures/DG-STO.tamper-evidence.json`, Tab 2 and security architecture, 2026-11-05, settling the audit chain construction, the protected chain anchor of `D-DAT-05` and the `AeroraPlatformKeyProtector` backend for each of the five target platforms. Durability is built — WAL + `synchronous=FULL` for audit, `ON DELETE RESTRICT`, write-failure accounting. **`isTamperEvident()` is not implemented**: the record is permission to build the anchor, not the anchor. Found still marked `PARTIALLY RESOLVED` and blocked on `D-006` at this reconciliation |
| — | Platform key protection per OS | Tab 2 + architecture | `P7-SEC-003` | `OPEN` — **no backend on any of the 5 platforms, and gated on `D-006`: an untested crypto backend is worse than none** |
| `Q-035` / `R-021` | Overlay test configuration leg | Tab 8 + CI | All denial-path tests | `OPEN` |
| `Q-018` | Aerora `MAV_AUTOPILOT` value | Firmware | — | `OPEN` — **Aerora claims `Generic`; no value invented** |
| `Q-007` | Flight-mode / authority mapping | Firmware + product | `P7-MOD-030` content | `OPEN` |
| `Q3-009` | Capability presence reporting | Firmware | `SCR-VEH-03` content, autonomy preconditions | `OPEN` |
| `IF-MAV-022` | Telemetry source attribution | Dialect | `P7-TEL-005` | `OPEN` |
| `D-004` | Radio transport / ADR-002 | Hardware | `P7-RAD-005` | `DEFERRED` — **no radio attached** |
| `D-UI-01` | QML-safe enforcement read path | Tab 2 + Tab 7 | — | **CLOSED** — `AeroraSecurityStatus` (WP2-B). A read-only projection that holds no security state and reaches no security type; audited by `AeroraUiSafetyTest` with no writable property, no `Q_INVOKABLE` and no slot. Found still marked `OPEN` at this reconciliation after the code had landed |
| `D-UI-02` | `UI-A11Y-03` contrast target value | Tab 7 + product | Acceptance | `OPEN` |
| `D-UI-05` | Aerora Qt Quick Test target timing | Tab 1 + Tab 7 | 16 QML tests | `OPEN` — recommend at first need |
| `D-UI-07` | Should `AeroraUiSafetyTest::auditedTypes()` be **derived** rather than hand-listed? | Tab 7 | Nothing today; it is the durable fix for `R7-19` | `OPEN`, and **narrowed from two options to one** by measurement — see [§4.1](#41-d-ui-07-the-derived-set-is-obtainable-and-the-hand-list-is-currently-exact). The hand-list is also now **mechanically confirmed correct for the first time**, which `R7-07` noted it never had been |
| ~~`D-UI-08`~~ | How to clear the 76 `UnqualifiedAccess` warnings in the four `SetupPage`-rooted screens | Tab 7 + architecture | Nothing shipped; a clean `qmllint` run | **RESOLVED 2026-11-27: the warnings are accepted, scoped to the delegate rather than the file.** The option taken is the third of the three — accept them — selected by the owner; the upstream `SetupPage` change was declined as disproportionate to a lint count, and qualifying `vehicleComponent` remains impossible. Each of the four screens now carries a `// qmllint disable unqualified` block **opened inside its `Component` and re-enabled before that `Component` closes**, so the delegate is exempt and the rest of every document stays checked. This is placeable precisely because all 76 fall inside the delegate: they are `root.`- or `qgcPal.`-qualified reads that `qmllint` cannot follow across the `Component` boundary without `pragma ComponentBehavior: Bound`, which this row already records as unusable here (`f24d698fa`, reverted in `738bd28d1`). **The Aerora QML module now lints clean, 83 → 0** — see [§4.2](#42-which-qmllint-harness-is-authoritative) for the harness that number comes from and the 7 findings that were fixed rather than suppressed |
| ~~`D-DAT-08`~~ | How a size cap is measured, given the shipped SQLite cannot attribute bytes to a table | Tab 2 + architecture | `D-DAT-01`'s size half; nothing else | **RESOLVED 2026-11-27: the size cap is advisory on this toolchain.** Selected by the owner over linking a SQLite built with `SQLITE_ENABLE_DBSTAT_VTAB`, which would buy the size half at the price of a build-supply-chain dependency to be carried on every platform. **No approximation is substituted**, which was the one disallowed outcome: `pruneEventsToFitBytes()` continues to refuse and delete nothing when `canMeasureEventBytes()` is false, already asserted by `AeroraStoreRetentionTest` at a cap of zero. The mechanism half therefore needed no code. **What this decision does not do is make the cap visible to an operator**: `D-DAT-01` signs both caps as operator-adjustable `SettingsFacts` and no such setting exists, so `AeroraStoreRetention` still has no caller anywhere outside its own test — raised as [`R7-25`](#4-risk-register) rather than left inside a decision that now reads closed |
| `Q-040` | Visual distinguishability verification | Product | `DEMO` verification | `OPEN` |

### Resolved this pass

| ID | Decision | Resolution |
| --- | --- | --- |
| `P7-AUTH-003` | `src/FactSystem` / `PARAM_SET` ownership | **`OPEN — UNASSIGNED` → `OPEN — ASSIGNED (Tab 9)`.** The decision is still open; the owner is not. [07 §2](07-phase-7-work-packages-and-ownership.md#2-tab-numbering-resolution) |
| — | Tab 7 numbering collision (UI vs Fact System) | **Resolved.** Tab 7 = GUI, Tab 8 = build/test, Tab 9 = Fact System |
| — | `aerora/src/Supervisory/` ownership | **Resolved to Tab 4.** The directory move stays deferred |
| `D-NAV-01` | Top-level entry point | **Decided: hub via `analyzePages()`. Zero forks.** Fork deferred and available |
| `D-UI-03` | `AeroraStateValue::capability` `WRITE` | **CLOSED.** U3, `a7b317f89`, `IMPLEMENTED-UNCOMPILED` |
| `D-UI-04` | `AeroraControlsModule` missing `IMPORTS QGC` + alias | **CLOSED.** U2, `a73699796`, `IMPLEMENTED-UNCOMPILED` |
| HO-TAB7-02 | Interceptor install | **CLOSED.** U1, `84bbb3a6e`, `IMPLEMENTED-UNCOMPILED` |
| `P7-DAT-002` / `P7-DAT-005` | Local persistence | **CLOSED at `DESIGNED`.** [09](09-local-persistence-architecture.md) |

### New decisions raised by WP1-C

Seven, in [09 §14](09-local-persistence-architecture.md#14-open-decisions). **Six have since been
signed and one is still open**, which is the reverse of how this paragraph read until this
reconciliation:

| Decision | State |
| --- | --- |
| ~~`D-DAT-01`~~ retention caps | **SIGNED.** `closures/DG-STO.retention.json`, Product, 2026-11-05 |
| ~~`D-DAT-02`~~ whether audit may be deleted at all | **SIGNED.** Same record: no, export only |
| ~~`D-DAT-03`~~ fleet identity | **SIGNED AND BUILT.** `closures/DG-FLT.identity-format.json` |
| ~~`D-DAT-04`~~ event categories | **SIGNED.** Same record as `D-DAT-01`: nine categories, stored values 0–8 |
| ~~`D-DAT-05`~~ protected chain anchor | **SIGNED.** `closures/DG-STO.tamper-evidence.json`, Tab 2 and security architecture |
| `D-DAT-06` encryption at rest | **`OPEN`.** Named in no Closure_Record. The one genuinely open member of this set |
| ~~`D-DAT-07`~~ multi-instance behaviour | Engineering, Tab 1 |

**No default retention value was invented, and none needed to be.** `D-DAT-01` is settled as
operator-adjustable `SettingsFact`s in the Aerora settings group, mirroring how `maxCacheDiskSize`
drives tile pruning, defaulting to **365 days of age** and **2 GB of total size** across `Events`
and `EventValues`. Those two numbers are Product's, recorded in the Closure_Record and transcribed
here rather than chosen (`P7-NOINV-002`). `Sessions` follow `Events`; `Vehicles` are never pruned
automatically; and the caps cannot reach an audit record, because `AuditRecords` uses
`ON DELETE RESTRICT` where every other table uses `CASCADE`.

**The mechanism is still not wired to the decision.** `AeroraStoreRetention` is referenced by
nothing but its own test, so no cap is applied at runtime. That is now an implementation gap rather
than a decision gap.

### Reconciliation debt this pass created and did not pay

`R7-20` is the risk that a status row closes while the prose still calls the defect live. This pass
updated `Q-036`, `D-DAT-01`, `D-DAT-02`, `D-DAT-04` and `D-DAT-05` in the live Phase 7 documents
(`01`, `06`, `07`, `08`, `09`) and in [29](../03-implementation-specification/29-integration-status.md),
and the grep for those five reading `OPEN` comes back empty outside the exclusions below.

**`Q-037` was not reconciled past this document, and that is a known inconsistency rather than an
oversight.** Its decision is signed in `closures/DG-STO.tamper-evidence.json`, so the row in §2 now
says so, while these still carry the older reading:

| Still reading `Q-037` as open or partially resolved | Why it was left |
| --- | --- |
| [34 §status, §contract, §decisions](../03-implementation-specification/34-audit-sink-and-security-status-contract.md) | Tab 2's contract document. Most of its lines describe `isTamperEvident()` returning false, which is still true, so each needs reading individually rather than a status substitution |
| [31](../03-implementation-specification/31-layer-1-security-command-boundary.md), [29 §decisions](../03-implementation-specification/29-integration-status.md), [19 `IF-LOG-020`](../03-implementation-specification/19-interface-traceability.md) | Same shape: a mix of decision status and implementation status in one cell |
| [01 §`P7-AUDIT-002`](01-product-requirements-and-completion-plan.md), [06 §`P7-AUDIT-002`](06-requirements-to-test-traceability.md) | Requirement and traceability rows owned by their tabs |
| ~~[10 §9](10-parameter-write-path-and-authorization-boundary.md#9-open-questions-and-dependencies)~~ | **PAID.** Its "unchanged by this investigation" table had `Q-029`, `ADR-014`, `Q-037` and `D-006` at their pre-closure states, and §7 declined to select an enforcement location *because* `Q-029` and `ADR-014` were open. All four rows are reconciled and §7 carries an update recording that its precondition is gone, so Tab 9's deliverable is work rather than a wait |
| `21`, `22`, `25`, `33` (Phase 4 and Phase 6 records) | **Deliberately untouched.** Dated records of a past state; rewriting them would destroy the history this register depends on |
| `requirements.md` §gate rules | Conditional `SHALL` rules for the Gate_Review, not status claims |

Owner: **Tab 2** for `34`, `31`, `29` and `19`; the owning tab for `01`, `06` and `10`. The
distinction each needs is the one this pass applied to `D-DAT-01` and `D-DAT-05`: a signed decision
with no implementation is an implementation gap, and saying `OPEN` for it overstates what is
undecided while understating what is unbuilt.

## 3. New open decisions raised by the benchmark

Three. Each is a finding from [02](02-gcs-reference-benchmark.md), not a pre-existing gap.

### `D-UI-06` — multi-station authority

| Field | Detail |
| --- | --- |
| Raised by | **Veronte** (multiple interconnected stations operating simultaneously) and **Visionair** (an explicit "designated operator" concept) |
| The gap | Aerora supports multi-*vehicle* through upstream `MultiVehicleManager`. It has **no requirement covering multi-*station* authority** — which station holds authority, how it is displayed, how it transfers |
| Why it matters | Two independent commercial products treat this as a first-class concept. An industrial customer with two operators will ask |
| Owner | **Architecture** |
| Blocks | `SCR-SHL-03`, `SCR-LIV-07` content. Not blocking today — Aerora is single-station |
| Status | `OPEN` |

### Consumable-constrained multi-pass work

| Field | Detail |
| --- | --- |
| Raised by | **QBase 3D** segments large sites by flyable area; **eMotion** manages battery changes. **Neither models a job bounded by a payload-carried consumable** |
| The gap | Painting, firefighting and agriculture are all consumable-bounded, not battery-bounded. No reference product addresses it |
| Constraint | `P7-ARCH-005` prohibits a station-derived consumption projection without an approved method. `kRemainingEnergyEstimationImplemented = false` is the precedent |
| Owner | **Product + engineering** (Tab 6 specifies, product approves the model) |
| Blocks | `SCR-MIS-06`, and the realistic form of journey 6.1 |
| Status | `OPEN` |

### HowayGIS product identity

| Field | Detail |
| --- | --- |
| The gap | "HowayGIS" resolves to Shanghai HowayGIS Infotech, a GNSS and geospatial vendor whose documented products are field devices. **No GCS or flight-control software was located** |
| Action needed | If a specific HowayGIS flight application is intended, the exact product name. Otherwise the entry is dropped |
| Also unresolved | "MissionGuidance" and "Route Planning" did not resolve to products. "U-Pilot" is an **autopilot** — the GCS counterpart is U-See, which was benchmarked instead |
| Owner | **Product** (whoever supplied the reference list) |
| Blocks | Nothing. The benchmark has 15 verified entries |
| Status | `OPEN` |

## 4. Risk register

Ranked by exposure. Probability and impact are judgements; the evidence column is not.

| ID | Risk | P | I | Evidence | Mitigation | Owner |
| --- | --- | --- | --- | --- | --- | --- |
| ~~`R7-01`~~ | **The first build reveals substantial compile and lint failure**, and the gap between "reviewed source" and "working software" turns out to be large | — | — | Was: 105 C++ files never compiled, 4 QML files with zero tooling | **LARGELY REALISED AND ABSORBED.** The overlay now builds and tests green on two platforms in CI, so the measurement was taken. It cost a run of compile errors fixed forward one at a time — missing includes, an incomplete type, a mis-suffixed Qt header — which is the predicted shape rather than a surprise. The residue is the Windows `AeroraProfileRegistryTest` process-exit timeout, a confirmed intermittent | Tab 8 |
| `R7-02` | **`QGC_CUSTOM_BUILD` is not set and nobody notices.** The overlay compiles, the application starts, the authorization gate is never consulted | Medium | **Critical** | ADR-012. `QGCCorePlugin::instance()` routes to `CUSTOMCLASS` only under that definition | Make the CI leg **assert** it. Surface it in `SCR-SHL-04` provenance. This is the worst failure mode in the build because it is invisible | Tab 8 + Tab 1 |
| `R7-03` | **The product ships with an authorization point that permits everything.** No longer because `Q-029` is open — that is signed — but because no credential seam can produce an authenticated operator | Medium | **Critical** | `isAuthorizationEnforced()` returns `false` today, and `authorizeMavCommand()` returns `true` with one latched warning | `P7-FLY-004` is `FORBIDDEN-UNTIL`, so no action control can ship into the gap. `SCR-SHL-03` and `SCR-SEC-01` make the state visible to the operator, and the audit trail now durably records every command that passes. **Escalate — see [§7.2](#2-q-029--the-operator-role-set-resolved--superseded-by-the-credential-seam)** | Product |
| `R7-04` | **A tab invents a value to unblock itself** — a freshness budget, a threshold, a capability, a MAVLink identifier | Medium | High | 11 `OPEN` product decisions block real work. The temptation is structural | The ten `false` flags, `kDefinedThresholdCount == 0`, and the static MAVLink-identifier check. `P7-NOINV-002`: emit the requirement ID, not a number | All tabs; Tab 1 enforces |
| `R7-05` | **The class-X fork count rises above 0** and upstream rebase stops being mechanical | Medium | High | 3 fork candidates identified, all currently declined | `AeroraQmlOverrides::forbiddenPaths()` + `AeroraUiFoundationTest`. Every class-X fork needs a recorded fork point, a named owner and a drift review (`P7-ARCH-023`) | Tab 7; Tab 1 approves |
| `R7-06` | **A source is added without a manifest entry.** It compiles into nothing, silently | Medium | Medium | The manifest is hand-maintained; the aggregation does not glob | Re-run `aerora-manifest-check.ps1` after **every** commit that adds a file. It has caught 0 problems so far across 109 entries | All tabs |
| ~~`R7-07`~~ | **`AeroraUiSafetyTest` fails on first run due to a list error**, and the failure is read as a regression or, worse, the test is weakened to make it pass | — | — | Its reviewed-method lists were derived by reading headers, never by running | **DID NOT OCCUR.** The suite runs in the Aerora `Unit` label on both platforms and passes, so the hand-derived lists were correct. `D-UI-07` — deriving the audited set rather than listing it — stays open as the durable fix, because the list being right once is not the same as it staying right | Tab 7 |
| `R7-08` | **The 19 `SPECIFIED-NOT-DESIGNED` screens get designed anyway**, by inventing the decisions that block them | Medium | High | 16 of 19 are decision-blocked. Schedule pressure acts on exactly these | [05 §4](05-implementation-dependency-graph.md#4-what-is-blocked-and-by-what) names the blocker per screen. A design that resolves its own blocker must be rejected in review | Tab 1 |
| `R7-09` | **The programme accumulates source that has never run on real hardware** | Medium | **High** | Was 109 files with zero executions. CI removed the compile-and-test half; a provisioned host has since removed the deployment-host half, and the overlay has been **built, launched and observed** there ([§1.1](#11-what-a-real-build-host-established)). What remains is **zero executions on hardware and zero in flight**, which is the half that was always the point | Narrowed twice and not closed. A Debug build against `MockLink` on a developer host cannot establish a flight claim, and running the application is not validating it. **Still escalate** — the remaining gap needs an autopilot, a radio and a flight test, none of which any amount of local work substitutes for | User |
| `R7-10` | **`geoMapVisualQML()` is omitted** on the Aerora complex item and the item is silently invisible under the GeoMap engine | Medium | Medium | `mapVisualQML()` is pure virtual and enforced; `geoMapVisualQML()` returns `QString()` by default | `SCR-MIS-04` is a **separate** inventory entry so the omission is visible in the screen count, not buried in an item's definition of done | Tab 5 |
| `R7-11` | **An interface gets a mock implementation** to make a screen demonstrable | Low | **Critical** | 8 interfaces with no implementation, 6 of them decision-gated | `AeroraPayloadCommandSink` and `AeroraPlatformKeyProtector` are deliberately unimplemented for safety. Phase B rule: **identify missing functionality, do not create mock production behaviour** | All tabs; Tab 1 enforces |
| `R7-12` | **`registerCustomSettingsGroup()` is called with a wrong accessor name** and the group is silently deleted | Medium | Low | The call **takes ownership** and deletes a rejected group. Accessor must be camelCase JSON stem + `Settings`, matching `^[a-z_][A-Za-z0-9_]*$`, no collision with a built-in | Record the exact expected accessor name in the settings specification. A startup assertion would be better | Tab 7 |
| `R7-13` | ~~U3 lands without the test entry removal~~ | — | — | — | **CLOSED.** U3 landed with both halves in one change (`a7b317f89`). The deviation list is now empty, so the assertion is stricter and this failure mode no longer exists | Tab 4 |
| `R7-14` | **Upstream drift breaks a consumed seam silently.** A signature change is a compile error (safe); a semantic change is not | Low | High | The interceptor's self-check reports `isInstalled() == false` if the engine is created elsewhere. Other seams have no such check | WP8-D drift tooling. Prefer seams whose breakage is a compile error | Tab 8 |
| `R7-15` | **`PARAM_SET` is gated by nothing** and someone claims Aerora authorizes vehicle reconfiguration | Low | High | `ParameterManager.cc:319`, `:398`. The command gate covers `MAV_CMD` only. [10](10-parameter-write-path-and-authorization-boundary.md) has since traced the path and named `ParameterManager::_mavlinkParamSet` at `:306` as the sole funnel with two callers, six entry points and four bypasses | `P7-AUTH-003`'s **ownership half is discharged; its policy half is still `OPEN`** and is Tab 9's. The blocker §7 cited — `Q-029` and `ADR-014` open — is gone, and C1 was already mapped to the Option C that architecture selected, so the selection is takeable. **It must not be taken by installing a seam while `isFullyConfigured()` is `false`**: that adds a claim surface without enforcement, which is this risk inverted. **No parameter-authorization claim is supportable today.** **Selected 2026-11-27: deferred until the credential seam can produce an authenticated operator.** The alternative considered and declined was to build the seam now in a counting-and-allowing form, so that the audit trail covers parameter writes before enforcement exists; it was declined because an audit record of an unauthorized write that was permitted is a record of the gap rather than a control over it, and the screen that would then have to describe it is the one `AeroraSecurityPosturePage.qml` already uses to say `PARAM_SET` is uncovered. Nothing about the selection is blocked on a value or an owner — it is blocked on `isAuthorizationEnforced()`, which is [§7](#7-decision-escalation)'s credential question | Tab 9 |
| `R7-16` | **Accessibility and WCAG get claimed** on the strength of the design rules rather than testing | Low | Medium | `P7-SET-005` already says conformance is not claimed | Keep `P7-SET-005` in every deployment document. Conformance needs assistive-technology testing and expert review | Tab 7 |
| `R7-17` | **The hub becomes a dashboard of green tiles** that are green because nothing was checked | Medium | Medium | It is the default shape for a hub screen | `SCR-SHL-01`'s anti-requirement is explicit: it must be the overlay's honest self-report, including what did **not** attach | Tab 7 |
| `R7-18` | **A latent type error blocks a whole test binary at first build.** Confirmed, not hypothetical | **Confirmed** | Medium | `AeroraMissionTest.cc` passes `QString` to `expectLogMessage(const char *)` at 11 sites. One declaration, no overload, no conversion | `HO-TAB1-01` to Tab 5. The scan that found it also cleared the other 47 call sites and verified every category string, so the class is closed rather than sampled | Tab 5 |
| `R7-19` | **A new QML-reachable type is added without being added to the safety audit**, so `P7-AUTH-004`'s ratchet silently stops covering the whole surface | **Occurred** | High | Was 12 QML-registered overlay types with 10 in `auditedTypes()`: `AeroraSecurityStatus` arrived with Tab 2's WP2-B and `AeroraFreshness` had been uncovered since Phase 6. **The count is now 13 registered and 13 audited, confirmed against `moc`'s metatypes output rather than by reading headers** ([§4.1](#41-d-ui-07-the-derived-set-is-obtainable-and-the-hand-list-is-currently-exact)) | `HO-TAB1-03` to Tab 7, applied. The gap is closed *today*, and the risk stays open because nothing prevents the next type arriving unaudited — the list is still hand-maintained, and being right once is not staying right. **The durable fix is a test that derives the audited set**, which `D-UI-07` has now narrowed to a choice between three known costs | Tab 7 |
| `R7-20` | **A status row is closed while the prose still describes the defect as live.** Observed, not hypothetical | **Observed** | Medium | `HO-TAB4-03`'s first pass closed `D-UI-03`, HO-TAB7-01 and `R7-13` but left five passages in the same six documents calling the writable property a live defect | A documentation handoff closes when a grep for the old claim comes back empty, not when the status column flips. [07 §7](07-phase-7-work-packages-and-ownership.md#7-handoff-protocol) records the rule | Tab 1 |
| `R7-21` | **Two tabs commit into one shared working tree and one publishes the other's unfinished state.** Occurred three times this session | **Occurred** | Medium | `a7b317f89` published Tab 4's U3 mid-validation; `7e41a529e` absorbed Tab 1's staged reconciliation and Tab 9's doc 10. No work was lost in any case, but `7e41a529e`'s message asserts `HO-TAB1-02` is `PARTIALLY APPLIED` while the document it committed says `CLOSED` | [07 §6 Who commits what](07-phase-7-work-packages-and-ownership.md#who-commits-what): stage by explicit path, never `git add -A`, verify `git diff --cached` before committing, and let the owner confirm the published state | Tab 1 |
| `R7-22` | **A Windows unit-test process hangs on exit and CTest reports a timeout**, so a green change reads as a regression and the reflex is to go looking in the diff | **Occurred twice** | Medium | Two runs, two *different* suites — `AeroraProfileRegistryTest` (`ab39605dc`) and `AeroraOperationGateEnforcementTest` (`f4bbb3cd1`). In both, every assertion passed in well under a second (13 passed / 14 ms in the second) and the process then sat until the 60 s CTest timeout. Windows only; neither suite is threaded, and the second ran alongside an unrelated change. **A third occurrence on 2026-12-01 at `c665da7a7`**: the Windows unit step ran 65 s wall with "Tests completed in 63 s" against the same 60 s per-test timeout, on a tree whose code state had been green two commits earlier at `e97a88316`. That is the signature again — assertions passing, then the process sitting — and it is why the register says re-run rather than read the diff. 4 failures in 14 Windows runs, of which these are 3 | **Diagnose before re-running, then re-run**: the signature is assertions passing followed by a hang, which is teardown rather than logic, so the diff is the wrong place to look. A re-run of the identical commit cleared the first occurrence. The durable fix is to find what fails to release at exit on Windows — a static destructor order, or a thread or `QSqlDatabase` connection not closed — rather than to raise the timeout, which would hide it | Tab 8 |

| `R7-23` | **A signed decision is unimplementable on the shipped toolchain, and the gap is invisible because the decision reads as closed.** Occurred | **Occurred** | High | `D-DAT-01` settles a 2 GB size cap across `Events` and `EventValues`. Attributing bytes to a table requires SQLite's `dbstat`, which exists only with `SQLITE_ENABLE_DBSTAT_VTAB`. **Qt 6.11.1 bundles SQLite 3.53.0 built without it** — verified by inspecting `qsqlite.dll` and `qsqlited.dll`, and Python's 3.49.1 lacks it too, so this is not a Qt quirk. The age half of the same decision is enforceable; the size half is not | `pruneEventsToFitBytes()` **refuses and deletes nothing** when attribution is unavailable, rather than substituting the whole-database size, which would delete the entire event log to reclaim bytes `AuditRecords` holds and must never give up. The refusal is asserted by `AeroraStoreRetentionTest` at a cap of zero, the most aggressive request the interface can make. **`D-DAT-08` resolved this on 2026-11-27: the size cap is advisory on this toolchain**, so the refusal is now the decided behaviour rather than a stand-in for one, and the `SQLITE_ENABLE_DBSTAT_VTAB` option stays available without being a precondition for anything. **The register must still not read `D-DAT-01` as done**: it is signed, half-built, half-unbuildable, and its settings half is now tracked as `R7-25` | Tab 2 |
| `R7-24` | **A platform-asymmetric test set makes a local run look complete when it is not**, so a change is cleared locally and fails in CI | **Occurred** | Medium | `AeroraVehicleConfigUITest` is deliberately unregistered on Windows — `aerora/CMakeLists.txt` records that registering it there "reports a harness defect as an overlay failure on every push". So a Windows `ctest -L Integration -R Aerora` reports **6 of 9** and reads as a pass. `f24d698fa` was cleared that way and broke all four setup pages on Linux | State the denominator, not the ratio: "6/6 on Windows" is not "Integration passes". For any change touching `SetupPage`-rooted QML, the Linux leg is the only coverage that exists, so push and wait rather than reading a local green. The same asymmetry will hide the next one | Tab 8 |
| `R7-25` | **A signed retention decision has a built, tested mechanism that nothing ever calls**, so "retention is implemented" is true of the class and false of the station | Medium | Medium | `D-DAT-01` signs both caps as operator-adjustable `SettingsFacts` in the Aerora settings group, defaulting to 365 days and 2 GB, "mirroring how `maxCacheDiskSize` drives tile pruning". **No such setting exists.** `AeroraStoreRetention` is complete and covered by `AeroraStoreRetentionTest`, and a search of `aerora/` and `src/` finds its only callers are that test — no production code constructs it, so no event, write-failure or empty-session row is ever pruned on a real station regardless of age. Distinct from `R7-23`, which is about the size half being unmeasurable: this is the age half being unreachable, and the age half **is** enforceable | Three pieces, none of which needs a new decision because the values are already signed: a settings group carrying the two facts, a caller at session start or on an explicit operator action (design §8 forbids opportunistic mid-flight pruning), and an operator-visible statement that the size cap is advisory per `D-DAT-08`. Until the first of those lands, **no retention claim may be made about the station**, only about the class | Tab 2 |

### Exposure summary

| Impact | Count | IDs |
| --- | --- | --- |
| **Critical** | 3 | `R7-02`, `R7-03`, `R7-11` |
| High | 7 | `R7-04`, `R7-05`, `R7-08`, `R7-09`, `R7-14`, `R7-15`, `R7-23` |
| Medium | 8 | `R7-06`, `R7-10`, `R7-16`, `R7-17`, `R7-22`, `R7-24`, `R7-25`, plus `R7-12` at low impact |
| Retired by the first build | 2 | `R7-01` largely realised and absorbed, `R7-07` did not occur |

`R7-23` and `R7-24` were both raised by the first local build, and both are the same shape as the
three critical risks: **a way for the programme to look finished while something load-bearing is
absent.** `R7-23` is a signed decision whose status column reads closed while half of it cannot be
built on the shipped toolchain. `R7-24` is a local test run that reports a pass over a denominator
nobody checked. Neither was predicted; both were measured, which is the argument for provisioning
the host.

The three critical risks share a shape: **each is a way for the programme to look finished while
something load-bearing is absent**. `R7-02` is an invisible build misconfiguration, `R7-03` an
enforcement point that permits everything, `R7-11` a mock standing in for a real interface. The
mitigations are correspondingly uniform — make the absence visible, mechanically, and refuse to let
a status column hide it.

`R7-09` dropped from Critical to High for one reason only: CI removed the never-compiled half of it.
The half it did not remove is that nothing has run on the deployment host or on an aircraft, and
`R7-02` is the reason that still matters — the Aerora legs and `aerora-package.yml` each assert
`QGC_CUSTOM_DIR` is `aerora` before trusting a build, because without that assertion a green run
could be stock QGroundControl.

### 4.1 `D-UI-07`: the derived set is obtainable, and the hand-list is currently exact

`D-UI-07` was recorded as a choice between two costs — `QQmlMetaType`, which is private Qt API, and
a generated list, which is a build-system dependency. The first local build settles it: **the
generated list exists already**, so the private-API option can be dropped and the remaining cost is
smaller than "a build-system dependency" suggests.

`moc` writes the `QML.Element` class info that `qmltyperegistrar` itself reads into
`meta_types/qt6qgroundcontrol_metatypes.json` — 4.5 MB, 813 entries, carrying 80 Aerora classes of
which **13 declare `QML.Element`**. The Aerora QML module's own metatypes file is 4 bytes and its
`.qmltypes` is empty, because `AeroraControlsModule` registers no C++ type: the overlay's QML-visible
types register into the main target, which is why the derivation has to read that file and not the
module's.

The derived 13 are, with their registration form:

| Type | `QML.Element` | Form |
| --- | --- | --- |
| `AeroraVehicleUiContext` | `AeroraUi` | singleton |
| `AeroraSecurityStatus` | `AeroraSecurity` | singleton |
| `AeroraProvenance` | `AeroraProvenance` | singleton |
| `AeroraTelemetryState` | `auto` | singleton |
| `AeroraVehicleServices`, `AeroraVehicleIdentity`, `AeroraVehicleCapabilities`, `AeroraPayloadModel`, `AeroraPowerModel`, `AeroraMissionObserver`, `AeroraReportedValue`, `AeroraStateValue`, `AeroraFreshness` | `auto` | uncreatable |

**That is exactly `auditedTypes()`, one for one, with nothing missing and nothing extra.** So the
hand-maintained list is correct today. `R7-07` observed that its lists "were derived by reading
headers, never by running", and `R7-19` recorded that two types had been missing until
`HO-TAB1-03`; this is the first mechanical confirmation that the set is now complete, and it is a
result rather than an absence of errors.

Reproducible without a running application, from any configured build directory: read
`meta_types/qt6qgroundcontrol_metatypes.json`, take every `classes[]` entry whose `className`
starts with `Aerora`, and keep those with a `QML.Element` entry in `classInfos[]`.

What `D-UI-07` still has to decide is **where the comparison lives**, and the options differ in what
they cost rather than in whether they work: a checker under `tools/` would be a seventh file outside
`aerora/` naming an overlay identifier, so it needs an `overlayEdits` entry and CI wiring; one
inside `aerora/` avoids both but needs something to invoke it; and a C++ assertion inside
`AeroraUiSafetyTest` needs the JSON path as a compile definition. None of these is a `Contract_Value`
and none is blocked — the choice is Tab 7's, and it is now a choice between three known costs
instead of a question about feasibility.

### 4.2 Which `qmllint` harness is authoritative

`D-UI-08`'s numbers are only meaningful against a named harness, because the overlay has **three**
that disagree, and the disagreement is structural rather than a matter of settings. The Aerora UI
QML files live in three source directories (`Controls/`, `Indicators/`, `Screens/`) and are flattened
into one module directory by a resource alias, so a page reaches `AeroraSelfReportRow` with no
import. A harness that does not reproduce that flattening cannot resolve a sibling type, and every
unresolved type cascades into spurious findings on the properties read off it.

| Harness | What it sees | Verdict |
| --- | --- | --- |
| `AeroraControlsModule_qmllint` (Qt-generated target) | Source files plus `--resource` pointing at the real `.qrc`, so the flat module resolves exactly as at runtime | **Authoritative.** This is where 205 → 83 → 0 was measured |
| `tools/analyze.py --tool qmllint --qml-build` (`just lint-qml-build`) | Source paths with `-I <build>/qml` and no `--resource` | **Over-reports.** 61 `[import]` errors on Aerora sibling types, and its 140 `unqualified` are whole-tree over ~479 files, almost all upstream `src/` — it reported 140 both before and after `D-UI-08`, because none of its Aerora findings were the ones `D-UI-08` is about |
| `tools/analyze.py --tool qmllint` (the enforced pre-commit hook) | Source paths, no generated modules, `ImportFailure=disable` | **Passes either way**, before and after. Warnings do not fail it; only errors do. It is the CI gate and it is not the measurement |

Two consequences worth keeping. The **gate and the measurement are different tools**, so "CI is green
on QML" and "the module lints clean" are separate claims and neither implies the other. And a count
quoted without its harness is not reproducible: the `-b` default in `tools/analyze.py` is `build`,
not `build/Aerora-Windows-debug`, so the obvious invocation silently lints nothing and reports
success over 0 files — the same class of silent hole that `QML_ROOTS` was widened to close.

The 7 findings outside the four setup pages were **fixed rather than suppressed**, and they were real:
six were `colorGroupEnabled: enabled` in a nested `QGCPalette`, genuinely unqualified and now
`root.enabled`, which is the form `AeroraHealthPage.qml` already used at its own root. The seventh is
`mainWindow.showVehicleConfig()` in `AeroraOperationsHub.qml` — `mainWindow` is an id inside
`MainWindow.qml` reached through dynamic scope, the same class of name as `vehicleComponent`, so it
is suppressed on its own line rather than qualified. One further instance of the same
`colorGroupEnabled: enabled` pattern exists in `aerora/src/UI/Overrides/FlyViewCustomLayer.qml` and
is **deliberately untouched**: that file is not in the `AeroraControlsModule` file list, so no harness
here measures it, and changing code that cannot be re-measured buys nothing.

### 4.3 Three overlay defects that fail silently, and where they bite

Each cost a CI cycle on 2026-12-01 and each will recur, because none of them produces an error at
the point of the mistake.

**A `required` property on a module document breaks the foundation suite.**
`AeroraUiFoundationTest` creates **every** document in the Aerora resource directory to check it
loads. A `required property` makes the document un-instantiable without that property, so "loads
cleanly" becomes a creation failure. `AeroraLinkStatePanel` and `AeroraMissionProgressPanel` both
default theirs to `null` instead, and that is the reason rather than taste.

**Reading a parameter before `parametersReady()` emits a warning, not an empty answer.**
`ParameterManager::parameterExists()` resolves a `-1` component through `_actualComponentId()`,
which calls `qCWarning` with "Default component id not set" while the vehicle has not reported one.
The overlay's suites run in strict log mode, so that warning fails the test. Any future reader of
`src/FactSystem` from `aerora/` hits this on the first vehicle that attaches before its parameters
arrive — guard on `parametersReady()`, which is also the honest state.

**A new root-reachable `QML_ELEMENT` type must be added to `AeroraUiSafetyTest::auditedTypes()`.**
The suite walks from the root and fails on any QML-reachable Aerora type the hand-list does not
carry. `AeroraDualPowerConfiguration` is the **second** type to need manual addition after
`HO-TAB1-03` added two, which is the concrete argument for `D-UI-07` deriving the set rather than
maintaining it.

### 4.4 The build host has degraded, and a fresh binary directory is needed

Recorded because [§1.1](#11-what-a-real-build-host-established) presents this host as working, and
it no longer is. On 2026-12-01 the existing `build/Aerora-Windows-debug` produced, in order: a stale
`cmake_pch.cxx.obj` against a rebuilt `.pch`; `Permission denied` writing `CPackConfig.cmake.tmp`;
**ten deterministic MSVC `C1001` internal compiler errors** on upstream translation units nobody had
touched (`ADSBVehicleManager.cc`, four `AnalyzeView/GeoTag` parsers, `mocs_compilation.cpp`), which
survived deleting and regenerating the 4.8 GB precompiled header; and finally `configure_file`
failures across unrelated CPM packages reporting `No error` and `No such file or directory`. Disk
was not the cause — 54.5 GB free.

The pattern is filesystem-level write failure in that directory, not a code fault, and it appeared
around a second Kiro session building into the same directory — `R7-21` with a build directory
rather than a working tree. **A fresh binary directory is the repair, and it worked**: the same
source tree configures and builds clean in a new directory on the same host, so nothing was wrong
with the host or the code.

**The recipe, because three of its four parts fail silently.** Configuring by hand rather than
through the preset needs all four, and the first three produce a build that looks fine and tests
nothing:

| Setting | What its absence does |
| --- | --- |
| `-DQGC_CUSTOM_DIR=aerora` | **Silently builds upstream QGC with no overlay.** Configure logs `Custom build directory detected: aerora` when it is right; without it the cache reads `custom`, no Aerora source compiles, and `ctest -N -R '^Aerora'` reports `Total Tests: 0` rather than an error |
| `bash` on `PATH` (Git supplies one) | Configure prints `WARNING: bash not available so disabling testing` and registers **no CTest entries at all**, while `BUILD_TESTING` and `QGC_BUILD_TESTING` both still read `ON` in the cache |
| Qt's `bin` on `PATH` when running `ctest` | Every test exits `0xc0000135` — `STATUS_DLL_NOT_FOUND` — which reads as six failures rather than a missing search path |
| `-DQGC_ENABLE_GST_VIDEOSTREAMING=OFF` | Matches the host's SDK state; see the `LNK2019` note in §1.1 |

**Read the lint leg's exit code before reading its diff.** `pre-commit` exits **1** when a hook
reports a finding and **3** when it fails internally, and the overlay lint step surfaces both the
same way — as "Process completed with exit code N" with no hook named. An exit 3 was observed on
2026-12-01 and reproduced locally on the same commit as
`CalledProcessError: git fetch origin --tags`, which is `pre-commit` unable to fetch a hook
repository: infrastructure, not a finding, and nothing in the diff explains it. The local cache can
reach the same state and is cleared with `pre-commit clean`. A docs-only push re-runs Lint alone,
which is the cheapest way to distinguish a transient fetch failure from a real one.

With all four, this host runs **38 Aerora Unit and 6 Aerora Integration tests green locally**, which
is the loop that had been missing. The two numbers are not the whole suite: `R7-24`'s asymmetry
means `AeroraSceneAttachmentUITest`, `AeroraVehicleConfigUITest` and `AeroraFlyViewOverlayUITest`
are registered under `if(NOT WIN32)` and do not run here at all, so a Windows-local green says
nothing about the three tests that exercise the Fly view overlay.

An uncommitted change to `test/VideoManager/GStreamer/CMakeLists.txt` was found in the tree,
authored by that other session and belonging to nobody now. It adds the
`QGC_ENABLE_GST_VIDEOSTREAMING` guard that the §1.1 notes describe as the fix for the ten
`LNK2019`s, and it is almost certainly what let the 25 November build link. **It has since been
committed by its author** as `d93615afe`, with the reasoning that moc's `qt_metacall` references
slot definitions that do not exist when the backend is off, and that MSVC caps the reported count at
ten, which is why it read as a narrow D3D fault. The copy at `~/gstreamer-guard.patch` is therefore
redundant.

### 4.5 `R7-24` evidence: the harness abort is not offscreen-only, and not a size-hint overflow

`aerora/CMakeLists.txt` records that fixing this "means fixing the shared harness, which is a core
change on evidence this overlay cannot gather from a Windows-only leg." That evidence has now been
gathered from a Windows-only leg, and it contradicts two parts of the recorded hypothesis.

| Finding | Evidence |
| --- | --- |
| **The abort is at window exposure, not partway through the scene boot** | `QmlUITestBase.cc:155`, which is `QVERIFY(QTest::qWaitForWindowExposed(_window))`. The scene loads, `rootObjects()` is non-empty and the `QQuickWindow` casts successfully on the three lines before it |
| **It is not specific to the offscreen platform** | The recorded note says it "aborts partway through the scene boot on the Windows offscreen platform". It fails identically under the **native** `windows` platform: same `ASSERT: "value < maximalPlusOne"`, same `0xC0000409`. The exclusion is therefore narrower than the defect |
| **It is not an unbounded or zero window size**, despite the two `QPlatformWindow::propagateSizeHints()` warnings immediately prior | Instrumenting `startUI()` to log geometry before the wait reports `QRect(2,105 800x590)` — a sane window. The `qnumeric.h:523` float-to-int saturation is overflowing on something else |
| **It is not high-DPI scaling** | `QT_ENABLE_HIGHDPI_SCALING=0` does not clear it |
| **`qoffscreend.dll` is in the call chain** | An `lldb` backtrace at `qt_assert` shows the offscreen plugin between Qt Gui frames, under `QmlUITestBase::startUI` → `runWithMockLink` → `AeroraVehicleConfigUITest::_aeroraSetupPagesRenderInTheConfigureView` |

**It is a core defect, not an overlay one, and the blast radius is 25 tests.** Running
`ctest -R "Settings"` on Windows fails `NTRIPSettingsUITest` and `RemoteIDSettingsUITest` with the
same `0xc0000409`, and `VideoManagerInitTest` fails the same way. All three are upstream tests that
derive from `QmlUITestBase` and contain no Aerora code. `ctest -R UITest -N` reports **25**
registered, matching the "~25 `QmlUITestBase` tests" the exclusion note estimates. So the three
Aerora suites under `if(NOT WIN32)` are not a special case: every `QmlUITestBase` test is unusable
on Windows, which is why the note is right that this is a shared-harness fix.

**Why it stops there.** The Qt binaries on this host ship no PDBs, so every frame inside Qt resolves
only to the nearest export and the overflowing conversion cannot be named. Going further needs a Qt
build with debug symbols, which is a host change rather than a code change.

### 4.6 `ctest -L Unit` on Windows is not a baseline, and reads as 15 regressions

Recorded because the first person to run the full `Unit` label locally on Windows will conclude they
broke something. `ctest -L Unit` reports **15 failures of 368**, and there is no green state to
compare against: `.github/workflows/windows.yml:190` runs `include-labels: Portable`, and none of
the failing tests carries that label — `MAVLinkSigningKeyStoreTest` is `Unit MAVLink`,
`MavCommandAuthorizationTest` is `Unit Vehicle`, `QGCCompressionTest` and `PlatformTest` are
`Unit Utilities`. **These tests have never run on Windows in this project.**

The failures span Bluetooth, TLS, compression, archives, GPS, geotagging, platform and two CMake
self-tests, which is the spread of an unexercised configuration rather than of one cause. Two are
the `R7-24` harness abort above. One is not a failure at all:

| Test | What it actually is |
| --- | --- |
| `JsonResourceAuditTest` | **Passes, in 193 s, against a 60 s per-test `TIMEOUT`.** It parses every resource JSON once per translation file, which a Debug build on this host cannot finish in time. `--timeout` on the command line does not help, because the per-test property wins |

What this means in practice: `ctest -R '^Aerora'` is the signal on Windows and it is **45 of 45
green**. The `Unit` label is not, and a local Windows run of it needs a recorded baseline before any
of its failures can be attributed to a change.

**A reproduction caveat that cost a wrong conclusion.** Invoking the binary as
`QGroundControl.exe --unittest:<name>` by hand reproduces `0xC0000409` for tests that **pass** under
CTest, including `AeroraStorePathsTest`. The missing pieces are `--allow-multiple` and CTest's
environment block, `QT_QUICK_BACKEND=software` and the per-test `TMPDIR` among them. Copy the
`add_test` line out of `CTestTestfile.cmake` verbatim; a hand-rolled invocation produces a false
positive that looks exactly like this bug.

## 5. Risks the overlay already mitigates

Worth recording, because these are design decisions that bought down real risk and could be undone
by someone who does not know why they are there.

| Risk | Mitigation already in place |
| --- | --- |
| A QML write manufactures a state the vehicle never reported | `AeroraUiSafetyTest` asserts the writable property set is **empty** since U3. The one recorded deviation is gone, so the assertion is stricter than when it was written |
| The UI acquires an actuating path | The same test reads the meta-objects of all ten QML-reachable types and fails when the surface grows |
| A station-side threshold acquires safety meaning | `kDefinedThresholdCount == 0`, asserted by `AeroraPowerModelTest` |
| A payload actuator appears | `AeroraPayloadCommandSink` has no implementation; two `false` flags assert it |
| An energy projection is presented as reported data | `kRemainingEnergyEstimationImplemented = false` |
| A populated upstream file is forked by accident | `forbiddenPaths()` + `AeroraUiFoundationTest`; the `CustomMapItems.qml` mistake is **unrepresentable**, not merely discouraged |
| The URL interceptor affects a resource it should not | Explicit compile-time allow-list, then existence. Asserted over six URL shapes including `MainWindow.qml` and a core `:/res` icon |
| A test mock reaches a shipped binary | Test sources gated on `QGC_BUILD_TESTING`; `AeroraVehicleMock` additionally `#error`s without `QGC_UNITTEST_BUILD`. **Both guards must be defeated together** |
| A module is dropped and the vehicle silently gets an incomplete service set | `AERORA_VEHICLE_REQUIRED_MODULES` + the configure-time sentinel assertion with `FATAL_ERROR` |
| A static-registration object is discarded by the linker | Sources compile into the application target, not a static archive. Documented as required, not incidental |
| A firmware behaviour is assumed rather than evidenced | `AeroraFirmwarePlugin` derives from the base; four safe defaults are **not** overridden and `AeroraVehicleIntegrationTest` asserts each one |
| Mission resume replays station-side payload state | `kGcsPayloadStateReplayImplemented = false` |

This list is the overlay's strongest property. Each entry converts a prohibition from a claim into an
assertion, and that is why [06 §7](06-requirements-to-test-traceability.md#a-note-on-the-static-class)
can verify 18 requirements on a host with no compiler.

## 6. Honesty risks

A distinct category: ways the programme could misrepresent its own state without anyone intending to.

| # | Risk | Guard |
| --- | --- | --- |
| 1 | `IMPLEMENTED-UNCOMPILED` gets reported as "implemented" in a summary, a slide or a conversation | The status is defined in [00-README](00-README.md#status-vocabulary) and used uniformly. `VERIFIED` appears nowhere |
| 2 | `DESIGNED` radio interfaces get described as "supported" | `P7-RAD-003` and `P7-RAD-004` exist specifically for this. **No radio hardware has been attached** |
| 3 | A `CONTRACT-ONLY` interface gets counted as a delivered subsystem | [04 §5](04-subsystem-and-interface-completion-matrix.md#5-interface-completion) separates the three interface categories and counts them |
| 4 | "The station authorizes commands" is said while the policy permits everything | `isAuthorizationEnforced()` returns `false`, and `SCR-SHL-03` displays it |
| 5 | "The station authorizes vehicle reconfiguration" is said while `PARAM_SET` is unowned | `R7-15`; Tab 9 assigned |
| 6 | Regulatory or standards conformance gets claimed | `P7-NOINV-001` includes regulatory compliance claims. Veronte's "partial STANAG 4586" is the cautionary precedent |
| 7 | A benchmark feature gets attributed to a product whose identity was not verified | [02 §2](02-gcs-reference-benchmark.md#2-identity-corrections) reports all three corrections rather than substituting plausible products |
| 8 | A screen count is quoted as a completion measure | 45 screens, of which 2 have a service behind them and 19 are decision-blocked. The breakdown accompanies the number everywhere it appears |
| 9 | Test *execution* gets reported as *validation* | The suites now run: 34 `Unit` and 9 `Integration` entries green on the Aerora Linux and Windows legs. Every one is a Debug build against `MockLink`, so what is established is that the code behaves against a simulated vehicle — not on hardware, and not in flight |
| 10 | "Production ready" gets said | Prohibited until actual build, tests and hardware validation support it. Phase D ends with an explicit statement that it is **not** claimed |

## 7. Decision escalation

Two of the three below have resolved since they were written, and their rows are kept rather than
deleted so this section reads as a history. **One live escalation replaces them**, and it is now the
single thing standing between the overlay and an enforcing command gate: see
[§7.2](#2-q-029--the-operator-role-set-resolved--superseded-by-the-credential-seam).

### 1. `D-006` — the build host

| Field | Detail |
| --- | --- |
| Owner | **User** |
| Cost of delay | **No longer compounding, and still real.** This row's own recommendation — "if a local host is not viable, a CI-only build is better than none" — was taken, and the Aerora legs now compile and test every push. What still accumulates is code that has never run on the deployment host, never on hardware and never in flight |
| What resolving it buys | What CI cannot: a running application on the target, QML tooling locally, and the hardware validation every flight claim rests on. `R7-01` has already resolved into fact through CI; `R7-07` resolved the same way |
| Minimum needed | CMake ≥ 3.25, Ninja, MSVC, Qt 6.11.1, sufficient disk, and administrator elevation — the last two are separate gates, and cache cleanup was already established as insufficient (`R4-003`) |
| Recommendation | The CI fallback is in place, so this is no longer the critical path for *correctness*. It is still the critical path for anything demonstrable: a reviewable installer is produced by `aerora-package.yml` on dispatch, and a Codespace can build and display the overlay through `.devcontainer/desktop`, but neither is the deployment host |

### 2. `Q-029` — the operator role set (resolved) → superseded by the credential seam

`Q-029` is **settled and signed**: four roles with their command classes, in
`closures/DG-ROL.role-set.json`, and `ADR-014` Option C signed alongside it. The decision that was
escalated here is closed, and the chain it blocked is unblocked as far as *decisions* go.

**What replaced it is narrower and is the live escalation.**
`AeroraCommandAuthorizer::isFullyConfigured()` requires three installables, and two of them are now
specified by signed records — the role resolver reads the signed table, the policy is `ADR-014`
Option C. The third cannot be built from anything in this repository:

| Field | Detail |
| --- | --- |
| The gap | Nothing can produce an **authenticated operator identity**. `AeroraCachedCredentialIdentityProvider` reports an operator only once something calls `setCredential()`, and the cloud login that would do so does not exist — its own header records that. [15 §10](15-operator-identity-and-the-single-role-deployment.md) names the authority as the Aeroradynamics cloud user database; no endpoint, credential format or client exists for it |
| Why it cannot be worked around | `IF-SEC-009` delivers **credential and role data together** from the cloud, inbound and non-blocking, and `IF-SEC-010` records that the station never calls out. So a local provisioning file would be inventing a second provisioning path the architecture does not have. A stand-in always-authenticated provider is the `R7-11` mock failure in its purest form: it would make the station report enforcement while a hardcoded identity passed every command |
| Consequence while it is open | `isAuthorizationEnforced()` is `false`, `authorizeMavCommand()` returns `true` for every command, and `R7-03` stands at **Critical**. The audit trail records the commands; nothing refuses one |
| Owner | **Product** for what issues a credential, **security architecture** for where it is stored given no protected store exists (`D-DAT-05`, `F3.1-01`) |
| Minimum needed | How a credential reaches the station, in a form that does not require the station to call out at flight time. [15 §9](15-operator-identity-and-the-single-role-deployment.md) carries the four narrower questions this splits into |
| Recommendation | Highest ratio of any open item, same as the row it replaces. Two of three installables are specified; this is the one that keeps the enforcement point from evaluating anything |

### 3. `P7-DAT-002` — the persistence design

| Field | Detail |
| --- | --- |
| Owner | **Tab 1** |
| Status | **RESOLVED AND BUILT.** No longer an escalation. The row is kept because this register reads as a history |
| What landed | `AeroraLocalStore` and its schema, `AeroraStorePaths`, `AeroraSqliteAuditSink` with the `AeroraAuditWriter` async front, `AeroraStoreExport`, `AeroraStoreRetention`, the `Events`/`EventValues` writer and the `Vehicles` writer — all compiled and CI-tested on Linux and Windows, and the audit path installed by default at plugin startup |
| What it did not resolve | **Both of the decisions this row named have since been signed, and neither is implemented**, which is a different and smaller gap than the one recorded here until this reconciliation. `D-DAT-05` is settled in `closures/DG-STO.tamper-evidence.json` and `isTamperEvident()` is still unimplemented, because a signed anchor is permission to build one. `D-DAT-01` is settled in `closures/DG-STO.retention.json` and `AeroraStoreRetention` still takes an explicit cutoff and is called from nothing, so no cap is applied at runtime |

### Decisions deliberately not escalated

| Decision | Why not |
| --- | --- |
| `D-005` git origin | Blocks pushes only. Work accumulates locally without loss, and the checkpoint branch is intact |
| `D-004` radio transport | No radio attached. Escalating a hardware decision before hardware exists adds nothing |
| Supervisory absorption | Cosmetic. Ownership is resolved, which is what actually mattered |
| `Q-040` visual distinguishability | Needs screens to look at first |
| `D-UI-02` contrast target | Needs a design system to apply it to first |
