# M9 exterior worldspaces, terrain, LOD, and vegetation

Status: accepted on 2026-08-13. Implementation revision
`fc5c57567662686119f3216007392eeed5e6e701`.

M9 completes the Oblivion exterior-world path. Native LAND, worldspace feature
inheritance, water levels, distant references, object paging, vegetation, and
global-map data now participate in the normal OpenMW runtime without a
cell-specific compatibility layer.

## Delivered implementation

- Worldspace inheritance is resolved independently for LAND, LOD, water, map,
  climate, and sky features. Parent chains are cycle-safe and missing parents
  fall back deterministically. Child worldspaces can therefore inherit only the
  features selected by their `WNAM`/`PNAM` flags.
- Exterior terrain and water use the inherited feature owner. Native LAND keeps
  its 4096-unit cell scale, height/color/normal data, four-quadrant base textures,
  and ordered alpha-blended texture layers across cell edges.
- Native distant references are collected from the inherited LOD worldspace.
  Paged meshes retain transform-facing billboard behavior, resolving the
  foliage/paging limitation represented by OpenMW issue 6388 instead of baking
  camera-facing transforms into a static orientation.
- Oblivion GRAS is generated deterministically from each LAND texture blend and
  the LTEX-to-GRAS relationship. Record density, placement jitter, slope limits,
  water-distance policy, terrain-normal fitting, random heading, and height
  variation are honored. This path is enabled for TES4 worlds even when the
  legacy Morrowind groundcover-plugin switch is off; `NoGrass` still takes
  precedence. WRLD flag `0x10` is interpreted as TES4's `No LOD Water`, not the
  `No Landscape` meaning assigned by later formats, so city child worldspaces
  retain inherited terrain, terrain collision, and vegetation.
- The native global map derives its bounds, cell scale, and terrain image from
  the dominant/Tamriel LAND worldspace. Visible, enabled map-marker references
  are projected using inherited map coordinates and retain their official label.
- ROAD and GRAS are live stores rather than discarded parse-only records. Native
  reference marker flags are parsed and initialized safely.

## Groundcover rendering follow-up

Oblivion terrain cover uses roughly 80-unit spacing at full density. Each painted
landscape texture supplies its own weighted plant mix. Groundcover uses the
visible terrain triangle for height, slope and lighting, including the depth
limits on seaweed and cattails. The renderer draws a dense inner band and keeps
a stable quarter of the instances to the configured groundcover distance.
Harvestable plants continue to use their placed FLOR references.

The Windows outdoor comparison uses a fixed daylight view in Tamriel cell
`0,-1` and a submerged view in `22,-22`. Local captures and frame statistics
are in `build-windows/vegetation-outdoors`. The focused
`OblivionGroundcover` tests exercise the eight GRAS water modes and both
terrain triangle diagonals.

## Official-content and automated verification

The released base master contains 84 worldspaces, 108 grass definitions, and two
ROAD records; all are accepted by the typed reader. Focused parser tests cover
native map-marker flags, while worldspace tests cover per-feature inheritance,
missing parents, and cycles.

The completed tree passed:

| Suite | Result |
| --- | ---: |
| Component tests | 1,512 / 1,512 |
| Engine tests | 497 / 497 |
| Python compatibility tests | 19 / 19 |
| M9 deterministic runtime scenarios | 2 / 2 |

Both runtime scenarios reject frame/script errors, assertions, crashes, shader
failures, and missing official landscape/plant/tree textures.

## Runtime and visual verification

Deterministic real-data routes were exercised at the Imperial sewer exit, Weye,
Leyawiin, and Old Bridge. These cover waterfront, temperate forest, southern
lowland, road/bridge, ruin, and long-distance paged-object scenes. The accepted
Old Bridge route walks and turns across streamed terrain, records native
groundcover population, captures before/after paging frames, and writes a
1.3 MiB native quicksave:

- `build/oblivion-compat/m9-runtime-acceptance/oldbridge-initial.png`
- `build/oblivion-compat/m9-runtime-acceptance/oldbridge-paged.png`
- `build/oblivion-compat/m9-runtime-acceptance/scenario.json`

The captures were visually inspected for LAND continuity, blended ground,
terrain/tree depth ordering, grass placement, road/bridge alignment, and LOD
transitions. No holes, persistent cell-edge seams, incorrect world transforms,
or severe paging pop-in were observed. Additional biome evidence is retained in
the `m9-runtime-*-final` build directories.

A second accepted runtime pass opens the real global map in the Imperial sewer
exit world, verifies terrain-derived coverage plus eight initially visible
official markers in game state, and captures the rendered map:

- `build/oblivion-compat/m9-global-map-acceptance-final/global-map.png`
- `build/oblivion-compat/m9-global-map-acceptance-final/scenario.json`

The magenta legacy water and UI textures in that capture are not an M9 terrain
fallback; water appearance and environmental/UI media selection enter scope in
M10. No original executable was invoked for comparison, in accordance with the
explicit test constraint for this delivery.

## G5 Weye road and composite terrain

At normal difficulty, two runs started from the earned
`f026/FortNikelOutingAtWeye` save with installed official Oblivion data.
After waiting for daylight, the player walked west from the bridge through
Weye and into the wooded hills. The four paired captures show the shore,
village road, western rise and wooded road. The longer 24,576-unit view with
distant terrain enabled shows more hills, trees and water reflections than
the 7,168-unit view. Near grass, road and rocks remained visible. Both runs
streamed Tamriel cells (−3, 15) and (−4, 15) without a terrain collision
failure. The extended run retained a 660-frame clip of the transition.

The extended view exposed large dark patches on the hillside with normal
filtering. The minimal cold reproduction is `f041/WeyeWesternRise`
(`4bf42e69715a`). Reopening the same save with composite maps bypassed
(`f042`) or mipmap sampling disabled (`f043`) cleared the patches. The
renderer now allocates and generates the composite texture's mip chain
after the last draw to its base level. A cold load in `f044` reproduced
the same camera with regular compositing and filtering. On the 7,213
affected pixels in the sampled hillside crop, mean absolute RGB error
against the bypass capture fell from 70.60 to 2.08 on a 0–255 scale.
The player then walked past x=−8,192 into newly streamed terrain and saved
`f044/WeyeCompositeStreamed` (`01fd8f4ec3aa`) with 146 Health. No
framebuffer error appeared in the fixed replay.

Nine focused engine and 27 focused component checks passed. A separate
installed Morrowind, Tribunal and Bloodmoon smoke loaded Balmora with
the same long view and normal filtering, wrote a quicksave, cold-loaded
that quicksave, and quit through the game menu. The original Oblivion
executable was not used for this comparison. Direct LOD/CMP asset
consumption and distant detail in other biomes remain open.

The evidence root `build/evidence/b-01b1e0a2d8` contains
`weye-landscape-review.jsonl`, `weye-composite-repair-review.jsonl`,
`f041/WeyeHillsBoundary.mp4`, the screenshots and logs in `f040`–`f044`,
and the legacy recheck in `weye-composite-morrowind-02`.

## G8 Weye exterior scene catalog

The scope is a first-person daytime route through Weye at normal
difficulty, 1280×720 and UI scale 1. The evidence root
`build/evidence/b-01b1e0a2d8` contains the five reviewed
`weye-catalog-pair-*.png` comparisons and the original captures.

| View | Assessment | Paired evidence |
| --- | --- | --- |
| Bridge approach | Accepted in the fork. The stone road, parapets and gateway remained readable at both distances. | `f040/WeyeBridgeShore`, `f041/WeyeBridgeShore` |
| Village road | Accepted in the fork. The inn facade and sign stay in place, with more hillside and trees visible at the longer distance. | `f040/WeyeVillageRoad`, `f041/WeyeVillageRoad` |
| Western rise | Visibly wrong on the earlier build at the longer distance. Accepted after the exact cold replay removed the dark texture patches. The near grass, water and distant shoreline remain visible. | `f041/WeyeWesternRise`, `f044/WeyeWesternRiseFixed` |
| Wooded road | Visibly wrong on the earlier build at the longer distance. Accepted after a second exact cold replay on the repaired build. Near vegetation, rock, path texture and distant hills remain visible. | `f041/WeyeWoodedRoad`, `f046/WeyeWoodedRoadFixed` |
| Matched original-game views, other weather and nighttime | Unverified. | No matching captures in this review. |

The wooded-road cold replay loaded the same `b9179b804e80` save,
kept distant terrain and regular mipmap sampling enabled, and quit
cleanly. `weye-catalog-review.jsonl` identifies the 7,587 previously
dark pixels in the hillside sample. Their mean RGB intensity rose
from 75.13 to 154.46 on a 0–255 scale.

## H7 Weye reference-host benchmark

The roadmap specifies the host, resolution, and targets. The saved
evidence and repository did not identify historical route coordinates
or an exact High preset. This measurement therefore fixes the existing
first-person Weye traversal from `f041/WeyeBridgeShore`
(`410e5b159c70`) through the first 20 Fort Nikel road waypoints,
ending at (−10752, 68864, 952). Both passes used the same daylight
save, normal difficulty, a 20-second warm-up, and the release executable
`facb804a8f44`. No other OpenMW run or build was active.

The i7-7820X and GTX 1080 Ti ran NVIDIA OpenGL 580.196.07 through
headless Gamescope at 1920×1080. The explicit settings used 24,576
visible units, distant terrain, 4× antialiasing, 16× anisotropy,
1,024-pixel water targets with refraction, and three 2,048-pixel
shadow maps. VSync and the engine frame cap were off. FPS is the
reciprocal of the median frame time, and 1% low is the reciprocal
of the mean of the slowest 1% of frames.

| Pass | Traversal | Frames | Median FPS | 1% low FPS |
| --- | ---: | ---: | ---: | ---: |
| Frame timings | 187.32 s | 1,500 | 8.26 | 2.17 |
| With subsystem timings | 187.35 s | 1,499 | 8.23 | 2.17 |
| M27 target | | | ≥60 | ≥45 |

Both passes completed the route and missed both performance targets.
The timed pass recorded median world, mechanics, and script intervals
of 36.67, 34.93, and 23.85 ms. Its render traversal median was
11.00 ms. Partial NVIDIA utilization samples peaked at 37% in both
passes. The measured engine intervals warrant profiling the exterior
simulation and scripts on this route before changing visual settings.

See `build/evidence/b-01b1e0a2d8/h7-weye-results.json`, both
`h7-weye-01` and `h7-weye-02` directories, and
`h7-weye-high.cfg` for the raw frames, host samples, route, and settings.

### Saved-world update profiling

The development runs used the same normal-difficulty save, settings, and
20 waypoints. The first two collected subsystem timings and sampled the
main thread with `eu-stack`, which can interrupt frame timing.

| Candidate | Median FPS | 1% low FPS | Median world / mechanics / scripts |
| --- | ---: | ---: | ---: |
| Index the levelled placements and streaming lookups (`h7-perf-index-01`) | 12.54 | 3.28 | 4.92 / 24.43 / 23.30 ms |
| Share live reference queries and clear tracked spell-hit markers (`h7-perf-index-02`) | 20.79 | 3.77 | 0.28 / 14.42 / 6.95 ms |
| Narrow merchant, arrow, and enable-parent updates (`h7-perf-index-03-clean`, frame timings) | 27.63 | 4.79 | |
| Replace per-frame pathgrid scans with a topology revision (`h7-perf-index-04-timed`, subsystem timings) | 29.42 | 5.04 | 0.26 / 10.39 / 3.33 ms |
| Hash the authored FormKey indexes (`h7-perf-index-05-clean`, frame timings) | 28.03 | 4.82 | |
| Narrow HUD lookups and pool temporary settings allocations (`h7-perf-index-06-clean`, frame timings) | 32.56 | 5.66 | |
| Same executable and settings (`h7-perf-index-06-repeat`, frame timings) | 28.52 | 4.82 | |

The second candidate passed 31 focused engine cases, including restored
spell-hit cleanup, enable parents, levelled actors, merchant item scripts,
reference indexing, and breath transactions. The user requested at least
30 FPS on this route at the same settings. The median reached 20.79 FPS
and the worst frame took 1.19 seconds. Samples identified offscreen AI,
merchant stock, arrow updates, and streamed geometry. The pathgrid revision
passed all 19 focused pathgrid cases. That candidate's worst frame took
1.13 seconds. The two clean HUD and settings passes averaged 29.61 and
26.20 FPS over the full traversal, with a worst frame around one second
in both. The 32.56 FPS median did not hold on repeat.

The candidate logs, main-thread samples, and raw frame statistics are in
the run directories above under `build/evidence/b-01b1e0a2d8`. The focused
test log is `h7-perf-index-tests-02.log` in the same evidence root.

### 30 FPS follow-up

Two clean replays of executable `a5fcd898bbe7` used the same earned
save, 20 waypoints, normal difficulty, and 1080p High configuration
(`65f32f39523b`). They collected frame times without a stack sampler
or a build running alongside the game. Both exceeded the requested
30 FPS using H7's median measure.

| Run | Median FPS | Mean FPS | 1% low FPS | Worst frame |
| --- | ---: | ---: | ---: | ---: |
| `h7-perf-index-07-clean` | 33.08 | 29.17 | 5.60 | 1,064 ms |
| `h7-perf-index-07-repeat` | 34.12 | 29.91 | 5.78 | 1,084 ms |

Actor frame settings share one index of the winning GMSTs. Physics
skips empty contact work only when no trap can produce contacts and
there is no saved contact latch to clear. The benchmark kept the
original effects, assets, and configuration. Streaming still produces
long frames, and the M27 60 FPS median and 45 FPS 1% low gates remain open.

The four frames over 300 ms in each run occurred on the approaches to
waypoints 5, 13, and 19, as the route crossed exterior grid boundaries.
The two stalls approaching waypoint 13 measured 437 and 1,064 ms in the
first run and 425 and 1,084 ms in the repeat. This gives a shorter route
for profiling the streaming stalls. The frame timings alone do not
identify which part of the grid update consumed the time. See
`h7-grid-stalls-01.json` for the frame and route alignment.

### Exterior preload radius

The exterior preloader used the distance for a one-cell active radius.
Oblivion's radius is two cells, which put the incoming cell centers
outside that distance until the grid changed. The distance now uses the
active radius and the same configured preload margin. Morrowind's
one-cell calculation gives the same distance as before.

On the same Weye save and settings, the revised executable
`4d5cbe2d0dc9` recorded 33.24 FPS median, 29.10 FPS mean, and a 5.47 FPS
1% low in `h7-perf-index-08-clean`. The worst frame was 1,092 ms.
The serial diagnostic passes scheduled zero exterior preloads on the
prior executable and 20 on the revision, with 19 consumed when their
cells loaded. The diagnostics recorded 30.02 and 32.74 FPS median,
respectively, with instrumentation enabled on both. The revised pass
still spent up to 878 ms in a script update. See
`h7-preload-diagnostic-report.json` and `h7-preload-radius-focused-01`,
which passed 21 engine tests.

The integration build passed 3,574 component and 2,664 engine tests.
The installed data added 18 menu tests and 10 magic and resolver tests.
The inventories matched and no tests failed or skipped. See
`h7-frame-integration-01`, `h7-installed-menu-tests-01`,
`h7-installed-engine-tests-01`, and `h7-performance-final.json` under
`build/evidence/b-01b1e0a2d8`.
