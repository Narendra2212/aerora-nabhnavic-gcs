"""Tests for release evidence record validation."""

import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from check_release_evidence import REQUIRED_GATES, check_manifest


class ReleaseEvidenceTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.manifest = {
            "schema_version": 1,
            "baseline_commit": "a" * 40,
            "candidate": "candidate",
            "configuration": "configuration",
            "gates": {name: {"status": "pending", "owner": name} for name in REQUIRED_GATES},
        }

    def test_pending_is_valid_but_not_accepted(self):
        self.assertEqual(check_manifest(self.manifest, self.root), [])
        self.assertEqual(len(check_manifest(self.manifest, self.root, True)), len(REQUIRED_GATES))

    def test_accepted_requires_evidence_and_reviewer(self):
        self.manifest["gates"]["build"]["status"] = "accepted"
        errors = check_manifest(self.manifest, self.root)
        self.assertTrue(any("reviewer" in error for error in errors))
        self.assertTrue(any("evidence" in error for error in errors))

    def test_accepted_requires_existing_relative_file(self):
        evidence = self.root / "build.txt"
        evidence.write_text("review record", encoding="utf-8")
        gate = self.manifest["gates"]["build"]
        gate.update(
            status="accepted",
            reviewer="Reviewer",
            evidence="build.txt",
            candidate="candidate",
            configuration="configuration",
        )
        self.assertEqual(check_manifest(self.manifest, self.root), [])
        for path in ("missing.txt", "../outside.txt", str(evidence)):
            gate["evidence"] = path
            self.assertTrue(
                any("existing file" in error for error in check_manifest(self.manifest, self.root))
            )

    def test_missing_gate_and_unassigned_candidate(self):
        del self.manifest["gates"]["safety"]
        self.manifest["candidate"] = "Unassigned"
        errors = check_manifest(self.manifest, self.root, True)
        self.assertTrue(any("safety: missing" in error for error in errors))
        self.assertTrue(any("candidate" in error for error in errors))

    def test_acceptance_does_not_carry_over_to_another_candidate(self):
        gate = self.manifest["gates"]["build"]
        gate.update(
            status="accepted",
            reviewer="Reviewer",
            evidence="build.txt",
            candidate="previous",
            configuration="configuration",
        )
        (self.root / "build.txt").write_text("review record", encoding="utf-8")
        self.assertTrue(
            any("must match" in error for error in check_manifest(self.manifest, self.root))
        )

    def test_repository_manifest(self):
        root = Path(__file__).resolve().parents[2]
        manifest = json.loads((root / "docs/release/evidence.json").read_text(encoding="utf-8"))
        self.assertEqual(check_manifest(manifest, root), [])


if __name__ == "__main__":
    unittest.main()
