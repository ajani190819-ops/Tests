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
