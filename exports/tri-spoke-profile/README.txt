TRI-SPOKE CORE - HIGH-RESOLUTION PROFILE EXPORTS

Start with tri-spoke-profile-4096.png for profile photos. It has the suite's
Canvas Slate background (#181B24) and fits centred circular or square crops.
Use tri-spoke-profile-1024.png when a site has a smaller upload-size limit.

tri-spoke-transparent-4096.png is the transparent master for your own
backgrounds, layouts and edits. A 1024px transparent copy is also included.
PNG preserves full colour and smooth 8-bit transparency. Pale artwork can
blend into a white background, so the slate version is safest for avatars.

These are STILL images from the original native Tri-Spoke header-emblem
engine, not AI redrawing or enlargements of a small screenshot/icon.
Canonical Platinum-Ice / Soft-Sky palette, upright zero-angle frame.
The 4096px images were rendered analytically at 16384px and area-filtered
with premultiplied alpha (4x per axis / 16 samples per final pixel).
The native geometry, palette and proportions are unchanged. No production
renderer, shipped icon, app executable or release marker was modified.
1024px copies are high-quality downsampled upload versions.

Source: shared/win32/suite_emblem.c
Source Git revision: a105034eaf9a44be549de2c8d29b0991dbbe733b
Source SHA256: 2db3b2a4877ab9bc063ea8369e9b7ccc39e0382388851aa9c263590af0ef0fa5
Source link: https://github.com/ajani190819-ops/Tests/blob/a105034eaf9a44be549de2c8d29b0991dbbe733b/shared/win32/suite_emblem.c

Export checks: 2704-pixel exact parity with the native zero-angle Draw path;
4096x4096 / 1024x1024 sizes and PNG integrity; transparent margins and central
triangle; centred circular-crop clearance over 250 pixels on the 4096 master;
transparent-to-slate compositing differs by at most 1/255 per channel due to
8-bit PNG alpha rounding. File checksums are in SHA256SUMS.txt.
