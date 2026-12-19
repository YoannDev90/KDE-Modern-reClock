<p align="center">
  <img src="assets/logo.jpg" width="100" alt="Modern reClock logo"/>
</p>

<h2 align="center">Modern reClock for KDE</h2>

<p align="center">A modern-looking clock widget for KDE Plasma 6.</p>

<p align="center">
<a href="https://github.com/YoannDev90/KDE-Modern-reClock/actions"><img alt="CI" src="https://img.shields.io/github/actions/workflow/status/YoannDev90/KDE-Modern-reClock/ci.yml?branch=main&label=CI&style=for-the-badge&logo=github"></a>
<a href="https://github.com/YoannDev90/KDE-Modern-reClock/releases"><img alt="GitHub release" src="https://img.shields.io/github/v/release/YoannDev90/KDE-Modern-reClock?color=%233DAEE9&style=for-the-badge&logo=github"></a>
<a href="https://github.com/YoannDev90/KDE-Modern-reClock/stargazers"><img alt="GitHub stars" src="https://img.shields.io/github/stars/YoannDev90/KDE-Modern-reClock?color=%233DAEE9&style=for-the-badge"></a>
<a href="https://github.com/YoannDev90/KDE-Modern-reClock/network"><img alt="GitHub forks" src="https://img.shields.io/github/forks/YoannDev90/KDE-Modern-reClock?color=%233DAEE9&style=for-the-badge"></a>
<a href="https://github.com/YoannDev90/KDE-Modern-reClock/issues"><img alt="GitHub issues" src="https://img.shields.io/github/issues/YoannDev90/KDE-Modern-reClock?color=%233DAEE9&style=for-the-badge"></a>
<a href="https://github.com/YoannDev90/KDE-Modern-reClock/blob/main/LICENSE"><img alt="License" src="https://img.shields.io/github/license/YoannDev90/KDE-Modern-reClock?color=%233DAEE9&style=for-the-badge"></a>
</p>

<p align="center">
  <img src="assets/screenshot.png" alt="Modern reClock on a Plasma desktop"/>
</p>

Modern reClock puts a large day name, a date line and the time on your desktop.
Each element has its own font, size, letter spacing, weight and colour, and the
layout can be reordered in two clicks.

A small C++ backend (`libmodernreclock_backend.so`) handles what QML cannot do
cheaply: IANA timezones, wallpaper brightness, font registration, theme archives
and preview rendering. The widget still works without it — the settings panel
then tells you which features are switched off.

## Features

**Clock**
- Day, date, time and an optional secondary timezone, in any order
- Any Qt format per element: `dddd`, `d MMMM yyyy`, `HH:mm:ss`, `h:mm AP`…
- Uppercase and bold toggles per element
- Auto-scale — the text shrinks to fit the widget instead of being clipped
- Custom locale for names, independent of the interface language
- 13 locale presets: System, French, English (US/UK), German, Spanish, Italian,
  Dutch, Polish, Portuguese, Russian, Japanese and Custom

**Secondary timezone**
- Any IANA zone, from 35 city presets or typed by hand
- Optional label, its own locale, and its own day/date/time lines
- Format derived from the main clock (seconds dropped, AM/PM kept), DST-aware

**Colours**
- Custom (one colour per element), Follow system theme, Inverse system theme
  and Wallpaper-derived
- Wallpaper changes are noticed through `QFileSystemWatcher` — no polling

**Themes**
- Save the current look under a name, apply or delete it
- Export and import a `.zip` with an HD preview and optional embedded fonts
  (`.mrt` archives from older versions still open)
- Browse and download community themes from the settings

**Settings**
- **Appearance** tab: Global, Day, Date, Time, Timezone, Preview
- **Themes** tab: saved themes, export/import, community gallery
- The preview is a real render of your settings over your actual wallpaper at
  16:9, so what you see is what the widget will show

## Requirements

| | |
|---|---|
| Plasma | 6.0 or newer |
| Qt | 6.4 or newer — Core, Qml, Gui, Quick, Network, DBus, Concurrent |
| System | fontconfig, zlib |
| Build only | cmake 3.16+, a C++17 compiler, pkg-config and the Qt 6 development packages |

## Installation

Two widgets are built from this source tree:

| Variant | Widget id | For |
|---|---|---|
| **Modern reClock** | `com.github.YoannDev90.modernreclock` | Desktop — themes, preview, wallpaper colours |
| **Modern reClock Taskbar** | `com.github.YoannDev90.modernreclock.taskbar` | Panel — compact defaults, no theme pages, native text rendering |

`scripts/stage-variant.sh` derives the panel package from the same sources, so
both stay in step.

### From the KDE Store

1. Right-click the desktop or panel → **Add Widgets**
2. **Get New Widgets…** → **Download New Plasma Widgets**
3. Search for "Modern reClock" — pick "Modern reClock Taskbar" for the panel

### One-line install

Builds the C++ backend from source when the Qt 6 development packages are
available, and falls back to the precompiled binary for your architecture
otherwise:

```bash
bash -c "$(curl -fsSL https://raw.githubusercontent.com/YoannDev90/KDE-Modern-reClock/main/install-dist.sh)"
```

Panel variant:

```bash
bash -c "$(curl -fsSL https://raw.githubusercontent.com/YoannDev90/KDE-Modern-reClock/main/install-dist.sh)" _ --taskbar
```

The script needs bash; started with `sh` it stops and prints these commands.

### From a release

1. Download from the [latest release](https://github.com/YoannDev90/KDE-Modern-reClock/releases/latest):
   - `com.github.YoannDev90.modernreclock-VERSION.plasmoid` (desktop)
   - `com.github.YoannDev90.modernreclock.taskbar-VERSION.plasmoid` (panel)
2. Install the one you want:

   ```bash
   kpackagetool6 -t Plasma/Applet -i com.github.YoannDev90.modernreclock-VERSION.plasmoid
   ```

   or use **Add Widgets → Install from Local File**
3. Restart Plasma so the new widget is picked up:

   ```bash
   systemctl --user restart plasma-plasmashell
   ```

Both archives bundle the x86_64 backend. On another architecture, see below.

### Offline install and other architectures

1. Download from the release:
   - `com.github.YoannDev90.modernreclock-VERSION.plasmoid` (and/or the `.taskbar.` one)
   - `modernreclock-plugins-VERSION-ARCH.zip` (aarch64)
2. Install the widget:

   ```bash
   kpackagetool6 -t Plasma/Applet -i com.github.YoannDev90.modernreclock-VERSION.plasmoid
   ```
3. Unzip the plugins archive and copy the library and its `qmldir` into the
   widget package — use the `.taskbar` id if you installed the panel variant:

   ```bash
   unzip modernreclock-plugins-VERSION-ARCH.zip
   cp ARCH/libmodernreclock_backend.so ARCH/qmldir \
      ~/.local/share/plasma/plasmoids/com.github.YoannDev90.modernreclock/contents/code/
   ```
4. Restart Plasma: `systemctl --user restart plasma-plasmashell`

### From source (developers)

```bash
git clone https://github.com/YoannDev90/KDE-Modern-reClock
cd KDE-Modern-reClock
bash scripts/install-local.sh            # desktop widget
bash scripts/install-local.sh --taskbar  # panel variant
```

The script builds the backend with cmake when it can, installs the plasmoid with
`kpackagetool6`, puts the library in the Qt QML directory and restarts
plasmashell. `--fr` and `--force-reload` are accepted for compatibility and do
nothing: the restart is unconditional.

To produce packages without installing anything:

```bash
bash scripts/build-plasmoid.sh --with-plugin --output=dist            # desktop
bash scripts/build-plasmoid.sh --with-plugin --taskbar --output=dist  # panel
```

### Updating and uninstalling

```bash
kpackagetool6 -t Plasma/Applet -u com.github.YoannDev90.modernreclock-VERSION.plasmoid
kpackagetool6 -t Plasma/Applet -r com.github.YoannDev90.modernreclock
kpackagetool6 -t Plasma/Applet -r com.github.YoannDev90.modernreclock.taskbar
```

Updating with `-u` keeps your configuration; removing the widget drops it.

## Themes

A theme is a zip archive:

```
my-theme.zip
├── theme.json      name, author, description and the configuration keys
├── preview.png     optional HD preview
└── fonts/          optional embedded fonts
    └── Font.ttf
```

Export from **Themes → Export .zip…** and import with **Import .zip…**.
Location-specific keys (timezone, locale) are left out of the export so a theme
can be shared, and a theme that carries a wallpaper can apply it on import if you
ask for it. Embedded fonts are installed into the theme cache when you apply the
theme and registered again on every start, so the widget renders in the theme's
font after a Plasma restart.

The community gallery is described by
[`community_themes/themes.json`](community_themes/themes.json) and downloaded on
demand. To publish a theme, see
[`community_themes/README.md`](community_themes/README.md).

## Translations

The interface ships in English (source), French, German and Spanish, and the
three catalogs are complete. To add a language:

1. Copy `translate/template.pot` to `translate/<lang>.po`
2. Translate it — Poedit, Lokalize or any gettext editor will do
3. Refresh the template and your catalog: `bash translate/merge.sh`
4. Compile: `bash translate/build.sh`, which writes
   `contents/locale/<lang>/LC_MESSAGES/plasma_applet_<id>.mo`
5. Commit the `.po` and the generated `.mo`, then open a pull request

CI runs `msgfmt --check` on every catalog and fails when a committed `.mo` no
longer matches its `.po`.

## Logs

Everything the widget and the settings panel do is appended to
`~/.cache/modernreclock/reclock.log`, in every build, debug lines included:

```
timestamp [level] [category] message
```

The file rotates to `reclock.log.1` once it passes 4 MB.

```bash
tail -f ~/.cache/modernreclock/reclock.log
```

## Development

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

This produces `build/libmodernreclock_backend.so`. The plugin id and the version
are read from `metadata.json`, so nothing else needs editing when the package is
renamed or bumped.

The unit tests cover the zip reader, the clock formatting and the theme font
handling; they are off by default because the widget itself only needs the `.so`:

```bash
cmake -S . -B build -DMODERNRECLOCK_BUILD_TESTS=ON
cmake --build build --parallel
(cd build && ctest --output-on-failure)
```

| Path | Contents |
|---|---|
| `contents/ui/` | QML: the widget (`main.qml`), settings pages, theme dialogs |
| `contents/config/` | KCFG schema (`main.xml`) and the settings tabs (`config.qml`) |
| `contents/locale/` | compiled translations |
| `src/` | C++ backend: clock model, theme manager, wallpaper, fonts, preview, logger |
| `scripts/` | install, packaging and staging helpers |
| `translate/` | `.pot` template, `.po` catalogs, merge and build scripts |
| `community_themes/` | theme index, previews and archives |

CI builds the backend and runs the unit tests, lints every QML file with
`qmllint` and every shell script with `shellcheck`, validates `metadata.json` and
`main.xml`, checks that the version matches, and compiles the translations —
failing if a catalog has an untranslated string.

## Troubleshooting

**"C++ plugin not installed" in the settings** — the backend is missing from the
Qt QML path. Re-run the installer, or copy `libmodernreclock_backend.so` and
`qmldir` into `~/.local/share/plasma/plasmoids/com.github.YoannDev90.modernreclock/contents/code/`,
then restart Plasma.

**The widget stays blank or shows an old version after an update** — Plasma kept
the previous package. Reinstall with `kpackagetool6 -t Plasma/Applet -u <archive>`
and restart plasmashell.

**A setting seems stuck** — use the reset button of the matching section in the
**Global** and element pages, or remove the `modernreclock` entry from
`~/.config/plasma-org.kde.plasma.desktop-appletsrc`.

**Something else** — read `~/.cache/modernreclock/reclock.log` first, then open an
issue with the last lines and your Plasma and Qt versions.

## Community Themes

<!-- COMMUNITY_THEMES_START -->

<p align="center">
<a href="https://raw.githubusercontent.com/YoannDev90/KDE-Modern-reClock/main/community_themes/themes/theme.zip"><img src="https://raw.githubusercontent.com/YoannDev90/KDE-Modern-reClock/main/community_themes/previews/theme.png" width="300" alt="Theme"></a>
</p>
<!-- COMMUNITY_THEMES_END -->

## License

This project is licensed under the [GNU General Public License v3.0](LICENSE).
