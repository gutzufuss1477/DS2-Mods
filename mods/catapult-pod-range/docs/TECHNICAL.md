# Catapult Pod Range 1.2.0 implementation notes

## Target and evidence

The reference Steam executable is version 1.10.89.0, x64, SHA-256
`BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B`.
The control flow
below was checked separately with Ghidra and Capstone. All code addresses
below are RVAs relative to the loaded DS2 image.

| Observation | Evidence |
| --- | --- |
| Config | The manager at [DS2 + 0x623EAD8] + 0x28 references launcher and pod facilities through +0x48 and +0x90. Each facility references its config at +0x30. Their config vtables have RVAs 0x3293488 and 0x32928B0. The local export links 499:24498 → 499:88742 → 499:13623. |
| Horizontal distance | State 3 in 0x108FD70 compares the pod entity position with a moving reference from 0xDA1260. 0x1092185 checks 350² and sets a flag consumed at 0x10923CB. 0x1092195 checks 360² and can select state 4 via 0x10903B2. Other systems reference 350² too. Only these two operands are redirected to private read-only constants. |
| Launch speed | At 0x109408D the game multiplies a pitch-dependent value by +0x77C, adds +0x768, caps at +0x76C or +0x770 and stores the result at +0x1A0. 0x13131B0 copies the selected cap to +0x220. The velocity vector is formed at 0x1090F1A–0x1090FF2. |
| Configuration | The constructor at 0x1311ED7 initializes +0x774 and +0x778 to 350. The mod updates both. The impact of these fields alone on flight is unknown. |
| Loading | 0x1268035 and 0x126806C load +0x4D4 and +0x4D8. Both configs use range + 128 and range + 144 with CargoGuard enabled, or + 10 and + 26 with it disabled. Global baggage handling is untouched. |
| Preview | The launcher resource at +0x760 links to throwable 499:10357. Its fifth component is arc 499:102870, UUID c06727cf-0e72-ed11-aa08-b4969117a478. Verify both vtables, UUID, component count and the native fields. Set width +0x4C, RGBA +0x54, fade +0x5C, quad size +0x88, mesh size +0xA0 and intensity +0xBC. No change to the trajectory solver. |
| Steering | The two catapult actions constructed at 0x102D20E and 0x102D251 store mode 0 or 1 at +0x19C. In state 3 the game checks steering availability before calling 0xE400F0 at 0x1093041. At 0x109310F a direction sets +0x1D8 to 0.1. The timer advances to 0.3, then DS2 sends a neutral vector and waits for the stick to return inside the dead zone before rearming. The handler at 0x1316EC7 rotates message 0x266BC0F2 and stores the result at +0x4B0. |
| Measurement | The construction table at root +0xF0 has capacity at +0xFC and 24-byte slots, as in 0x12699D0. Match launcher vtable 0x3283E08, type and slot key. The launcher's +0x448 references the pod entity with a +0x20 bias. Compute XY distance from the launcher at +0xF0 to the entity at +0xE8. A 100–300 ms sample can miss the exact peak or an entire flight if the link is unavailable. |

Three 0.2.0 flights at the default setting produced peak sampled distances
of 366.5, 323.3 and 306.5 metres. A pod can move after the initial flight.
These values do not establish the touchdown position, a 600 m flight or
the gain over an identical unmodified shot.

## Pod physics since 0.4.0

The throwable 499:10357 uses model 499:10740, art data 499:538 and main
model 499:119476. The first part with physics in its expanded list is
dynamic part 499:69497. Its collision resource 499:71025 has UUID
`5e0f2f87-4db5-b24a-ab75-c62fc3d774c8`. The next part, 499:97322,
is keyframed and excluded. The lookup follows 0x6D5700, checking the direct
model list first. The mod verifies the mover, motion type, part and body
UUIDs, mass, angular damping, gravity factor and speed limit. Two matching
samples are required before replacing LinearDamping at +0x74. The DAMPING
log reports the readback independently of the other settings.

The game preview at 0x1FBF70E uses the same body lookup. Its integration
step at 0x6D19A0 reads linear damping at +0x74 and gravity factor at +0x88.
The reference test steps the trajectory at 0.0667333 s intervals. At
144.02 m/s, 28 degrees, 9.81 m/s² and equal elevations, the computed
horizontal distance changes from 400.53 m to 601.68 m. This excludes
collisions, steering and parachute deployment. Version 0.4.0 recorded a sampled peak of 607.7 m at 144 m/s and 31.1 degrees.
A second flight peaked at 376.7 m despite repeated HOLD events. The samples
measure distance from launch and cannot identify touchdown. For shots observed within 80 m, VECTOR reports the
stored vector at +0x500 (0x131482B and 0x1FF19BE) if available.

## Design and limits

The automatic maximum speed is min(150, 110 × sqrt(range / 350)) in m/s.
The 150 m/s limit comes from MaxLinearVelocity in resource 499:71025.
For a 30 degree level shot the automatic damping solver uses the horizontal
flight time without drag, t0 = range / (speed × cos(30°)). It bisects
the drag coefficient k in (0, 1/t0) until the modeled height at range
is zero. At 600 m the verified value 0.18 is retained exactly. At 1500 m
the derived value is 0.0307, giving 1499.68 m in the discrete simulation.
Legacy 1.0 files can still override both parameters.
The charge slope scales by (new maximum − 30) / 80 to
keep minimum power and the normalized pitch relationship. Drag, collisions,
terrain and other game rules may change actual travel.

### Steering and flight diagnostics

The original hold adapter still produced thrust pulses. The ASI now swaps
only the catapult action vtable slot at 0x3261AE8 after verifying its original
target 0x108FD70 and the velocity methods. The wrapper calls the original
action once. The ASI stays pinned for the life of the process. Native input
code and the shared physics methods remain intact.

State 3 resolves the action's own launcher through the state and object
tables at root +0x58 and +0x48. Check entity type, flight status, behavior
and owner. The pod uses its mover at +0xC0 in 0x1FD061A. If absent, search
its component list for the same pod-specific type and owner. The mover
vtable 0x33C63B0 has velocity setter 0xA35B10 and getter 0xA35B50.
Deployment sets behavior +0x78 in 0x1317788. The update reads the normal
movement axes and camera orientation, falling back to the original shot
direction. It holds the native event timer in the quiet interval during
direct control. Flight turns preserve horizontal speed. Glide targets
24 m/s by default with a 100 m/s² acceleration bound and a 105 ms response
time constant. GlideSpeed accepts 5 to 50 m/s. Vertical velocity is preserved.
A 0.5.0 Sam flight showed about 8 m/s with a 14 m/s target, and repeated
BODY events with discontinuous time windows. Separate state per worker
split a single flight into multiple histories. The mod now stores one
history per active action and mode, with nonblocking access. AirTurnDegrees and
AirResponseMs preserve the tested pre-chute response by default.
The overlay and log run on separate threads. MOTION reports sampled
displacement and any velocity changes between consecutive updates while
input is held. A deviation can include normal drag or collisions.

### Cargo and aiming

The local DSBaggageConfig export 499:47910 has DistanceToDoNotLost and
DistanceToRealize at 768 m, DistanceToUnrealize at 800 m and DistanceToLost
at 1600 m. The mod leaves these settings alone. CargoGuard limits outward
velocity during cargo-only flight using the same player position as
0x1092118. It targets range + 3 m horizontally and also applies the
3D radius of 600 m for single-key INIs. The brake gives rising pods
room for the next vertical step. It cannot recover lost cargo or guarantee
retention. Legacy Enabled files retain their configurable limits.

The 1.1 release coupled its cargo protection to the selected range. With
RangeMeters=1300, the HUD indicated 895.1 m and 760.4 m on two successive
shots. The peaks sampled were 713.6 m and 710.5 m. The player reported
loss. The link became unavailable in both cases. These observations rule
out treating 740 m or 800 m as a universal safe distance. A missing link
alone cannot establish a package count or permanent loss.

Version 1.2 starts with the short profile. On changes of mode in the
aiming action, selectLaunch validates the previous speed caps, charge
slope, damping and resource identities before changing the four values.
The resource worker and the nonblocking action callback share one lock.
The steering gates and loading radii stay at the configured range.
The log distinguishes the last recent HUD target, the sampled horizontal
peak and the simultaneous 3D distance and height relative to Sam.

The worker filters by the active pod's entity identity to distinguish
multiple launchers. A read-only count uses the DSCatapultShell reference
at +0x4E8. It checks the content info at +0xA0 against the carrier handle.
The shell selects its carrier at 0x131973A. The traversal at 0x1198B41
and 0x1194332 iterates bays, stacks and DSBaggage entries. Only a single
verified bay with no nested carriers is counted. The log requires two
matching readings and reports an unavailable count separately. The
0.5.1 live sample had six entries in three stacks at 602.02 m, corroborated
by the player seeing the cargo on the map. The 1.2.0 logger counted six packages at launch and five seconds into the test. The player confirmed retention after landing.

During state 2 the widget uses the launch vector from 0x1090FF2 and validates
the active predictor, arc owner and ordered trajectory samples from
0x1FA45A6. The solver receives space for 256 points at 0x1FA44EE. It
starts at one point and can consume the other 255 steps without hitting
terrain. When the buffer is full the HUD uses a dashed level-ground
estimate with the active damping. This also covers an ambiguous hit on
the last step. A synthetic 21.3 degree shot at 137.7 m/s with drag 0.049
gave a 967.1 m truncated path, a 1480.9 m full buffer and a 971.9 m
level estimate. The live jump was reported by the player. Its sample
count was not captured. For guarded shots the orange ring shows the
first intersection of the predicted arc with the horizontal or spatial
limit relative to launch. The live brake tracks Sam. The GDI+ widget only receives
copied numeric data. It is click-through, hides on focus loss or stale data,
and may be hidden by exclusive fullscreen. During live aiming on 0.5.0,
Windows placed the panel behind DS2 while fresh samples were arriving.
Version 0.5.1 verifies the topmost flag independently of draw updates,
restores the panel without activation and distinguishes gaps in trajectory
data from leaving aim mode. Invalid frames retain the previous curve for
at most 120 ms before showing an unavailable message on the next update. The native arc resource and
target size are configured separately. HighVisibility, SmoothSteering and
CargoGuard default to on. Only older multi-setting files can disable them individually. Each requires
an active range configuration.

Runtime checks include PE metadata, instruction context, type tables,
two stable snapshots and native or target values. A worker applies conditional
writes to writable resources, then updates the two comparisons. On resource
replacement it rechecks the same fields. Preview edits are a separate
transaction. A conflict there leaves range and steering available. Restart
the game after changing settings.

The native tests use a read-only SEC_IMAGE_NO_EXECUTE mapping, copied instruction
pages and synthetic game objects. They check loader compatibility, malformed
INIs, threshold boundaries, changed instruction bytes, shared constants,
page protection, type and value conflicts, reloading, speed scaling, XY
distance and preview isolation. Synthetic controls, objects and velocity callbacks
exercise the action update for both Sam and cargo. Motion tests cover
30, 60, 120 and 240 Hz. The suite renders both widget variants into local
test bitmaps. It executes no game code. See the [in-game results](../VALIDATION.md) for the tested scenarios. Offscreen window tests
reproduce a z-order demotion. A synthetic drag comparison uses an assumed
3.8 per second decay to stress the steering response, with no claim that
this is the game's actual drag equation.
