# Designer artwork

Reference.svg and Background.svg are the supplied Frame 19 and Frame 20 artwork (800 × 826). Logo.svg is the supplied Group 42. The static Chrome.png includes the material, panel shadows, graph wells/grids, fixed headings and logo. Dynamic curves, values, handles and active rings are excluded. Button glyphs are exported separately from the same SVG.

DialLarge.png and DialSmall.png contain only designer bodies and rivets, without active arcs or readouts. All material and icon PNGs are transparent/opaque 4× exports. Their SVG sources retain the original gradients, masks and filter definitions. Rebuild with `python3 Tools/export_designer_assets.py` after installing `resvg-py`. Plugin builds use committed PNGs and do not require a rasterizer.

The material is rasterized offline because JUCE Drawable does not implement the full SVG filter pipeline. The editor caches the background at its current physical size, including one reusable native texture on Direct2D. No dynamic graph blur or glow is introduced.

Inter Regular/Medium remain embedded with Assets/Fonts/Inter-OFL.txt. Original archived heading SVGs are retained for history but are no longer embedded or drawn.
