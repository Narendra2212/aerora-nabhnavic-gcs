# Owner aircraft/GCS alignment proposal

**Status: PROPOSED — requires owner and domain approvals. Not a gate closure or signed interface contract.**
**Historical-record policy:** signed records, generated evidence and historical baselines remain unchanged. Where an older artifact says 480 V, this proposal treats it as superseded by the owner's correction; it must not be silently rewritten if it is signed or historical.

## Owner corrections and authoritative target

- Ground tether supply is **800 V DC**. The onboard DC-DC stage produces approximately **48–50 V** for the aircraft power domain. The GCS must not represent 480 V as current truth.
- The tether is a **power-only cable**. It carries no telemetry, command, network, or other communication.
- Aircraft telemetry and GCS commands use LoRa with an SX1262 at **865–867 MHz**. The pilot's RC link is a separate, direct pilot-to-aircraft path. There is no Wi-Fi on the flight controller.
- Battery pack: **14S4P, 20 Ah**.
- Values not received from a trusted, identified producer remain unavailable. The GCS must not infer physical attachment, active source, tether voltage/current, transition, battery state, temperatures, faults, or land-now state from configuration, radio loss, or another correlated signal.

## Correction note for stale 480 V artifacts

This note supersedes any current, unsigned description that labels the ground supply 480 V. It does not alter signed/historical baselines, archived evidence, generated evidence records, or prior approvals. New/current design references should say: “800 V DC ground supply → power-only tether → onboard DC-DC converter → approximately 48–50 V aircraft domain.” Add a dated cross-reference to this note wherever an immutable historical record must remain visible.

## Link classes and control authority

- Remove `tether` from `linkProfiles`: the tether is not a communication link and must never be modelled as one.
- Rename `lora-wifi` to `lora`; do not model Wi-Fi as an aircraft link.
- The direct RC link remains separate from GCS command routing and must not be represented as a GCS-controlled transport.
- The LoRa ground module connects to the GCS over USB serial and carries MAVLink. USB VID/PID, baud rate, framing and reconnect behaviour must come from the actual module/interface evidence; do not infer them from the SX1262 silicon.
- Proposed low-rate policy: a single combined status payload approximately once per second; command/ack traffic has priority over routine status; no automatic full parameter download over LoRa. Settings, full parameter work and log transfer use USB. Show link quality and age of last received data separately. Do not invent throughput, RSSI thresholds or command deadlines without approved measurements.
- Loss of a valid tether-status report must raise the exact operator alarm **“ON BATTERY, LAND NOW”** only when the aircraft's defined tether-loss signal/contract supports that condition. Link loss alone must not be silently equated to confirmed source transition. Until the firmware report contract is signed and implemented, show a distinct stale/unconfirmed status and do not imply the alarm is already flight-validated.

## Aircraft-reported power and safety display

Display the following only when received from an identified aircraft producer, with units, source and receive timestamp/freshness: active source; tether voltage and current; battery voltage, current and charge; temperatures; faults; and land-now. Missing fields are unavailable, not zero. Stale values remain visibly stale and must not be presented as current. The current flight-controller evidence does not establish that these tether measurements are presently emitted; firmware telemetry work and its interface contract are prerequisites to showing live values.

## Ground tether-box interface proposal — display only

Propose a separate USB or Ethernet status interface from the ground tether box with fields for 800 V state, voltage, current, insulation fault, cable length and emergency-stop state. This is an unapproved interface proposal until the box protocol, producer, authentication/integrity, units, freshness, fault semantics and hardware evidence are supplied. Render it as ground-box data, never aircraft telemetry. The GCS is display-only for this interface: it must not switch 800 V on, must not automatically energize the supply, and must never be the only means to de-energize it. Emergency stop and high-voltage protection must operate locally and independently of the GCS, OS, USB/Ethernet, radio and application process.

## Signing-key custody

Use macOS Keychain on macOS and Linux Secret Service/libsecret on Linux for signing-key material. No plaintext QSettings, file, environment-variable or other plaintext fallback is permitted. If the native secure store is unavailable, fail closed for key creation/use and explain how to restore secure-store availability; do not silently downgrade. Preserve existing signing semantics and define migration/backup behaviour before enabling the new backend. This requires platform-specific implementation and tests.

## Gate and signature checklist

This proposal does not claim that any existing gate has been satisfied or closed. Follow the repository's gate-register schema, evidence requirements, guard checks, and closure-record workflow; do not change a closed gate's accepted record or set it to accepted merely to make implementation proceed.

Required approvals before the corresponding contract is treated as authoritative:

1. **Product / programme owner** — confirms the 800 V correction, 48–50 V aircraft domain, 14S4P 20 Ah battery, link taxonomy, and exact operator wording.
2. **Flight-controller / firmware owner** — signs the aircraft telemetry producer contract for active source, tether voltage/current, battery values, temperatures, faults, land-now and stale/lost behaviour; confirms SX1262 LoRa MAVLink profile and command/ack priority; confirms the actual telemetry rate and supported message fields.
3. **Electrical / ground tether-box safety owner** — signs the USB/Ethernet box protocol and field semantics, plus the independent emergency-stop and de-energization safety boundary. No GCS control of HV energization is proposed.
4. **Security owner** — signs key custody, secure-store-unavailable behaviour, and migration policy for macOS Keychain and Linux Secret Service; confirms no plaintext fallback.
5. **GCS integration / verification owner** — signs the implementation mapping, stale-data and link-quality UX, USB workflow, and automated/integration test evidence.
6. **Gate signing owners already named by the repository's applicable Gate_Dossier / `signingOwners`** — must sign the appropriate new or reopened gate parts. The exact gate IDs and closure-record paths must be resolved by the gate owner before changing the register.

## Acceptance checks proposed

- Search current, non-historical source/docs for erroneous 480 V assertions; preserve signed/historical copies and link them to this correction.
- Validate gate register and schema; run the repository's gate guard/analyzer and relevant tests.
- Verify the LoRa profile never routes RC control through the GCS, never treats the power tether as a link, prioritizes commands/acks, and never starts a full parameter download automatically.
- Verify absent and stale values remain unavailable/stale, with no fabricated zeros or inferred source transitions.
- Verify the exact alarm text and its triggering contract with firmware-in-the-loop evidence.
- Verify ground-box status is display-only and high-voltage shutdown remains available independently of the GCS.
- Verify native secure-store tests on macOS and Linux; test secure-store failure and confirm there is no plaintext fallback.
- Do not merge until the required approvals, gate evidence and release checks are complete.
