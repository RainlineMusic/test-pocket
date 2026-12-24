# Duck Pocket — classic UI / Metal preview

The editor uses the layout before Frame 19. Theme → Clip Pocket uses Geist, graphite gradients and a red key trace. Neon, Amber and Solid Dark retain their original colors. A saved theme takes precedence over the new default. Current editors keep their selection; new editors read the last explicit selection from DuckPocket.defaults, falling back to the legacy DuckPocket.settings keys.

Double-click a dial's number or the Output readout to edit inline. Enter applies, Escape or losing focus cancels. Use signed percentages for M/S (negative = mid). Double-click outside the dial's number to reset, or Alt-click for reset. The range sliders retain their original thumb reset gestures.

Update available opens the Duck notification on demand. Download opens the account page. Later and permanent opt-out remain available. No update overlay appears over activation.

The macOS preview uses the same UVI-Dev JUCE 9.0.8 revision as Clip Pocket Metal and C++20 with JUCE_METAL_RENDERER=1. OpenGL is disabled for this build only. Standard builds remain on JUCE 8. Preview packages are ad hoc, not notarized. AAX requires developer mode or separate PACE signing. Do not install the preview alongside the release with the same identifier.

Before promoting, compare CPU/GPU, resizing, freeze, bypass and repeated editor close/open with 1 and 4 instances on actual Apple Silicon and Intel hosts. CI snapshots test JUCE layout, not Metal presentation in a DAW.
