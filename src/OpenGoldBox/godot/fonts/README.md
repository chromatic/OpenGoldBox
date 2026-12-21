# Interface symbols

The game bundles 16 characters from DejaVu Sans Bold 2.37. The narrow
no-break space is U+202F. The up and down triangles (U+25B2 and U+25BC)
are the attribute controls. Godot uses this font as a fallback at both
normal and compact window sizes. The game packages include
[the license](LICENSE.DejaVu.txt) in THIRD-PARTY-NOTICES.txt.

## Reproduce ui_symbols.ttf

Use the DejaVuSans-Bold.ttf from Debian's
[fonts-dejavu-core 2.37-9](https://deb.debian.org/debian/pool/main/f/fonts-dejavu/fonts-dejavu-core_2.37-9_all.deb)
under `usr/share/fonts/truetype/dejavu/`. Other builds of 2.37 can give
different results. The input SHA-256 is
`e2ea0660bb4a28bc19d5e8f5e9280e789753bd3c23065e5742d920bae7398dc4`.

Run this Python code in a scratch directory with that input and
`fonttools==4.61.1`. The two timestamps in the TrueType header preserve
the original subset's creation and modification dates for a byte comparison.

```python
from fontTools import subset

options = subset.Options()
options.parse_opts(["--name-IDs=*", "--notdef-outline", "--recalc-bounds", "--canonical-order"])
font = subset.load_font("DejaVuSans-Bold.ttf", options)
symbols = subset.Subsetter(options=options)
symbols.populate(text="\u202f←↑→↓↖↗↘↙▲▶▼◀◆○★")
symbols.subset(font)
font["head"].created = 0xE5531DB8
font["head"].modified = 0xE7489738
subset.save_font(font, "ui_symbols.ttf", options)
```

The output is 15,280 bytes. Its SHA-256 is
`3d5c5644716f1d83db83358d762cff17d0398b4f738726cb3af0f3a52dfd2b36`.
