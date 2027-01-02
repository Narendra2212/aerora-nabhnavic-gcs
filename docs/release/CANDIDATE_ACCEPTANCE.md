# Candidate qualification and acceptance record

This is a working record for the responsible reviewers. All decisions remain pending until the named reviewers provide evidence and sign off. This record does not authorize aircraft operations.

## Candidate identity

| Field | Value |
| --- | --- |
| Software candidate commit | [`70d648b3db1c634a902bdfd928c3a9d63e2aa757`](https://github.com/Narendra2212/aerora-nabhnavic-gcs/commit/70d648b3db1c634a902bdfd928c3a9d63e2aa757) |
| Aircraft configuration and firmware | Unselected |
| Supported ground platforms | Unassigned |
| Intended scope and limitations | Pending |
| Release owner | Unassigned |
| Evidence location | Pending |

The software snapshot was selected for evaluation. Its aircraft configuration, firmware, supported platforms and release version still require owner confirmation. Selection does not establish qualification or approval.

## Evidence review

| Review | Owner function | Status | Evidence needed |
| --- | --- | --- | --- |
| Build and installation | Release engineering | Pending | Candidate-specific build, installation and upgrade results |
| Application and data | Application engineering | Pending | Requirement-linked test results, persistence and recovery records |
| Interface evidence | Aircraft integration | Pending | Versioned interface records and reviewed assumptions |
| Verification | Quality assurance | Pending | Reviewed results for the selected configuration and recorded limitations |
| Operator usability | Human factors and operations | Pending | Screen and workflow review findings, accessibility and unresolved issues |
| Independent safety acceptance | Independent safety review | Pending | Signed assessment, accepted limitations and outstanding findings |
| Operational handover | Operations | Pending | Approved manuals, training and support ownership |

The [work packages](WORK_PACKAGES.md) define the broader exit evidence. The [operator checklist](OPERATOR_READINESS.md) provides the display and local-record review items. Prior PR checks are historical evidence and must be tied to the selected candidate before reuse.

## Review decision

Complete one record per review.

| Field | Value |
| --- | --- |
| Review and scope | Pending |
| Candidate commit and configuration | Pending |
| Reviewer and role | Unassigned |
| Date | Pending |
| Evidence links | Pending |
| Findings and limitations | Pending |
| Decision | Pending |
| Follow-up owner and due date | Pending |

## Release decision

The release owner records the final decision only after the required reviews are complete. Record the exact candidate, decision authority, date, accepted limitations and links to the signed records. Keep the gates in [evidence.json](evidence.json) pending until the required evidence has been reviewed.
