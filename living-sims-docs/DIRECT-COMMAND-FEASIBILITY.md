# Direct construction commands: bounded feasibility decision

Decision date: 2026-12-02. Reviewed source: playable baseline commit
`d7f9739c218b8f8076ce256d81f5e5a61e84ad5b`.
Scope: source inspection and design assessment only. No AI, command adapter,
transport, runtime experiment or engine modification was implemented for this review.

## Decision

Proceed to a narrowly scoped, non-AI direct-command proof of concept when separately
authorized. Engine access makes screen clicking unnecessary for the construction
operations assessed here. It does not already provide a supported external API.
Confidence is high that a small adapter can reuse the actual engine; reliability,
coverage and rollback remain unproven until the proposed integration checks run.

The native Windows game can remain visible and render normally while a local
controller submits structured operations. Removing mouse automation does not
require a headless engine, screen capture, a second simulation or changes to the
original Steam executable. This assessment concerns the OpenDollhouse fork.

## Existing paths and remaining gaps

| Operation | Existing integrated source | Assessment |
| --- | --- | --- |
| Identify purchasable furniture | `UICatalog::ByGUID`, category queries and `GetDetails`; `UICatalogElement` contains GUID, price, category and resource IDs | Use engine catalog data, not a visual catalog search. GUID identifies an object type; it is not a placed-instance identity. |
| Place furniture | `UIBuyMode::Select` creates a ghost; `UIObjectHolder::MoveSelected` checks placement; `PutDown` reaches private `BuyObject` | Local execution exists. Safely separate its transaction from pointer/ghost UI before exposing it. Do not just make the private method public. |
| Move, rotate, sell | Private `UIObjectHolder::MoveObject` / `DeleteObject`, hierarchy capture, `SaleValue` and `BoughtThisSession` | Reuse hierarchy, placement, deletion permission and refund rules. Preserve session refund semantics. Keep Sim relocation/deletion and cheats out of the first command set. |
| Walls and floors | Public `LotSession::RunArchitecture` consumes `VMArchitectureCommand` structures; painters construct the same structures | Strongest existing direct-command seam. Cost simulation, affordability, budget and redraw already exist. Add explicit validation and observable outcomes. |
| Query current lot | `VMArchitecture` dimensions, `GetWall` / `GetFloor`, VM entities/groups, `LotSession::Budget` | Structured state can replace visual interpretation. A bounded snapshot/schema and resource identity mapping are still needed. |
| Save | `SaveLotAndNeighbourhood` in `front/AppFlow.cpp` calls `front::SaveLot`, then `FrontEnd::SaveNeighbourhood` | Reuse this complete flow and failure handling. Saving only house geometry is insufficient. The helper is currently file-local, not an external service. |
| External control | Native desktop CLI has data/profile/language/window/diagnostic options; `App` has host-script pixel helpers | No construction IPC/JSON command endpoint was found in the reviewed native launch/frame path. Pixel helper methods are not the proposed semantic API. |

Primary source references, pinned to the reviewed baseline:
- [Object holder declaration](https://github.com/cyclicredundancymachine/opendollhouse/blob/d7f9739c218b8f8076ce256d81f5e5a61e84ad5b/engine/sims3ds/src/app/buy/UIObjectHolder.h).
- [Placement and transactions](https://github.com/cyclicredundancymachine/opendollhouse/blob/d7f9739c218b8f8076ce256d81f5e5a61e84ad5b/engine/sims3ds/src/app/buy/UIObjectHolder.cpp#L69).
- [Architecture transaction](https://github.com/cyclicredundancymachine/opendollhouse/blob/d7f9739c218b8f8076ce256d81f5e5a61e84ad5b/engine/sims3ds/src/app/LotSession.cpp#L556).
- [Architecture command structure](https://github.com/cyclicredundancymachine/opendollhouse/blob/d7f9739c218b8f8076ce256d81f5e5a61e84ad5b/engine/sims3ds/src/simantics/model/VMArchitectureCommand.h).
- [Architecture simulation/execution](https://github.com/cyclicredundancymachine/opendollhouse/blob/d7f9739c218b8f8076ce256d81f5e5a61e84ad5b/engine/sims3ds/src/simantics/VMArchitecture.cpp#L242).
- [Catalog](https://github.com/cyclicredundancymachine/opendollhouse/blob/d7f9739c218b8f8076ce256d81f5e5a61e84ad5b/engine/sims3ds/src/app/buy/UICatalog.h).
- [Coordinate units](https://github.com/cyclicredundancymachine/opendollhouse/blob/d7f9739c218b8f8076ce256d81f5e5a61e84ad5b/engine/sims3ds/src/world/model/LotTilePos.h).
- [Complete save path](https://github.com/cyclicredundancymachine/opendollhouse/blob/d7f9739c218b8f8076ce256d81f5e5a61e84ad5b/engine/sims3ds/src/app/front/AppFlow.cpp#L58).
- [Native CLI](https://github.com/cyclicredundancymachine/opendollhouse/blob/d7f9739c218b8f8076ce256d81f5e5a61e84ad5b/engine/platform/desktop/main.cpp#L75).

## Smallest safe architecture

Use one small engine-facing command service in the same process and simulation
as `App` / `LotSession`. The existing UI and future command adapter should call
the same purchase/placement/save operations. Do not duplicate game rules in an AI
client or turn catalog indices, pointer positions or display names into identities.

Start by testing the service directly in C++, without a language model or IPC.
Only after that passes, add a bounded one-shot JSON command-file input and result
file to the normal native executable for a diagnostic run. Consume requests at a
safe application-frame boundary on the engine thread. Keep rendering available;
no headless promise is needed. A persistent pipe/server can wait until there is
an actual interactive-control requirement. These are proposals, not existing features.

First command scope: query catalog/lot, quote and place one ordinary object,
quote and apply one floor edit, save. A wall segment can follow the same architecture
path after those pass. Defer broad batch construction, moving/selling, CAS,
autonomous AI instructions, terrain/pools/roofs and unattended recovery.

Requests should name protocol version, request ID, expected lot/session generation,
expected state revision, operation, engine-resolved resource ID, tile coordinates,
level and explicit cardinal direction. Return status/error, actual changes,
created instance IDs and before/after funds. Do not accept prices, arbitrary save
paths, raw IFF edits, generic memory writes, executable scripts or arbitrary commands.
Keep request IDs and duplicate handling scoped explicitly; do not promise exactly-once
execution across a crash without a durable design. Never blindly retry a purchase
whose outcome is unknown.

## Risks that change the implementation plan

1. **Internal methods are not safe external entry points.** `BuyObject` accepts a
   caller-supplied price; placement and out-of-buildable-area checks occur earlier
   in the holder. `DeleteObject` also contains Sim-removal behavior. A thin unchecked
   wrapper would bypass important UI preconditions. Resolve catalog price and
   eligibility inside the engine and preserve those checks in the shared service.
2. **Coordinates and level are coupled to UI state.** Object positions use sixteenth-
   tile units (`FromBigTile` centers a tile at x*16+8); architecture commands use tile
   coordinates and type-specific x2/y2 meanings. Direction values are enum bits,
   not 0..3. `MoveSelected` records its level argument but uses the world's current
   level when changing position, and may auto-rotate wall-dependent objects. Validate
   units/ranges before narrowing integers; return the actual level/direction and
   remove camera dependence for semantic commands.
3. **An architecture bool is not proof of the requested geometry.** `RunArchitecture`
   simulates cost, checks affordability, executes and updates funds. `RunCommands`
   can skip invalid styles/patterns and return aggregate cost; a zero-cost result
   is ambiguous. Mixed batches are not proven atomic. Verify resulting geometry
   and actual changes; start with one operation and reject invalid/no-op requests
   explicitly. Do not advertise whole-house transactional rollback.
4. **Preview is not automatically pure.** Ghost creation can run object scripts;
   architecture simulation temporarily swaps state and restores it on its normal
   path. Exception restoration and side effects require tests. Quote/preview must
   not change durable geometry, money or resident state, and must be revalidated
   immediately before commit.
5. **Lifecycle and context matter.** Opening/travel/loading, a modal dialog, a
   user's active placement gesture or a changed lot must invalidate/defer requests.
   Native instance IDs are session-local; reject stale references after reload.
   Start on a paused, occupied home lot with ordinary household funds. Actorless
   editing is a separate explicit policy, not a way to bypass insufficient funds.
6. **Saving is more than one file.** House publication and neighbourhood publication
   are sequential. Reuse existing atomic-file/recovery code but do not imply a new
   multi-file transaction. Report partial failure, keep the session and prohibit
   automatic retry after unknown publication. Read-only install/profile isolation
   remains mandatory.

The strongest argument against rushing implementation is this private/UI coupling:
source access makes direct control practical, but it does not make every method
an already validated automation API. The small shared-service approach addresses
that gap without designing a general modding or remote-management subsystem.

## Narrow proof plan and acceptance

No proof code was written or run for this assessment. The following is next-work
scope, requiring implementation authorization:

1. Use copied game assets and a fresh disposable profile. Load an occupied home
   through the existing application lifecycle; pause and confirm no modal/gesture.
2. Query an ordinary chair GUID and floor pattern from the engine. Record lot
   bounds, instance IDs, relevant geometry, funds and profile generation.
3. Through the proposed shared service, place the chair at a valid explicit tile,
   apply one floor tile and record exact engine costs. Use no pointer/keyboard
   events for selection, placement or saving.
4. Reject unknown resources, unsupported direction/level, outside-lot placement,
   a collision and insufficient funds without changing geometry or money. Check
   that quote-only requests leave state unchanged. Reject stale and duplicate
   requests with defined results.
5. Save through the complete app save flow; exit and reopen in another process.
   Query the chair position/type, floor pattern, family funds and residents. Inspect
   the rendered result as corroborating evidence, not the command transport.
6. Confirm the original asset tree is unchanged, no helper remains and existing
   UI purchase/save tests still pass after any extraction. Preserve the baseline
   tag. Do not silently remove the four known baseline test limitations.

GO for the bounded non-AI proof design. NO claim yet that an AI can reliably build
an entire furnished house, that every engine operation is covered, or that a
production external interface exists. If the proof passes, the planner can later
submit structured commands; routine construction should not require tiny-button
mouse automation. Screenshots remain useful for visual review and exceptional UI
flows, not the normal source of coordinates or state.

## Authorized follow-up

The subsequent bounded non-AI implementation and real Windows results are in
[CONSTRUCTION-PROOF.md](CONSTRUCTION-PROOF.md). The assessment above records the
pre-implementation decision and remains preserved as such.
