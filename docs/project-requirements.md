# Rust litematica product requirements

The user requires **all product functionality to run on the client with ordinary player access, without admin**. This applies to capture, local blueprint storage/import/export, ghost preview, comparison, resource estimates and any later placement assistance or automatic building/upgrading. Research comes first; this requirement does not establish that any unresolved client capability is already available or working.

## Runtime architecture

- Capture obtains piece identity, pose, grade and selection information through verified client-accessible data. Canonical prefab mapping must be resolvable from the client or a compatible local catalog.
- The portable blueprint core, storage, coordinate conversion, preview, comparison and estimates run locally. Blueprint identifiers describe prefab assets and blueprint-local pieces; process pointers and build offsets are diagnostic implementation details.
- Product operation requires no server plugin/mod, server-side exporter, RCON, server filesystem/save access, admin console command, owner/admin authentication, creative flag or freeBuild/freePlacement bypass.
- Later placement/upgrading must use researched ordinary client action paths. The existing Rust server still receives normal gameplay requests and decides permissions, resources, placement validity and final world state. Client-only execution does not replace that existing server authority.
- Client observations have a streaming scope. Missing, unloaded, unavailable or inconsistent data must remain explicit; server/admin access cannot be used as a product fallback. A complete capture claim requires demonstrated complete selection and coverage.
- Resource estimates use client-accessible definitions and local versioned data with explicit assumptions. Unavailable server-specific settings remain unknown; exact costs cannot be claimed from an unverified default or require admin access to calculate.

## View-independent placement requirement

The user requests holding E to place selected blueprint pieces while leaving the player's camera direction unchanged. Placement and upgrade are separate milestones; first implement and validate foundation/wall placement. Existing E mouse steering is only a prototype and does not submit placements.

Foundation eligibility must support ordinary terrain placement without requiring a pre-existing foundation or adjacent socket connection. For example, the two diagonal foundation positions of a 2×2 must be independently attemptable before either intervening corner exists, provided each position satisfies ordinary terrain, reach, collision, privilege and resource rules. Blueprint positioning may use the user-chosen anchor; snapping to a real foundation is optional. Preserve a common blueprint position/yaw/height frame, and do not silently adjust each foundation to a different height or orientation to force acceptance.

Walls and other pieces requiring structural attachment must resolve genuine compatible support sockets. A geometric adjacency check alone does not establish eligibility. Keep the selected ghost highlighted, preserve foundation priority among currently eligible pieces, and confirm replicated identity/pose before advancing. Report a rejected or unknown placement instead of moving the blueprint or retrying blindly.

## Development evidence

Admin tools are authorized during research, implementation, debugging, instrumentation and test setup. This includes building or modifying fixtures, gathering server ground truth, inspecting save snapshots and developing prototypes while connected with admin access. Ordinary-player validation is a finished-feature acceptance gate, not a restriction on how development work is performed.

The controlled local server, admin-assisted fixture setup, server assembly analysis and independent save snapshots are development reference tools. They can validate client results, but never provide required runtime input to the delivered product. Historical evidence is retained with its original privilege/settings context.

The current fixture tests occurred with server auth level 2. The user confirms normal hammer menu use, and sampled client prefab/grade values agree with server saves. Those observations do **not** demonstrate operation as an ordinary player. New readiness gates require explicitly recorded auth level 0, ordinary noncreative settings, and client-only observation/export paths. Server ground truth may be collected separately by a development observer for comparison.

## First implementation milestone

Capture a known building into a portable blueprint using canonical prefab identifiers, relative position, relative rotation and grade, entirely from the client while the player has no admin privileges. Validate reload/round trip and the known-piece result against independently collected development ground truth. No server-side alternative capture source satisfies this milestone.

The existing research gates cover canonical mapping, world poses, entity/type selection, complete streamed coverage, snapshot consistency, exact-build support and ordinary-player operation. The M1 checklist and later action-readiness notes are stored in the local research workspace under `research/analysis/placement-research/`.
