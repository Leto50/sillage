# Visual direction for [#10](https://github.com/Leto50/sillage/issues/10)

## Baseline and scope

Start from `baa15e5`. The withdrawn design changed too many elements at once to judge the result. Compare one screen at a time against the same window, data, theme and playback state. Keep the fullscreen player, its shader, controls and interaction timings unchanged.

## What to carry over from fullscreen

- **Composition.** In `ImmersivePlayer.qml`, the artwork and lyrics have separate reading areas. The resting player card reserves space independently of pointer activity. On Home, keep several choices in sight and reserve stable space for titles and actions.
- **Hierarchy.** In `ImmersiveCard.qml`, the track title leads, credits follow, and controls appear without moving the label. Give the first collection a clear reading order. Keep the next collection visible. Preserve source order and provenance.
- **Contrast.** Fullscreen has white text on a controlled dark scene. Browsing uses the user's theme. Give artwork a local boundary and keep the navigation and player independent of changing cover colours.
- **Motion.** Fullscreen uses one reveal value for related controls. Keep Home still at rest, preserve keyboard focus and scroll positions, and avoid automatic rotation.

The [Cider album](https://cider.sh/client/album.webp) and [artist](https://cider.sh/client/artist.webp) views are useful checks for readable separation between artwork, navigation and playback. Sillage's own fullscreen player sets the reference for composition.

## Token audit

| Concern | Existing contract | Home decision |
| --- | --- | --- |
| Typography | `T.family`, `T.title`, `T.heading`, `T.body`, `T.small` | Keep the page title, section title, media name and source distinct. |
| Spacing | `T.gap`, `T.pad`, `T.margin` | Align artwork and labels to the same horizontal edges. Replace fractional shelf spacing with a density-aware interval. |
| Height | `T.dock`, `T.pageTop`, `T.pageBottom` | The page heading currently inherits the player's height. Size it from the text and padding. Preserve playback clearance. |
| Cards | `T.cardMinWidth`, `T.cardCaptionHeight` | The caption reserves four lines even for short labels. Test a separate opening row without changing grids or truncating linked credits. |
| Colour and focus | `T.bg`, `T.text`, `T.dim`, `T.focusRing`, `T.border`, `T.radius` | Use theme colours for text and focus. Do not switch on `T.immersive` outside fullscreen. |
| Interaction | `T.fast`, `T.slow`, `T.curve`, `T.coverScale` | Preserve reduced and disabled motion. Keep action targets stable during hover and focus. |

## Review sequence

Review Home at 900 × 580 and 1440 × 900 first. Check long credits, empty and failed sections, list and grid producers, custom themes, compact density and live recommendations before accepting an implementation. Review the library and details, search, player, queue, lyrics and settings separately after Home. No screen has been approved yet.
