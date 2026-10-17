# Sidechain normalization

Settings menu: **Sidechain normalization**, off by default. This is a per-instance
project setting (`scNormalize`), not a shared application preference. The appended
parameter preserves existing IDs and indices. State schema 6 defaults missing
`scNormalize` nodes to false, including when an older project replaces an enabled
instance's state.

## Intended material

Repeated, similar kicks or other consistent trigger sounds. The mode compensates
for changes in the sidechain input level after learning a representative hit. It
also reduces the distinction between deliberately loud and quiet hits. Use the
original mode for dynamic acoustic performances.

## Detector

- Measure the maximum absolute amplitude across both filtered KEY channels.
- Reuse the engine's hit detection. For each new hit, measure its first 25 ms.
- Keep the previous reference while measuring; accept a lower reference only
  when that measurement finishes. Higher peaks raise an existing reference
  immediately. This avoids increasing gain just because a kick's tail is fading.
- Ignore learning peaks below -60 dBFS. Limit positive compensation to +36 dB.
  Higher-than-full-scale sidechain inputs can be attenuated as well.
- Smooth compensation with an approximately 5 ms time constant. Crossfade mode
  changes over 5 ms. The first hit and a sudden level change need learning and
  settling; there is no claim of perfect invariance on the first transient.
- Apply compensation to the predicted detector envelope before Attack and
  Influence. Use the same mapping for the delayed Attack lower bound.
- A small gate in the normalized control domain fades values from -80 to roughly
  -72 dBFS to avoid an audible noise-driven detector response.
- Reset learning when normalization is enabled and on engine reset/sample-rate
  preparation. Silence retains the learned reference. The estimate is not saved
  in projects; the enabled/disabled setting is saved.

Only the internal detector is normalized. The monitored sidechain and KEY trace
retain their existing filtered, Duration-gated level. Gain History follows the
actual resulting gain reduction. No audio or monitor gain is added.

No extra latency, buffers, allocations, locks, or I/O are introduced. Existing
1/5/10/25 ms lookahead options remain available. Disabled mode retains the existing
DSP path. Normalization does not guarantee a ceiling on a kick-plus-bass sum.

## Verification

`Pocket_normalization` covers six common sample rates and all four lookahead
choices, repeated hits at -12/-18 dB relative levels, recovery after a 6 dB
level change, monitor level, actual gain metering, silence, boost limits,
invalid input, and allocation-free mode changes. Processor integration tests
cover default-off, old-state loading and independent instance state round trips.

The macOS and Windows workflows build and run the new test with existing DSP,
processor, license and UI checks. Native DAW and listening tests are still
required before publishing a release.
