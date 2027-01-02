# Aerora readiness work packages

This tracker follows the [Phase 7 specifications](https://github.com/Narendra2212/aerora-nabhnavic-gcs/blob/bbd20abaf28ada1be70db3282f74b800c26d56a9/.kiro/specs/05-product-completion/00-README.md).
Use the existing requirement IDs and decision register for feature-level details.
The owners below are functions awaiting named assignments.
Use the [candidate acceptance record](CANDIDATE_ACCEPTANCE.md) to collect review evidence and decisions.

## 1. Establish the baseline

**Owner** Release engineering

- [x] Record the initial commit and historical CI results in [BASELINE.md](BASELINE.md).
- [x] Add a release evidence manifest and structural checks.
- [ ] Reproduce and resolve or formally disposition the Linux test timeout.
- [ ] Capture a fresh passing build and test run for the candidate commit.
- [ ] Record exact toolchain and dependency versions for each supported platform.

Exit evidence - candidate build records and required test results.

## 2. Define the first supported configuration

**Owner** Product and aircraft integration

- [ ] Name the aircraft configuration, firmware version and supported ground platforms.
- [ ] Agree on intended operations, limitations and applicable review obligations.
- [ ] Classify Phase 7 requirements as mandatory, deferred or outside scope.
- [ ] Assign a named owner and acceptance method to each mandatory requirement.

Exit evidence - approved configuration and requirement scope.

## 3. Resolve interface assumptions

**Owner** Aircraft integration

- [ ] Review the [hardware evidence matrix](https://github.com/Narendra2212/aerora-nabhnavic-gcs/blob/bbd20abaf28ada1be70db3282f74b800c26d56a9/.kiro/specs/01-aerora-architecture/hardware-firmware-evidence-matrix.md).
- [ ] Obtain versioned interface definitions and confirm field meanings with firmware owners.
- [ ] Record evidence for timing, availability and supported capabilities.
- [ ] Track unresolved assumptions with owners and review dates.

Exit evidence - reviewed interface records for the selected configuration.

## 4. Qualify the application

**Owner** Application engineering

- [ ] Verify the Aerora overlay is present in each candidate build.
- [ ] Qualify vehicle lifecycle and product-profile behavior using simulation.
- [ ] Verify telemetry presentation for current, stale, unknown and unavailable values.
- [ ] Verify mission reporting and plan-file consistency, including interrupted synchronization.
- [ ] Verify local data retention, export, restart and recovery using disposable test data.

Exit evidence - requirement-linked automated results and documented limitations.

## 5. Complete essential screens

**Owner** UI engineering and human factors

- [ ] Prioritize mandatory workflows using the [screen inventory](https://github.com/Narendra2212/aerora-nabhnavic-gcs/blob/bbd20abaf28ada1be70db3282f74b800c26d56a9/.kiro/specs/05-product-completion/03-gui-information-architecture-and-screens.md).
- [ ] Implement missing views only where the underlying data contract is defined.
- [ ] Test empty, disconnected, stale and error states on supported displays.
- [ ] Record operator usability findings and resolve release blockers.

Exit evidence - workflow-level UI test results and usability review.

## 6. Qualify verification

**Owner** Quality assurance

- [ ] Link mandatory requirements to unit, integration, UI or external evidence.
- [ ] Record test environment, version, result and limitations.
- [ ] Run repeatable simulation scenarios and retain results.
- [ ] Arrange representative hardware qualification by authorized integration personnel.
- [ ] Track discrepancies through review and retest.

Exit evidence - reviewed verification report for the exact candidate and configuration.

## 7. Obtain independent operational acceptance

**Owner** Independent safety review and operations

- [ ] Commission the applicable system safety assessment.
- [ ] Record accepted limitations and outstanding findings.
- [ ] Arrange any necessary authorized validation through qualified personnel.
- [ ] Obtain explicit acceptance for the intended operating scope.

Exit evidence - signed acceptance from the responsible parties. Automated checks
cannot provide flight authorization.

## 8. Prepare production distribution

**Owner** Release engineering and operations

- [ ] Qualify Release builds and clean-machine installation.
- [ ] Verify upgrade and recovery using representative disposable data.
- [ ] Arrange separate specialist reviews required for release.
- [ ] Publish operator documentation, training materials and limitations.
- [ ] Establish support ownership, incident handling and release withdrawal criteria.
- [ ] Record final release decisions against the exact candidate in [evidence.json](evidence.json).

Exit evidence - approved release package, operational handover and retained test records.

## PR #14 merge record

- [PR #14](https://github.com/Narendra2212/aerora-nabhnavic-gcs/pull/14) merged into `aerora/phase7-product-completion` as `d01ea38894cd633668e86b56419f1e8f8068c2c3`.
- The PR head `445fc0ea03de9e03365a12d2f1633aae8de497d9` passed [pre-commit](https://github.com/Narendra2212/aerora-nabhnavic-gcs/actions/runs/53277594197), [Aerora Linux](https://github.com/Narendra2212/aerora-nabhnavic-gcs/actions/runs/53277594236) and [Aerora Windows](https://github.com/Narendra2212/aerora-nabhnavic-gcs/actions/runs/53277594184). These results apply to the PR head.
- A release candidate and configuration remain unassigned. Candidate-specific verification, operator acceptance and independent safety acceptance remain pending.
