# User guide

The PDF user guide is built from the Markdown files in `chapters/`, joined
in file-name order. GitHub Actions builds it on every push (artifact
`user-guide`) and attaches it to each release.

## Build it

```sh
sudo apt install pandoc weasyprint fonts-inter fonts-jetbrains-mono
python3 tools/build_user_guide.py          # writes dist/cardputer-morse-user-guide.pdf
```

`--html` also keeps the HTML next to the PDF, handy for a quick look in a
browser.

## Update it

- **Change a feature:** edit its chapter. One chapter per home-screen
  area: `04-learn.md`, `05-practice.md`, `06-listen.md`, `07-send.md`,
  `08-decode.md`, `09-settings.md`.
- **Add a feature:** add a `##` section to its chapter, or a new chapter
  file. Number it to put it in order (`07b-bulletins.md` sorts after
  `07-send.md`). Each `#` heading starts a new page and goes in the
  contents. Move the item out of "Coming soon" in `13-whats-new.md`.
- **Screenshots:** `![Caption](images/name.png){.screen}`. Re-render all
  of them from a desktop build with
  `python3 tools/build_user_guide.py --snapshots build`. To add a screen,
  add a case to `run_snapshot()` in `src/main.cpp` and its name to
  `SNAPSHOTS` in the build script. `decodenow.png` is a capture of a live
  decode and is kept as is.
- **Generated parts:** `{{VERSION}}`, `{{MORSE_CHART}}`, `{{PROSIGNS}}`
  and `{{HAM_WORDS}}` are filled in from `app-builder.json`,
  `src/core/morse_table.cpp` and `data/words/ham.txt`, so they never go
  stale.
- **Keys:** write them as `<kbd>Enter</kbd>`.
- **Warnings and tips:** wrap a paragraph in `::: warning` or `::: tip`
  and `:::`.

Styles are in `guide.css` (A5 pages, the app's colours) and the cover is
`cover.html`.
