# Appearance and layout in Sillage

[Français](themes.fr.md)

Open Settings with **Ctrl+,**. Changes apply immediately. In the **Layout** tab, the player floats at the bottom of the page or is fixed on the frame of the window, above or below the library, in the light of the playing cover. Compact tightens the space between items and keeps their size. Drag the inner edge of navigation to widen it, up to the width of the right panel. Sillage remembers the width, and a double-click on the edge or **Restore defaults** returns to the default. The sidebar button collapses navigation for this session. **Ctrl+K** reopens it for search when supported.

The **Appearance** tab offers Dark, Light and Custom. Choose an accent, or unfold **Font and colors** to replace the font or a single color. Type an installed font family or an opaque color such as `#72e0ce`, then press Enter or the check mark. The arrow in a replaced field goes back to the value of the theme. Reduced keeps short fades and skips sliding, scaling and animated panel movement. Off skips transitions. Speed affects enabled transitions. Artwork and blur have separate switches. Blur applies to the artwork inside Sillage. It needs Qt Quick Effects and an accelerated renderer. Otherwise artwork is displayed without the effect.

### Columns and central glass

**Columns** applies to navigation and the open side panel. **Satin glass** adds a subtle gradient to each column, which fades out around the page. **Solid** uses the **Columns** color of **Font and colors** alone. **Amber and blue** makes the two colours more prominent. The built-in glass uses amber `#fea82f` and blue `#2f85fe`. Change **Accent** and **Reflection** under **Font and colors** to give the glass your own palette. **Tint** controls the columns, the page and the light of a fixed player. **Reflection**, among the options of the glass, controls the second colour on the page.

**Page background from the cover** gives a page the colours of its own cover. A page without one, such as the home page, has those of the song in the player, also during a pause. With an empty player, it has the colours of the theme.

With this switch on, **Columns in the colors of what plays** tints the gradients with the two colours that lead the playing track's cover. They take the place of the accent and the reflection colour. Pausing playback or losing the cover restores the theme colours. Turn it off to keep those colours during playback. The pages still follow the covers.

**Pattern** controls the folds in the central pane independently of the columns.

- **Fixed** remembers a position in the two-minute cycle. Drag **Position** to preview a different point.
- **Random** picks a still pattern when the window opens. It stays in place across pages and tracks. **New pattern** draws another.
- **Animated** moves through the cycle with Full motion and graphics acceleration. Reduced and Off freeze it. Software rendering uses a static gradient.

In Random or Animated, **Keep this pattern** saves the current position and selects Fixed.

## Optional file and recovery

Copy [Lagune](../themes/lagune.json) or [Papier](../themes/papier.json) to `${XDG_CONFIG_HOME:-$HOME/.config}/Sillage/Sillage/theme.json`. Until you explicitly select a mode, Sillage uses Custom when this file exists and Dark otherwise. Custom starts from the built-in base, then applies the file. Dark and Light ignore the file. Saved individual preferences take precedence in all modes, subject to validation.

- **Reload the theme file** or **Ctrl+Shift+R** rereads the file. Creation, replacement, edits and deletion trigger automatic reload.
- **Use the file values** removes local overrides and selects Custom.
- **Restore defaults** selects Dark, restores the floating player and the default width of navigation, and clears local appearance overrides. It leaves the file, account and playback alone.

## Version 2 schema

Use a flat JSON object of at most 64 KiB. Keys are optional and case-sensitive. The first value in each row is the default.

| Key | Accepted values |
|---|---|
| `version` | `2` |
| `base` | `dark`, `light` |
| `playerStyle` | `floating`, `fixed` |
| `playerPosition` | `bottom`, `top`. Only a fixed player can be at the top. A floating one stays at the bottom |
| `columnStyle` | `satin`, `solid`, `duo` |
| `columnTint` | `playback`, `theme` |
| `glassMode` | `fixed`, `random`, `animated` |
| `glassSeed` | `0` by default, integer from 0 to 119999 in milliseconds |
| `tintStrength`, `reflectionStrength` | `65` and `8` by default, integer percentages from 0 to 100 |
| `reflection` | `#2f85fe` by default, an opaque Qt colour. `secondary` controls secondary text |
| `density` | `standard`, `compact` |
| `motion` | `full`, `reduced`, `off` |
| `speed` | `normal`, `fast`, `slow` |
| `progressStyle` | `bar`, `waveform`. The waveform needs an envelope from the source and falls back to the bar |
| `blur`, `showBackdrop` | JSON booleans, both default to true |
| `font` | Installed family with usable metrics, up to 80 characters. Defaults to Noto Sans or the system font |
| `background`, `sidebar`, `surface`, `hover`, `border`, `text`, `secondary`, `accent`, `onAccent`, `focus` | Opaque Qt colors, inherited from the base palette. `hover` fills the covers without a picture and, in a light theme, the columns |

Sillage checks text and accent contrast against surfaces and the artwork overlay (4.5:1), focus contrast (3:1) and text on the accent (4.5:1). It can replace incompatible surfaces together or repair individual colors. Appearance and stderr report rejected values. Invalid documents and unsupported versions fall back to built-in values. A theme cannot load code, QML, fonts or remote resources. Only trusted application code supplies the shared player component.

Version 1 and unversioned files keep compatible colors, fonts and backdrop choices. A light legacy background selects a light base. Geometry, opacity, raw timing, curves and visibility switches such as `showSidebar`, `showPlayer` and `showVolume` are ignored and reported. `sidebarPosition` put navigation on the right in an earlier version and no longer has an effect. Saved compact mode, disabled animations and accent migrate on the first preference write. Legacy visibility flags are discarded. The original theme file is never rewritten.
