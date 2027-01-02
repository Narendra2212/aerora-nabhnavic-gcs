# Operator readiness review

This is a working checklist for the application team and operator reviewers.
It does not authorize aircraft operations.

## Display review

- Verify that the Operations Hub opens and accurately reports available services.
- Review vehicle identity and service diagnostics with no vehicle connected and
  with representative simulated data.
- Check that mission progress distinguishes the station's plan from the
  vehicle's reported plan and identifies disagreement.
- Confirm that unavailable, unknown and stale values remain distinguishable.
- Check readability at supported display sizes and record any clipped text.

Use the [Phase 7 screen inventory](https://github.com/Narendra2212/aerora-nabhnavic-gcs/blob/aerora/phase7-product-completion/.kiro/specs/05-product-completion/03-gui-information-architecture-and-screens.md)
for the full list and the evidence status of each screen. A screen drawn in a
test window still needs workflow and operator review.

## Local records

- In a disposable test environment, create a session and confirm the expected
  records remain after an application restart.
- Export a database copy to a new destination and verify the copy can be read.
- Verify that an existing export is not overwritten.
- Check retention at the exact age cutoff and after a repeated prune.
- Record failures and recovery limitations with the application version and
  platform used.

## Handover record

For each review, record the candidate commit, platform, reviewer, date, observed
result and evidence location. Mark untested items pending. The responsible
operations team must approve the final manual and training materials.
