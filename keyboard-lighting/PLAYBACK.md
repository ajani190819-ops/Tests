# Games, music and videos: all PC playback

The audio-reactive **Spectrum, VU Meter, Beat Flash and Bass Pulse** patterns
monitor all active Windows output devices automatically. A game routed to a
non-default headset can contribute while music/video plays through another
output. No app needs to be recognised or listed. New devices and reconnects
are discovered automatically; no selector or routing change is required.

Choose an audio-reactive pattern independently for Keys or Light Bar. Keep your
normal game/Windows audio settings. There are no game hooks, process injection,
anti-cheat integrations or required microphone permissions. The legacy panel's
audio note now explicitly describes games, music, videos and all outputs.

**Alive is separate:** its Playback switch opts that pattern into the same
computer-playback summary and still defaults OFF. Switching it off does not
disable an actually rendered Music pattern's independent playback demand.
While shared Alive visually overrides a peer's saved Music or Screen mirror
effect, that hidden effect does not demand playback/screen capture. Leaving
Alive restores its saved effect and normal source demand without editing
settings. Microphone, camera and room brightness remain separate optional
inputs, OFF by default; this all-playback choice never enables them.

## What changed

The previous capture opened only one default Windows render endpoint. It had
no Spotify, YouTube or other music-app whitelist. Capturing only the default
could miss a game routed to another active output, but that was not proof of
the exact cause of the owner's Destiny/Call of Duty report.

Prism now enumerates active render endpoints about once a second, deduplicates
their IDs, and opens each on its own asynchronous WASAPI shared-loopback worker.
A blocked/unavailable device cannot block another's capture or the settings
supervisor. Failed clients retry; disappearing/reappearing devices are reconciled
without overlapping a still-closing worker. A stop request clears the public
summary immediately and waits at most 400ms; actual driver shutdown can take
longer, so the old manager remains owned until all its workers have exited.

Each endpoint keeps its own short in-memory sample buffer, FFT, level, bass and
beat analysis. About every 8ms the manager takes the strongest fresh value for
each feature and each spectrum band. Thus simultaneous output spectra may all
contribute, silent outputs cannot average away a game, and mirrored playback
cannot double the response. This per-feature maximum is an implementation
choice, not a sample-accurate/additive remix of unsynchronised device clocks.
The existing FFT/response equations are not retuned.

Supported shared mix formats include float32 and signed PCM16/packed24/32,
mono through 32 channels, 8-384kHz, with exact block alignment and validated
extensible subtype/precision. All channels are included in the mono downmix;
this is not positional game-sound recognition. Unsupported formats/endpoints
are skipped/retried without excluding healthy outputs. No recordings, sample
files, transcription or audio uploads are implemented.

## Limits and verification boundary

All playback means the audio Windows exposes through ordinary shared-loopback
capture on active output devices. Protected/exclusive or otherwise unavailable
audio paths are not guaranteed capturable. Prism does not alter game settings,
Windows routing, exclusive mode, drivers or security/anti-cheat settings to
force a path open. Capture/analysis cost grows with active outputs; this does
not promise physical lighting FPS or a fixed end-to-end response time.

Portable production-math tests and actual C#5/PowerShell synthetic-COM replays
cover non-default game routing with a silent default output, simultaneous and
mirrored outputs, freshness, hotplug, blocked/slow devices, failed clients,
packet ownership, formats/surround downmix and microphone separation. They do
not run Destiny/Call of Duty, open real audio/HID endpoints or prove the LED
result on this laptop. Real game/driver/physical acceptance remains OPEN.

Optional normal-use check after updating Prism through Project Hub on the same
active branch: leave your audio settings unchanged, select one of the four
patterns, and compare silence with ordinary game sound. Music/video may keep
playing too. No microphone, game hook, new log, settings reset or test matrix
is required. Existing speed, palette, brightness, Balance/Steady/dither,
5-240/s target, exact master, bindings/working M4 and HID safety rules remain.
