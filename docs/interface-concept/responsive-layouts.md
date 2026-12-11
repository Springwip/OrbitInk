# Device geometry and physical scale (R2)

| Profile | Portrait px | Landscape native px | Nominal ppi | Derived active width × height mm |
|---|---:|---:|---:|---:|
| EEGO A4 | 552×768 | 768×552 | 238 | 58.91 × 81.96 |
| Metalio E-Ink 4 Plus | 684×1216 | 1216×684 | 297 | 58.50 × 104.00 |

Sources: [EEGOREAD A4 manufacturer](https://www.eegoread.com/products/eegoread-a4), [Metalio manufacturer project](https://github.com/CloudZao/Metalio-E-INK4-Plus), [Metalio published display specs](https://www.litnxt.com/pages/metalio-e-ink4), hardware documents linked in global rules. Dimensions are calculated from nominal ppi, not measured exposed area. Both displays have practically the same physical width; Metalio adds ~22 mm height. Do not equate pixel count with more physical width. The physical Metalio has not been validated.

Use px = round(mm * ppi / 25.4). Nominal density ratio 297/238 = 1.248; reference mockups use width fit 684/552 = 1.239 (less than 1% difference), preserving near-identical horizontal proportions. Metalio logical height = 1216*552/684 ≈981.3, NOT 768 scaled. Use native drawable bounds at runtime, reserve header/footer and any real safe inset. Reference portrait coordinates in 552 units; use actual font metrics and convert x/y lengths to device px, allocate additional vertical space through reflow, not scaling the entire A4. Landscape/rotation and large UI scale: recompute columns and viewport; never rotate mockup bitmap or assume same rows. Verify all supported orientations, retain existing layout if safe adaptation is not ready; document exception.

| Component | Physical target | A4 px | Metalio px (rounded) |
|---|---:|---:|---:|
| Outer margin | ~2.56 mm | 24 | 30 |
| Main gap | ~1.28 mm | 12 | 15 |
| Minimum normal action height | ~8.1 mm | 76 | 95 |
| Main nav height | ~8.5 mm | 80 | 100 |
| Primary title em | ~4.5 mm | 42 | 52 |
| Body em | ~2.77 mm | 26 | 32 |
| Secondary em | ~2.13 mm | 20 | 25 |
| Numeric emphasis em | ~4.3 mm | 40 | 50 |
| Icon visual size | ~2.8 mm | 26 | 32 |
| Progress track | ~0.75 mm | 7 | 9 |
| Divider | ~0.2 mm | 2 | 2–3 |

Font em does not equal visible cap/x height. Measure actual bitmap glyph heights and line heights with existing Inter; pick nearest available font size, adjust wrapping, not embed arbitrary sizes. For dense labels use 18–20 reference px only if readable in physical test; primary body 24–26. Main hit rectangles 76 reference px or larger; keyboard is explicit exception, reader panel preview has 64px rows and must reflow/enlarge to 76px if hit targets cannot be achieved without overlap. No claim of accessibility certification. Test finger targets near bezel. General UI may paginate; avoid cramming. A4 design must fit 552×768 with footer reserved; optional items move to other pages. Native SVGs are references, not render assets or proof of fit with actual font. Gallery draft geometries must be checked by font-aware simulator and actual touch hitbox audit.
