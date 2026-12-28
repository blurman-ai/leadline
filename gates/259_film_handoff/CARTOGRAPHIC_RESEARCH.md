# Cartographic direction research — no rendering

Question: how to make channel form and depth legible without the continuous shader wash?

Sources consulted:
- IHO S-4 4.8 (2018), B-411.6, historical chart conventions:
  https://legacy.iho.int/iho_pubs/standard/S-4/S4_V4-8-0_Oct_2018_EN.pdf
- Buckley, Hypsometric tinting (Esri, 2008): classified intervals versus continuous ramps:
  https://www.esri.com/arcgis-blog/products/product/imagery/hypsometric-tinting
- Kennelly, Terrain Representation (2017), DOI 10.22224/gistbok/2017.4.9:
  https://gistbok-ltb.ucgis.org/current/concept/CV-04-014
- Smith, Bathymetric Blending (Esri, 2022), depth/slope/shading as different layers:
  https://www.esri.com/arcgis-blog/products/arcgis-pro/mapping/bathymetric-blending
- IHO S-64 3.0.3 (2020), four depth shades illustration around PDF p128:
  https://iho.int/uploads/user/pubs/standards/s-64/S-64%20Ed%203.0.3_EN_Clean_Final.pdf

Findings:
- Classified depth tints are distinct areas bounded by isobaths, not interpolated vertex RGB.
- Both continuous and classified colour maps exist; neither is universal.
- Navigational chart conventions can emphasise SHALLOW water with the darkest blue.
- Depth colour, contour lines and relief shading serve different jobs. Mixing slope colour
  into depth colour would invalidate a single depth legend.
- A palette-only study did not test these genuinely different representations.

Proposals, in priority order:
1. Cartographic 3D relief: discrete bands, thin labelled isobaths, limited shading,
   no near-black floor. Fixed levels and colours across before/after. Start with 6–8
   visible depth classes; choose exact boundaries from source levels and actual frame scale.
2. Light nautical-chart style: saturated shallow tint, pale deeper areas, dark contours.
   Best for input/data explanation; do not silently reverse the legend during a transition.
3. Neutral terrain with labelled contour lines: colour reserved for the selected contour
   or original shelf. Useful for explaining mesh/patch methods, less direct depth reading.

Recommended film sequence: source chart -> same cartographic bands on oblique surface ->
matched before/after -> selected horizontal depth boundary -> vertical section/profile.
The horizontal boundary shows channel continuity; the section explains the depth change.
The level is a model-depth selection, never a navigation threshold or passage verdict.

Implementation guard: classify interpolated physical depth at each surface location,
then assign the constant class colour; do not classify vertices then interpolate RGB,
or assign one class to a whole triangle. No geometry terracing or resampling.
Boundaries must agree with the displayed surface's isobaths. Preserve uncertainty visibility.
Review whole scene including #304. Reject new colours if the shape only reads with helper lines.
No render was launched during this research pass.
