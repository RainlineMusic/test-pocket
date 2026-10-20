# Native designer rendering and activation UI

The fixed interface geometry is now drawn in JUCE into the existing chrome cache at its physical pixel scale. Dial faces retain per-size/DPI caches. Authored logo, icons, grid and graph-header paths are parsed once; the application no longer embeds designer PNGs for those parts.

The gain-panel bridge is horizontal at design Y=318. Large dial component bounds extend upward to include the authored Y=42 rivet, without moving their centres or labels. Logo, Settings, Bypass, Freeze, Listen and Output use neutral white. Signal colours are unchanged.

Bypass snapshots cover the whole editor. A rectangular clip excludes the logo tab and Settings/Bypass buttons only. Snapshots use the current DPI up to 2x, with a clamped separable blur at source resolution, computed only on state changes or size invalidation.

Activation uses the dimensions, radii, dark wells and segmented navigation of Assets/Activation/trl.svg, onl.svg and ofl.svg. Text is rendered with embedded Inter rather than outlined placeholder text. The existing title, license instructions, status, trial consent and legal links remain. A separate status region keeps errors below instructions. The card is taller than the reference to accommodate those existing texts without shrinking them. Close is rendered as an X, while its existing trial-only return behavior is retained.

DSP, parameter IDs, licensing protocol and trial eligibility are unchanged.

Validation additions cover first-activation close visibility, active-trial return, expired-trial non-dismissal, compact control containment, full-window bypass regions, and large dial rivet containment. Existing native UI snapshots capture online, offline and trial modes at standard and compact sizes.

The local execution environment was unavailable during this edit. Native macOS/Windows compilation and tests must be confirmed by CI. Exact screenshot parity is not claimed until the generated snapshots have been reviewed.
