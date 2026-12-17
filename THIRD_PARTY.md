# Third-party material

## Fonts

`assets/fonts/` holds the fonts of the editor; they are compiled into the
plugin.

- Roboto Condensed (Regular, Bold), Copyright 2011 Google Inc., Apache
  License 2.0: [assets/fonts/LICENSE-RobotoCondensed.txt](assets/fonts/LICENSE-RobotoCondensed.txt).
  Source: https://github.com/openmaptiles/fonts (roboto)
- Roboto Mono (Regular), Copyright 2015 The Roboto Mono Project Authors,
  SIL Open Font License 1.1: [assets/fonts/OFL-RobotoMono.txt](assets/fonts/OFL-RobotoMono.txt).
  Source: https://github.com/googlefonts/RobotoMono

## The panel's pictures

`assets/skin/` holds the pictures of knobs, caps, keys, lamps and the panel's
surface; they are compiled into the plugin. They were made for this project
with an image model and cut free by hand; none is taken from a photograph or
from another product's artwork.

## Sounds

The plugin ships no samples. The wave oscillator's tables are computed from
their harmonics when the plugin starts, and the factory patches were written
for this instrument; none is taken from another instrument's sound bank.

## Build dependencies (git submodules / fetched at build time)

| Project | License | Shipped in the binary |
|---|---|---|
| JUCE (develop) | AGPL-3.0 (or commercial) | yes |
| clap-juce-extensions | MIT | yes (CLAP wrapper) |
| CLAP SDK (via clap-juce-extensions) | MIT | yes |
| Steinberg VST3 SDK (via JUCE) | MIT | yes |
| ODDSound MTS-ESP client (`modules/MTS-ESP`, `Client/` only) | 0BSD (Copyright 2021 ODDSound Ltd.) | yes (microtuning) |
| Pamplejuce cmake helpers (sudara/cmake-includes) | MIT | no |
| Catch2 (tests only) | BSL-1.0 | no |
