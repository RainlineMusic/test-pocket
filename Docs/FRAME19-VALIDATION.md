# Frame 19 visual verification

Reference: user-supplied Frame 19(4).png and frame19_juce_spec.md, 2026-10-21.

The attached frame19-preview.png is a real JUCE 8.0.4 software-renderer capture at 2x, generated with the local Linux test harness. It is not a mockup. Linux is used for validation only; supported release builds remain Windows and macOS.

Completed locally:
- Debug compilation of the actual editor and PocketUITest.
- Full UI regression run, including fold pixel checks, size/DPI captures, activation states, age fading on both graphs, cached chrome reuse, range/knob gestures and bypass.
- Three real signal states at 1x and 2x; compact widths 400 and 615; collapsed panel and bypass captures.
- Visual comparison and a single correction pass for inherited image opacity on slider sprites and JUCE/Figma font metrics.
- Material dimensions: 3200x3304; handle sprite: 96x104; range cross-section: 4x96.

For a fixed top-material mask excluding dynamic rings and value regions, mean absolute RGB error against the supplied PNG fell from 4.532 to 0.827 per channel (0-255). This is a scoped material comparison, not a whole-interface equivalence claim.

Intentional data differences: the M/S direction label is retained, actual Attack milliseconds determine its ring, and waveform/slider positions follow real processing and parameters. Reference demonstration values and audio shapes are not built into the artwork. The source PNG visibly has recessed dark graph beds; its appearance takes precedence over the review’s tentative contradictory suggestion.

The previous commit’s native Windows and macOS workflows completed successfully. New native builds, pluginval and Windows/macOS screenshot/lifecycle checks are delegated to the workflow triggered by this change; local software-renderer success does not replace those platform checks.
