"""Check the structure of Aerora release evidence records."""

import argparse
import json
import re
import sys
from pathlib import Path

REQUIRED_GATES = (
    "build",
    "functionality",
    "verification",
    "integration",
    "usability",
    "safety",
    "release",
    "operations",
)


def check_manifest(manifest: object, root: Path, require_accepted: bool = False) -> list[str]:
    """Return record errors. Acceptance remains a human decision."""
    if not isinstance(manifest, dict):
        return ["Manifest must be an object."]
    errors = []
    if manifest.get("schema_version") != 1:
        errors.append("Unsupported schema_version.")
    for field in ("baseline_commit", "candidate", "configuration"):
        if not isinstance(manifest.get(field), str) or not manifest[field].strip():
            errors.append(f"{field} must be a nonempty string.")
    baseline = manifest.get("baseline_commit")
    if isinstance(baseline, str) and not re.fullmatch(r"[0-9a-f]{40}", baseline):
        errors.append("baseline_commit must be a full Git commit SHA.")
    if require_accepted and (
        manifest.get("candidate") == "Unassigned" or manifest.get("configuration") == "Unselected"
    ):
        errors.append("A candidate and supported configuration must be assigned.")
    gates = manifest.get("gates")
    if not isinstance(gates, dict):
        return [*errors, "gates must be an object."]
    for name in REQUIRED_GATES:
        gate = gates.get(name)
        if not isinstance(gate, dict):
            errors.append(f"{name}: missing gate record.")
            continue
        status = gate.get("status")
        if status not in ("pending", "accepted"):
            errors.append(f"{name}: status must be pending or accepted.")
            continue
        if not isinstance(gate.get("owner"), str) or not gate["owner"].strip():
            errors.append(f"{name}: owner must identify a responsible function.")
        if status == "pending":
            if require_accepted:
                errors.append(f"{name}: acceptance is pending.")
            continue
        if gate.get("candidate") != manifest.get("candidate") or gate.get(
            "configuration"
        ) != manifest.get("configuration"):
            errors.append(f"{name}: acceptance must match the candidate and configuration.")
        if (
            manifest.get("candidate") == "Unassigned"
            or manifest.get("configuration") == "Unselected"
        ):
            errors.append(f"{name}: acceptance requires an assigned candidate and configuration.")
        if not isinstance(gate.get("reviewer"), str) or not gate["reviewer"].strip():
            errors.append(f"{name}: accepted gate requires a reviewer.")
        evidence = gate.get("evidence")
        if not isinstance(evidence, str) or not evidence.strip():
            errors.append(f"{name}: accepted gate requires an evidence file.")
            continue
        path = (root / evidence).resolve()
        if (
            Path(evidence).is_absolute()
            or not path.is_relative_to(root.resolve())
            or not path.is_file()
        ):
            errors.append(f"{name}: evidence must be an existing file inside the repository.")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--require-accepted", action="store_true", help="fail if any gate is pending"
    )
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    try:
        manifest = json.loads((root / "docs/release/evidence.json").read_text(encoding="utf-8"))
    except (OSError, ValueError) as exc:
        print(f"Cannot read release manifest: {exc}", file=sys.stderr)
        return 1
    errors = check_manifest(manifest, root, args.require_accepted)
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    for name in REQUIRED_GATES:
        print(f"{name}: {manifest['gates'][name]['status']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
