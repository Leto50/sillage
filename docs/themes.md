# Appearance and layout in Sillage

[Français](themes.fr.md)

Open Settings with **Ctrl+,**. Changes apply immediately. Layout places the player above or below the library, either floating inside the page or fixed across the full window. Navigation can sit on either side. Standard and Compact adapt the grids and controls together. Drag the inner edge of navigation to widen it, up to the width of the right panel. Sillage remembers the width, and a double-click on the edge or **Restore defaults** returns to the default. The sidebar button collapses navigation for this session. **Ctrl+K** reopens it for search when supported.

Appearance offers Dark, Light and Custom. Choose an accent or enter an opaque color such as `#72e0ce` in a color field. Enter the installed font family name, then press Enter or Apply. An empty field and Use theme clear that override. Reduced keeps short fades and skips sliding, scaling and animated panel movement. Off skips transitions. Speed affects enabled transitions. Artwork and blur have separate switches. Blur applies to the artwork inside Sillage. It needs Qt Quick Effects and an accelerated renderer. Otherwise artwork is displayed without the effect.

## Optional file and recovery

Copy [Lagune](../themes/lagune.json) or [Papier](../themes/papier.json) to `${XDG_CONFIG_HOME:-$HOME/.config}/Sillage/Sillage/theme.json`. Until you explicitly select a mode, Sillage uses Custom when this file exists and Dark otherwise. Custom starts from the built-in base, then applies the file. Dark and Light ignore the file. Saved individual preferences take precedence in all modes, subject to validation.

- **Reload theme** or **Ctrl+Shift+R** rereads the file. Creation, replacement, edits and deletion trigger automatic reload.
- **Use file defaults** removes local overrides and selects Custom.
- **Restore defaults** selects Dark, restores the floating bottom player and left navigation, and clears local appearance overrides. It leaves the file, account and playback alone.

## Version 2 schema

Use a flat JSON object of at most 64 KiB. Keys are optional and case-sensitive. The first value in each row is the default.

| Key | Accepted values |
|---|---|
| `version` | `2` |
| `base` | `dark`, `light` |
| `playerStyle` | `floating`, `fixed` |
| `playerPosition` | `bottom`, `top` |
| `sidebarPosition` | `left`, `right` |
| `density` | `standard`, `compact` |
| `motion` | `full`, `reduced`, `off` |
| `speed` | `normal`, `fast`, `slow` |
| `progressStyle` | `bar`, `waveform`. The waveform needs an envelope from the source and falls back to the bar |
| `blur`, `showBackdrop` | JSON booleans, both default to true |
| `font` | Installed family with usable metrics, up to 80 characters. Defaults to Noto Sans or the system font |
| `background`, `sidebar`, `surface`, `hover`, `border`, `text`, `secondary`, `accent`, `onAccent`, `focus` | Opaque Qt colors, inherited from the base palette |

Sillage checks text and accent contrast against surfaces and the artwork overlay (4.5:1), focus contrast (3:1) and text on the accent (4.5:1). It can replace incompatible surfaces together or repair individual colors. Appearance and stderr report rejected values. Invalid documents and unsupported versions fall back to built-in values. A theme cannot load code, QML, fonts or remote resources. Only trusted application code supplies the shared player component.

Version 1 and unversioned files keep compatible colors, fonts, positions and backdrop choices. A light legacy background selects a light base. Geometry, opacity, raw timing, curves and visibility switches such as `showSidebar`, `showPlayer` and `showVolume` are ignored and reported. Saved compact mode, disabled animations and accent migrate on the first preference write. Legacy visibility flags are discarded. The original theme file is never rewritten.
