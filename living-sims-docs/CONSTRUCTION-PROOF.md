# Direct construction proof — Windows native

## Result and scope

The bounded non-AI proof passed on Windows 11 on 2026-12-02. Structured local
commands loaded the occupied Goth home, quoted and bought one chair, changed one
floor tile, saved through the normal complete application save flow, exited, and
reloaded the exact exported saved state in a separate native process. No mouse or
keyboard events selected the lot, performed construction, or saved it.

This extends the preserved playable baseline; it does not replace its tag. It is
an opt-in diagnostic, not an AI implementation or a production external API.

## Engine boundary

- `app/diagnostics/ConstructionCommands` owns strict version-1 requests, session
  generation, revision, validation, bounded in-memory replay results and exported
  state. It runs only on the existing application/engine thread in an explicitly
  enabled, paused occupied-house diagnostic session without modal UI or a held
  object. No second simulation, network listener or arbitrary-code operation exists.
- `UIObjectHolder::PlaceCatalogChair` resolves the real catalog price, validates a
  single-part ordinary seating object with the existing preview/placement checks,
  then uses the existing purchase path, including funds and purchase accounting.
  Direction and ground-floor level are explicit; diagnostic placement does not
  silently auto-rotate. Ordinary pointer placement retains its current world level
  and existing auto-rotation behavior.
- One floor tile uses the existing architecture simulation, affordability and
  `LotSession::RunArchitecture` path. Successful mutations verify position/pattern
  and funds before advancing the revision.
- `App` supplies narrow diagnostic entry/readiness/save methods. The save uses the
  existing house **and** neighbourhood publication flow, not direct save-file edits.
- `ConstructionJob` is a native desktop opt-in `--construction-job JSON` driver.
  It loads one occupied house through the normal lifecycle, freezes simulation,
  feeds empty application input and executes at most one command per frame.
  Normal launches leave this path disabled. Save occurs only for an explicit
  command. Unexpected results stop the job; closing early returns failure.
- The integer-only diagnostic JSON reader reuses the existing UTF-8 writer and
  introduces no dependency. Input is limited to 64 KiB, depth 16, 8,192 nodes and
  64 object members. Duplicate keys, malformed UTF-8, numeric overflow, floats,
  unknown operations/fields and invalid types are rejected.

Supported operations are `query`, `quote_chair`, `place_chair`, `quote_floor`,
`set_floor`, and `save`. Each request includes `schema_version:1`, ASCII
`request_id` (1–64 characters), `session_generation` and `expected_revision`.
Chair/floor operations add integer `x`, `y`, `level:1` and `guid`/`pattern`;
chairs add cardinal `direction` (1, 4, 16 or 64). Prices always come from the engine.

The one-shot job contains `schema_version`, ASCII `job_id`, `house` (1–80), and
1–32 envelopes `{request,expected_ok,expected_error?}`. `$session` is an explicit
job handshake placeholder for the current generation; revisions remain supplied
by the caller. A service accepts at most 64 request IDs per session. Identical
replay returns the recorded result with `duplicate:true`; a reused ID with changed
content is rejected. A new process creates a new generation and replay ledger.
An existing result file prevents job reuse. There is no crash-retry guarantee.

Results are atomically written inside the supplied cache as
`construction-<job_id>.json`, with command results, final exported query, elapsed
milliseconds and outcome. Job timeout is five minutes. Do not combine `--frames`
with a job. A missing/failed result is not proof of rollback or safe retry.
An exception during application or uncertain save/postcondition stops further
new operations in that session. Existing multi-file save semantics are retained;
this does not promise whole-house transactions or automatic recovery.

## Verified behavior

| Check | Observed result |
| --- | --- |
| Mutation job | 21 expected request outcomes; pass in 989 ms, including loading |
| Chair | GUID 2277789015, tile (22,35), level 1, direction 1; engine cost $68 |
| Floor | Pattern 402, tile (22,36), level 1; engine cost $3 |
| Funds | $2,471 → $2,403 → $2,400 |
| Quotes and rejected requests | Exported geometry/objects/family/funds unchanged |
| Invalid resource/level/location | Rejected |
| Slope / occupied chair collision | Real engine errors 16 / 10; rejected |
| Insufficient funds | Rejected without changing funds |
| Stale generation / revision | Rejected |
| Duplicate buy and paint | Acknowledged; no second purchase or mutation |
| Request ID with changed content | Rejected |
| Complete save and separate-process reload | Exact exported saved state restored; family count 3 |
| Final reload after interruption-status hardening | Passed; same saved state |
| Profile isolation / cleanup | Baseline house, neighbourhood and settings hashes unchanged; no game orphan |

The rendered reload also showed two yard chairs and the added floor tile, with
all three household portraits and $2,400. Structured state is the test oracle;
the screenshot is corroboration. Commercial screenshots, catalogs, saves and
full result dumps remain local and are not distributed in Git.

During setup, the first disposable-profile query was cancelled during initial
asset import, before construction. The initial prepared query exposed lazy
catalog initialization; the diagnostic now initializes the existing catalog via
its normal cache API. An initial chair location was rejected for slope. That
failure was preserved; the successful run used a verified flat yard tile. None
of these earlier attempts is counted as a passing mutation proof.

## Checks and limitations

Release build passed. The new contract executable passed 26 focused parser and
command-boundary checks; the existing pointer-cancellation check also passed.
The ordinary full regression run passed 68/76 tests. Its eight failures were the
same baseline failures: four symlink/elevation-dependent contracts, two 320×240
UI fixtures, a POSIX-permission failure-injection fixture, and a console `ux0:`
path fixture invalid on Windows. No failing assertion was disabled. See the
baseline report for their original evidence; do not call this an all-green suite.
An optional rerun of the four elevated checks was cancelled while Windows consent
was pending; no fresh privileged results are claimed for this branch.

This proves the tested chair and floor operations on one paused occupied home.
The catalog uses the engine's seating category, which also contains beds/sofas;
multi-part placement remains unsupported. It does not prove every single-part
catalog object's script side effects safe. Quote purity is checked against the
exported objects, floor, buildable area, family references and funds, not every
internal VM field. Only ground-floor single-tile construction is admitted.
Wall/roof work, object movement/deletion, batches, actorless editing, live-user
interleaving, remote access, a planner and general-purpose automation are outside
this proof. There is no claim that a whole furnished house can already be built.

## Reproduce without touching original assets or saves

Use the portable Windows toolchain and dependency versions in [BASELINE.md](BASELINE.md)
and rebuild this branch with the same CMake/Ninja Release configuration. Run:

```powershell
cmake --build <build> --parallel 4
ctest --test-dir <build> --output-on-failure -R '^(direct-construction-contract|desktop-pointer-cancellation)$'
```

Use copied game data and an independent prepared profile. A profile copied from
an occupied, verified home avoids repeating first-run asset import. Never point
`--save-root` or `--cache-dir` at Steam or the preserved baseline profile. Paths
must satisfy the existing non-overlap checks. Begin with this query-only job:

```json
{"schema_version":1,"job_id":"query_001","house":5,"commands":[
  {"request":{"schema_version":1,"request_id":"initial","op":"query",
    "session_generation":"$session","expected_revision":0},"expected_ok":true}
]}
```

```powershell
opendollhouse.exe --data-root <copied-data> --save-root <isolated-saves> `
  --cache-dir <isolated-cache> --language en-US --skip-intro `
  --width 1024 --height 768 --construction-job <job.json>
```

Read the result and choose an actual catalog resource and buildable free tile.
Quote and place use the same fields; change `op` and use distinct request IDs.
Advance the expected revision after each successful mutation. Explicitly save,
then launch a **new process** with a new job ID and a query at revision 0. Compare
GUID/position/direction, floor pattern, funds and family. Instance IDs are local
references; do not assume them stable for other profiles or engine versions.
Do not blindly replay the coordinates above against a different household.

The verified build's SHA-256 is
`6D6D8CDCBF43D82FAC84AEDC6022A22BEEFC597DC1465D2096510786D3E2DB2B`.
The immutable baseline tag remains
`living-sims-windows-playable-baseline-2026-12-02`.