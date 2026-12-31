# Aerora release baseline

## Snapshot

The initial assessment used commit `bbd20abaf28ada1be70db3282f74b800c26d56a9`
on `aerora/phase7-product-completion`. The working branch is
`readiness/production-baseline`. No production candidate or aircraft configuration
has been approved by this record.

The project extends QGroundControl through `aerora/`. Build configuration versions
are maintained in [build-config.json](../../.github/build-config.json). Record the
actual compiler and dependency versions for each candidate build.

## Observed CI evidence

| Workflow | Result at the baseline |
| --- | --- |
| [Aerora Lint](https://github.com/Narendra2212/aerora-nabhnavic-gcs/actions/runs/51968867790) | Passed |
| [Aerora Windows](https://github.com/Narendra2212/aerora-nabhnavic-gcs/actions/runs/51968867855) | Passed |
| [Aerora Linux](https://github.com/Narendra2212/aerora-nabhnavic-gcs/actions/runs/51968867831) | Failed, one unit-test timeout; integration suite passed |

These are historical results for the baseline commit. They do not qualify this
branch or a release build. The timeout remains unresolved.

## Evidence sources

- [Product completion plan](https://github.com/Narendra2212/aerora-nabhnavic-gcs/blob/bbd20abaf28ada1be70db3282f74b800c26d56a9/.kiro/specs/05-product-completion/00-README.md)
- [Screen inventory](https://github.com/Narendra2212/aerora-nabhnavic-gcs/blob/bbd20abaf28ada1be70db3282f74b800c26d56a9/.kiro/specs/05-product-completion/03-gui-information-architecture-and-screens.md)
- [Requirement traceability](https://github.com/Narendra2212/aerora-nabhnavic-gcs/blob/bbd20abaf28ada1be70db3282f74b800c26d56a9/.kiro/specs/05-product-completion/06-requirements-to-test-traceability.md)
- [Hardware evidence matrix](https://github.com/Narendra2212/aerora-nabhnavic-gcs/blob/bbd20abaf28ada1be70db3282f74b800c26d56a9/.kiro/specs/01-aerora-architecture/hardware-firmware-evidence-matrix.md)

The source inventory and historical reports contain statements from different
development stages. Use current execution records and configuration-specific
evidence when making release decisions.

## Release tracking

The [evidence manifest](evidence.json) records responsible functions and acceptance
state. Replace the unassigned candidate and unselected configuration with exact
identifiers before requesting acceptance. An accepted record needs a reviewer,
the matching candidate and configuration identifiers, and a repository-relative
evidence file. Store sensitive evidence in the approved
external records system and use a non-sensitive reference document here.

Run `python tools/check_release_evidence.py` to check record structure.
Run `python tools/check_release_evidence.py --require-accepted` for the
release review. This checks records only and cannot authorize flight.

## Next decisions

1. Assign named owners and select the first supported configuration.
2. Reproduce and resolve or formally disposition the Linux timeout.
3. Link mandatory requirements to current test and integration evidence.
4. Obtain independent acceptance for the intended operating scope.
