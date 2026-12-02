# Shared Tri-Spoke header sharpness

APP-03 follow-up. Hub 2.8.73 and matching Notes, Audio, Weather Report, Prism,
Bluetooth Guard and DNS binaries use the corrected shared engine. App Review
0.1.0 also rebuilds for its static header. No app artwork, saved preference,
layout, timer or spin speed changes. Prism's bundled Aura device engine and
Tray stay byte-identical; the native Lighting EXE changes only its renderer.

## Reproduced source issues and correction

`shared/win32/suite_emblem.c` already cached an analytic image at four times the
physical destination size. The old draw path nevertheless took only one
bilinear sample per destination pixel. Thin rotated strokes therefore missed
pixel coverage and changed weight as the angle advanced. Its source-coordinate
mapping also put the image centre roughly three quarters of a pixel off-centre.
Increasing a PNG/cache size alone would not correct either defect.

The draw path now maps the source and destination texel centres directly and
samples each pixel's footprint at four quarter-pixel positions. Each position
bilinearly covers four cache texels: 16 source taps altogether. Eight-bit
fractional weights and stack-only per-frame offsets bound the extra work. The
same four-times cache is retained, not recreated on a spin frame. The cache is
still straight-alpha AARRGGBB; filtering accumulates premultiplied colour/alpha,
then composites and rounds once onto the host DIB. Invisible source RGB cannot
bleed into a partly covered edge. Clipping preserves image coordinates; invalid
sizes, offscreen origins and nonfinite angles return without touching pixels.

Tri-Spoke geometry, Platinum-Ice/Soft-Sky and accessible light palettes,
transparent margins, thirty-second rotation and small-square repaint paths are
unchanged. Every consumer remains on the canonical engine and participates in
its shared-source build-cache dependency. Three remaining legacy renderers in Lighting, Guard and DNS are replaced by
small shared-engine adapters, not patched copies. Their owned caches now release
on window destruction. Full-canvas COLORREF conversion delegates to the same
DIB helper, with unchanged packing. App Review remains static and its capture/
privacy/zero-target-action boundary is untouched. No Bluetooth connection/profile,
lighting input/HID, DNS/network or elevation behavior is changed.

## Automated evidence and reproduction

Run from the repository root with a portable C compiler available:

```sh
python3 -m unittest tests.test_windows_apps.SuiteEmblemRendererTests -v
python3 tools/build_windows.py
python3 tools/check_all.py --no-cache
python3 tools/mutate.py
```

`tests/native/suite_emblem_harness.c` includes the actual production C engine;
only Win32 colour/time typedefs and allocation observation are substituted.
The dense oracle uses a separate 16x analytic raster, independent normalized
coordinate mapping and 8x8 integration per destination pixel, rather than
copying the production sampler. Geometry probes separately protect the rings,
three gaps, double spokes and triangle: a shared-raster oracle alone cannot
prove those shapes. The zero-angle oracle is an exact direct 4x4 cache box sum.

Measured before/after with the same harness and compiler:

- **200** shared-engine dense-reference comparisons: 20 representative physical
  sizes (36..208 px), five angles, dark/light palettes. The seven animated headers'
  100/125/150/200% sizes are represented, plus Hub at 300/400%. App Review's
  48/60/72/96 px static sizes also have the exact zero-angle cache-box oracle.
- Mean absolute channel error on the 0..255 scale: **17.0603 -> 0.6821**;
  worst per-frame mean **31.6804 -> 1.7537**. This is reference-pixel error,
  not a claim of a percentage improvement in perceived sharpness.
- White-mark centroid over 24 angles at even/odd sizes: worst displacement
  **0.8064 -> 0.0327 px** from the intended centre.
- Integrated white-stroke coverage range across 120 consecutive 50 ms frames:
  **3.2081% -> 0.3894%**. This tests mark coverage stability, not desktop/GPU
  refresh cadence or a claim that all owner-visible flicker is eliminated.
- Exact zero-angle coverage, quarter-turn orientation, clipped/full-frame
  equivalence, hostile transparent RGB, half-alpha compositing, cache reuse,
  DPI/palette invalidation, allocation failure, 8..512 cache bounds, release,
  invalid inputs, DIB colour order and timebase have dedicated cases.
- All eight native consumers rebuild successfully. Lighting's embedded Aura,
  Tray and the approved branding assets remain unchanged. Full repository checks
  pass in both dependency paths (280 Windows-app tests). **950/950** mutations
  detected; zero survivors/stale/errors/skips, clean423-test pre/post gates,
  exact93-source restoration, 537.071s. There are57 new definitions;
  892 prior definitions stay exact and hub-open-45 only retains the new engine
  dependency while still breaking the reveal-protocol dependency as before.
- Local `cc -Os` rendering was about **0.18 ms at 52 px**, **0.80 ms at 104 px**,
  and **3.1 ms at 208 px** per cached frame. These are sandbox CPU timings,
  not installed-Windows frame-time guarantees; no hardware target is inferred.

The old engine fails the coverage/reference, centring, stability, alpha-edge
and exact-footprint regressions. Undefined-behaviour-sanitized execution of the
ten renderer scenarios plus three actual adapter replays is separate from
normal tests. Each migrated adapter is compared pixel-for-pixel with the shared
engine at several clock phases/sizes and clipped origins, including rotation
cache reuse and idempotent release. Build-key tests prove all eight consumer keys
follow shared engine bytes. Deliberate mutations cover the corrected mapping/filter/blend, clipping,
cache/lifecycle, geometry/palette/timebase and shared-build dependency.

## Installed Windows visual acceptance — still open

No installed Windows desktop, physical-monitor DPI transition or owner-visible
animation was available in the sandbox. Cross-compilation, Linux pixel tests
and ordinary repository CI do not replace these checks. No mandatory log,
reset, app reinstall or new device diagnostic request is introduced.

When looking at the released apps in normal use:

1. Confirm the updated Hub is 2.8.73 on the same selected Arena branch. Let the
   released update route close/prove stopped and replace the other affected
   apps normally; do not overwrite a running EXE or change saved preferences.
   Do not launch a security-blocked Guard or bypass Windows protection for this
   check; no new security verdict is claimed. App Review stays a separate tool.
2. Inspect the floating Tri-Spoke at normal viewing scale in Hub, Notes, Audio
   Weather, Prism and DNS (Guard only if already permitted), in dark/light themes
   and representative 100/125/150/200% DPI.
   Thin double spokes/rings should stay readable, gaps/cutout intact, edges
   antialiased, the centre stationary, and the background free of an opaque
   brown/gold square or coloured fringe. Static App Review should match the
   same geometry without starting to spin.
3. Let a header turn for about 30 seconds. Move between monitors/change DPI
   if available, then resize and switch themes. Cache changes must be sharp
   at the new size/palette; ordinary full paints and emblem-only animation
   paints should match. No whole-window flashing, trails or stale square.
4. Menus, scrolling and Weather requests must remain responsive. Repeated
   open/hide/close and theme/DPI changes must not accumulate memory/GDI handles.
   Quit must release the cache. App inputs/configuration must remain unchanged.

Owner appearance acceptance remains open even if all automated gates pass.
The next work queue is Prism physical/flicker/mapping, Balance/Steady and Tray
audits, then processed preview (native preferred/separate acceptable).
Renumbering stays paused, Orca research parked and further optimization deferred.
