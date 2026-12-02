# Tectonic

**Watch the Earth's surface move, from the day it turned solid 4.4 billion years ago to today.**

![Pangaea breaking up, from 250 million years ago to today](docs/pangaea.gif)

Tectonic is a desktop globe for exploring deep time. Drag the time slider and
watch continents drift, supercontinents assemble and break apart, ice ages
come and go and the sea rise and fall. Then zoom down to a few kilometres and
study a coastline, any time you like.

It runs on a published scientific plate reconstruction, ice volume measured
in deep-sea sediment cores and detailed coastlines and relief. Where the
science runs out, the app says so on screen.

*[På svenska](README.sv.md)*

---

## Highlights

- **4.4 billion years on one slider.** Continents are placed from the
  plate model of Müller et al. (2025) for the last 1.8 billion years, with
  spreading ridges, subduction zones (teeth on the overriding plate) and
  transform faults redrawn every million years.
- **The geological timescale built in.** Eons, eras, periods and epochs from
  the ICS International Chronostratigraphic Chart in their official colours,
  plus a row for the ice ages. Scroll on the timescale to zoom in time, from
  all of Earth history down to a single glacial cycle. Double-click a period to
  jump to it.
- **Ice ages that grow and melt.**
  - For the last 5.3 million years, ice volume and sea level follow the LR04
    benthic δ¹⁸O stack, so every glacial and interglacial shows: the
    Laurentide and Fennoscandian ice sheets spread and retreat, sea ice
    advances and Doggerland and Beringia become dry land.
  - Older glaciations follow their known timing and reach: the Huronian,
    Snowball Earth in the Cryogenian, the Andean-Saharan, the Late Paleozoic
    ice age on Gondwana, and Antarctica from 34 million years ago.
- **Sea level.** Low stands expose the continental shelves; high stands flood
  the lowlands, such as the Cretaceous inland seas.
- **Zoom to the coast.** 1.6 million-point GSHHG coastlines and SRTM15+ relief
  with hillshading, from the whole globe down to about 3 km altitude.
- **What was happening.** A panel names the eon, era, period, epoch and
  glaciation and lists events around the current time, from the Late Heavy
  Bombardment to the first civilisations.
- **English and Swedish.** Follows the Omarchy language and accent colour, or
  pick a language in the app.

## Gallery

| | |
|---|---|
| ![Pangaea 200 million years ago](docs/hero.png) **200 Ma**: Pangaea starts to rift, the Central Atlantic opens. | ![The Last Glacial Maximum](docs/lgm.png) **21 ka**: Last Glacial Maximum, sea level 122 m lower. |
| ![Snowball Earth](docs/snowball.png) **690 Ma**: the Sturtian Snowball Earth. | ![Ice over Gondwana](docs/karoo.png) **310 Ma**: the Late Paleozoic ice age over Gondwana. |
| ![Mid-Cretaceous](docs/cretaceous.png) **94 Ma**: a Cretaceous high sea floods the lowlands. | ![Stockholm archipelago](docs/coast.png) **Today**: the Stockholm archipelago at 110 km altitude. |

![The Hadean Earth](docs/hadean.png)
**4.3 billion years ago**: a dark, iron-green ocean under an orange haze,
with scattered protocrust and volcanism. Only crust old enough to survive
today is drawn, and its motion is schematic, which the app says on screen.

## Install

Tectonic is a C++/Qt 6 app drawn with OpenGL 3.3. It is made for
[Omarchy](https://omarchy.org) and Arch Linux, and builds anywhere Qt 6 does.

```sh
git clone https://github.com/motsognirr/tectonic.git
cd tectonic
bin/prepare-data   # first time: downloads sources, builds data/ (~280 MB, 10-15 min)
bin/build
build/tectonic
```

`bin/install` builds an Arch package with everything, data included, and
installs it with pacman so Tectonic appears in the app launcher.

Requirements:

| For | Needs |
|---|---|
| building | `qt6-base`, `qt6-declarative`, `qt6-wayland`, `gcc`, `make` |
| `bin/prepare-data` | [`uv`](https://docs.astral.sh/uv/) (fetches Python 3.12 and pygplates), `opj_decompress` from `openjpeg2`, an internet connection |
| running | OpenGL 3.3; any GPU from the last decade will do (about 15-20 ms a frame on Intel UHD 620) |

## Using it

| Key | Does |
|---|---|
| Space | Play or pause (time runs towards today) |
| ← / → | Step in time (Shift: ten times further) |
| [ / ] | Slower / faster playback |
| PgUp / PgDn | Zoom the timeline in / out around the current time |
| 1 – 6 | All of Earth history, Phanerozoic, Mesozoic, Cenozoic, Quaternary, last 150,000 years |
| N | Jump to today |
| W A S D | Turn the globe |
| + / − | Zoom in / out |
| Home | Reset the view |
| B C I L R G | Plate boundaries, coastlines, ice, sea level, relief, grid |
| F | Full screen |
| ? | Help |
| Q | Quit |

With the mouse: drag to turn the globe, scroll to zoom towards the pointer,
double-click to zoom in (right button: out). On the timescale, scroll to zoom
in time, Shift-drag or middle-drag to pan, and double-click a unit to fit the
view to it. Playback always crosses the visible stretch of the timeline in
about 40 seconds, so it works the same for four billion years or for one ice
age.

## What is data and what is schematic

The app is meant to be honest about which parts are measured and which are
illustration.

| Shown | Source | Note |
|---|---|---|
| Plate positions and boundaries, 1800–0 Ma | Müller et al. 2025 plate model | Boundaries are resolved topologies, sampled every 1 Myr. |
| Coastlines | GSHHG (high resolution) | Today's coastlines carried back in time on their plates, as in GPlates. Ancient shorelines looked different. |
| Crust before 1.8 Ga | Continental polygons with protolith ages | No reconstruction exists. Only crust old enough to survive today is shown; its drift is made up, and labelled so. |
| Ice volume and sea level, 5.3–0 Ma | LR04 benthic δ¹⁸O stack | δ¹⁸O is scaled to ice volume: today = 0, Last Glacial Maximum = 1 (−125 m). |
| Ice sheet shapes, Quaternary | Schematic | Ellipses around the real ice centres (Laurentide, Fennoscandian, Cordilleran, …), each with its own growth threshold. They are not reconstructed ice sheets. |
| Older glaciations | Literature timing and extent | Ice reaches a latitude limit that changes over each glaciation. |
| Long-term sea level | Haq & Al-Qahtani 2005, Haq & Schutter 2008, Miller et al. 2005, smoothed | High stands are applied to today's topography. |
| Land colours | Schematic | Climate belts by palaeolatitude, bare rock before land plants. |
| Relief | SRTM15+ v2.7 | Today's mountains, fading out with age. |

## How it works

```
tools/prepare.py  (Python, run once)                 build/tectonic  (C++, Qt Quick, OpenGL 3.3)
───────────────────────────────────                  ──────────────────────────────────────────
plate model ──► rotations.bin  (quaternion per plate per Myr) ──► 1-texel-per-plate texture, slerped each frame
GSHHG + static polygons ──► land_*.mesh, coast_*.lines        ──► vertex shader rotates each vertex by its plate
continental polygons ──► crust.mesh (with crust ages)          ──► crust appears as the time passes its age
topologies ──► boundaries.bin (1801 snapshots)                 ──► lines + subduction teeth
SRTM15+ ──► relief.i16 (10800 × 5400)                          ──► R16 texture: hillshade, shelves, flooding
LR04 ──► lr04.json                                             ──► Climate: ice limits, ice sheets, sea level
```

- **Preprocessing.** `tools/prepare.py` uses pygplates to cut the coastlines
  into the plate model's static polygons, then cuts every piece along a 3°
  grid and triangulates it. Every vertex carries its plate and the time it
  first exists. It also samples each plate's absolute rotation every million
  years and resolves the plate boundaries at every million years.
- **Moving the plates.** The app interpolates about 500 plate rotations each
  frame and uploads them as a texture. The vertex shader moves 1.3 million
  triangles of land to their ancient positions; nothing is rebuilt on the CPU.
- **Drawing without a depth buffer.** The ocean sphere and atmosphere are
  ray-traced in a full-screen pass, so the globe stays round at any zoom. Land
  is drawn on top with back-face culling, which works because triangles never
  span more than a few degrees. Chunks facing away from the camera or outside
  the view are skipped, and two levels of detail switch with zoom.
- **Ice and climate.** These are worked out per pixel from palaeolatitude and
  the ice state: latitude limits with fractal edges, plus ice-sheet ellipses
  that ride their plates and grow with ice volume.

## Development

```sh
bin/build                        # qmake6 + make
bin/test                         # Qt Test: timescale, climate, rotations, camera, translations
python3 tools/strings.py src/i18n/sv.json   # strings missing a Swedish translation
bin/prepare-data crust boundaries           # rebuild single data steps
```

The binary has a few switches for scripting and documentation:

```sh
tectonic --time 250 --view 0,20,14000 --language en --screenshot out.png
TECTONIC_BENCH=1 tectonic        # prints the average render time
```

```
src/          C++ backend, renderer, QML interface, shaders, translations
tools/        prepare.py (data pipeline), strings.py (translation check)
tests/        Qt Test suite
bin/          build, test, install, prepare-data
pkgbuild/     PKGBUILD, desktop entry, icon
docs/         README images
```

## Sources and licences

The code is MIT licensed (see [LICENSE](LICENSE)). The data built by
`bin/prepare-data` keeps its own licence and is not part of this repository.

- Müller, R. D. et al. (2025), plate model based on Cao, X. et al. (2024),
  1.8 Ga to present. CC BY 4.0.
  [doi:10.5281/zenodo.15233548](https://doi.org/10.5281/zenodo.15233548),
  fetched with [plate-model-manager](https://github.com/GPlates/plate-model-manager).
- Wessel, P. & Smith, W. H. F. (1996), GSHHG v2.3.7. LGPL.
- Tozer, B. et al. (2019), SRTM15+ v2.7, via the GMT data server.
- Lisiecki, L. E. & Raymo, M. E. (2005), *A Pliocene-Pleistocene stack of 57
  globally distributed benthic δ¹⁸O records*, Paleoceanography 20, PA1003.
- International Commission on Stratigraphy, International Chronostratigraphic
  Chart, v2024/12.
- [GPlates / pyGPlates](https://www.gplates.org) by the EarthByte group.
