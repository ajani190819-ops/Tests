# Sound-direction feasibility

## What is established

ASUS's ROG Strix G16 (2025) specification, including the G615JPR family,
explicitly lists a **built-in array microphone**. That is an array design, not
a single-microphone specification. The specification does not give the physical
element count or promise that Windows applications can obtain a sound bearing.

Vendor source: https://rog.asus.com/us/laptops/rog-strix/rog-strix-g16-2025/spec/

The exact installed microphone topology, physical count, exposed capture
formats, independent synchronized raw channels, channel-to-element mapping,
and driver/DSP direction support have **not been measured on the owner's
laptop**. The development sandbox is not that Windows laptop. An endpoint
called "Microphone Array" is not enough to fill in those unknowns.

## In-app capability check (metadata only)

In the **Face Tracking / Alive / room inputs** card choose **Options / Front ->
Microphone direction capability...**. This explicit, one-off check runs on a
background worker and keeps its report only in memory. **Check again** takes a
new snapshot; closing the window discards it. There is no startup/background
monitoring, log collection or upload.

The check lists active capture endpoints separately, marks the current
**eConsole default input** used by Alive, and reports:

- The shared audio-engine format's channel count/rate, when available. This
  is not a count of physical elements or proof of raw independent channels.
- The driver's physical count, array type and coordinates **only** when its
  endpoint topology exposes a validated microphone-array geometry property.
  Missing/unsupported/malformed geometry means **unknown**, not single-mic.
  Displayed element numbers are not raw capture-channel mappings.
- **Independent synchronized raw channels: NOT VERIFIED** and **live source
  direction / driver bearing: NOT VERIFIED**. Metadata never enables a radar.

Only read-only property/topology/format queries are made; the check never
initializes or starts an audio stream, records samples, switches the default
input, changes device properties, grants microphone/camera consent or changes
lighting settings. Any already opted-in Alive capture is separate and is not
stopped or reconfigured by the check. No elevation, driver or SDK install is
needed on the laptop. An external headset can be the default while the built-in
array appears separately; endpoints are never combined into a fake array.

Bounds: at most32 active endpoints,64 geometry entries, checked two-call size/
payload responses, a bounded report and a10-second cooperative query budget.
A blocked OS/driver COM call cannot be interrupted instantly. The UI remains
responsive; Close requests cancellation, partial results are discarded, and
no replacement worker overlaps the old one before its thread actually exits.
This snapshot is not physical verification of count, raw-channel independence,
geometry accuracy or usable direction on the owner's laptop. No result needs
to be sent back and fresh logs remain optional.

## What would make a real auditory radar possible

Either of these would need to be established on the actual capture path:

1. A driver/DSP API provides a live, supported source direction or selected
   beam with meaningful validity information and a known coordinate system.
2. At least two genuinely independent, synchronized raw microphone signals
   are accessible, with a known physical baseline and channel mapping. A
   bounded time-delay estimator can then infer an angle within that geometry's
   ambiguity limits. Quiet, ambiguous or inconsistent evidence must mean no
   current direction, not a guessed target.

A two-element linear array alone does not promise a unique full-circle
bearing. Microphone geometry and the Windows capture format are different
facts: physical elements can be combined into processed mono, and multiple
capture channels can be duplicated or processed rather than individual mics.
The shared-mode mix format is not proof of raw hardware channels.

Microsoft's microphone-array geometry property can describe physical element
count and coordinates. Its Voice Capture DSP also documents microphone-array
and selected-beam processing. These are candidate capability routes, **not
proof that this laptop's installed driver exposes usable direction**:

- https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/microphone-array-geometry-property
- https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ksmedia/ns-ksmedia-ksaudio_mic_array_geometry
- https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient-getmixformat
- https://learn.microsoft.com/en-us/windows/win32/medfound/voicecapturedmo
- https://learn.microsoft.com/en-us/windows/win32/medfound/mfpkey-wmaaecma-featr-micarr-beamproperty

## Current product boundary

No Sound Tracking effect is exposed yet. The present microphone/loopback
summaries retain level and rhythm information, not a spatial bearing. RMS,
loudness, channel count, stereo playback panning and copied mono must never be
relabeled as microphone direction. Alive Listening remains nondirectional;
Face Tracking uses only the separately permitted camera face position.

Any later sound-only mode must be conditional on genuine direction support,
use a separate explicit microphone opt-in, never fall back to camera/playback,
and preserve Off/brightness, session pause, cancellation, shared ownership and
no-overlap rules. It must not record/upload audio, change the default device,
install a driver, require elevation, or silently enable an input. An unavailable
capability must stay unavailable rather than animate a fake radar.

This investigation does not require another owner log collection or diagnosis
step. The conditional implementation remains open; the vendor array finding
is not hardware/driver acceptance.
