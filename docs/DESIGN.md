# ZENO OS — Desktop Design System

The desktop arrives in Phase 8; the Phase 1 boot screen already uses
these tokens so the identity is consistent from the first frame.

## Color tokens

| Token | Hex | Use |
|-------|-----|-----|
| Background | `#0A1128` | Deep navy app/desktop background |
| Panel | `#111C3A` | Cards, log panel, window surfaces |
| Accent | `#00E5FF` | Electric cyan highlights, focus, brand |
| Text | `#E8EEF7` | Primary text |
| Dim | `#8FA3BF` | Secondary text |
| Success | `#2EE6A8` | OK states |
| Error | `#FF5470` | Errors, panic, exceptions |

Kernel constants: `ZENO_COLOR_*` in `kernel/include/zeno/console.h`.

## Principles

- Independent identity: not a Windows or macOS copy.
- Clean typography, minimal iconography, consistent 8px spacing grid.
- Rounded modern windows (Phase 8), light + dark themes.
- Accessible contrast (text/background ≥ 7:1 for body text),
  full keyboard navigation, visible focus rings in accent color.
- Responsive window resizing; damage-rectangle rendering.

## Boot screen (Phase 1, implemented)

Accent bar, large `ZENO OS` wordmark, subtitle, and a panel with the
kernel log — the same layout language the desktop will reuse.
