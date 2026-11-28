# PicoLab UI Redesign — Design Plan

## Subject & Audience
**Product:** Professional desktop IDE for Raspberry Pi Pico (RP2040/RP2350) development  
**Audience:** Embedded engineers, firmware developers, hardware hobbyists, educators  
**Primary Job:** Write, build, flash, debug firmware; visualize peripherals; simulate circuits

---

## Design Principles

1. **Technical clarity over decoration** — Every visual choice serves information hierarchy
2. **Dark-theme native** — Engineers expect dark backgrounds; light theme as secondary
3. **Monospace-first** — Code, registers, memory addresses, terminal output all demand monospace
4. **High information density** — Dockable panels, compact toolbars, no wasted space
5. **Hardware vernacular** — Colors reference PCB silkscreen, solder mask, trace copper, LED indicators

---

## Color Palette (Dark Theme — Primary)

| Token | Hex | Role | Hardware Reference |
|-------|-----|------|-------------------|
| `--bg-deep` | `#0D0F11` | Window/dock background | Bare FR4 substrate |
| `--bg-elevated` | `#14181C` | Panels, toolbars, menus | Solder mask |
| `--bg-hover` | `#1C2229` | Hover states | Slightly lighter mask |
| `--fg-primary` | `#E8EBEF` | Primary text | Silkscreen white |
| `--fg-muted` | `#7A848E` | Secondary text, labels | Faded silkscreen |
| `--fg-dim` | `#4A525A` | Disabled, placeholders | Etched copper |
| `--accent-copper` | `#C87A3E` | Primary actions, links | Exposed copper trace |
| `--accent-copper-dim` | `#9A5E2E` | Pressed/active states | Oxidized copper |
| `--status-ok` | `#2E8B57` | Success, connected | Green power LED |
| `--status-warn` | `#D4A82E` | Warnings, building | Amber status LED |
| `--status-err` | `#C0392B` | Errors, failed | Red fault LED |
| `--border-subtle` | `#2A3038` | Dividers, panel edges | Via/pad outline |
| `--border-focus` | `#C87A3E` | Focus rings, active tab | Copper trace highlight |
| `--selection` | `#3A4A5A` | Text selection | Subtle highlight |

**Light Theme (Secondary)** — Inverted luminance, same hue relationships:
- `--bg-deep`: `#F5F6F7` (clean PCB)
- `--bg-elevated`: `#FFFFFF` (white solder mask)
- `--fg-primary`: `#1A1D21` (dark silkscreen)
- `--accent-copper`: `#A05E2E` (darker copper for contrast on white)

---

## Typography

| Role | Font | Size | Weight | Line Height |
|------|------|------|--------|-------------|
| UI Text (menus, labels, tree items) | `IBM Plex Sans` / `Inter` / system sans | 13px | 400/500 | 1.4 |
| Monospace (code, console, registers) | `JetBrains Mono` / `Fira Code` / `Monospace` | 12px | 400 | 1.5 |
| Headings (welcome, dialog titles) | `IBM Plex Sans` | 20px | 600 | 1.2 |
| Small data (line numbers, status bar) | `JetBrains Mono` | 11px | 400 | 1.3 |

**No all-caps labels. No gradient text. No decorative italics.**

---

## Layout Concept

```
┌─────────────────────────────────────────────────────────────────┐
│ Menu Bar (compact, 28px)                                        │
├─────────────────────────────────────────────────────────────────┤
│ Toolbar Row (32px)  [File] [Edit] [Build] [Flash] [View] [Tools]│
├──────────┬────────────────────────────────────────┬────────────┤
│          │                                        │            │
│ Project  │         Editor Tabs (central)          │ Peripheral │
│ Explorer │  ┌──────────────────────────────────┐  │   View     │
│  (280px) │  │  main.c                    ●  ✕  │  │  (300px)   │
│          │  ├──────────────────────────────────┤  │            │
│  ▼ src/  │  │  #include <stdio.h>              │  │  ▼ GPIO    │
│     main.c│  │  #include "pico/stdlib.h"       │  │     Pin 0  │
│     CMake │  │                                   │  │     Pin 1  │
│  ▼ lib/  │  │  int main() {                     │  │     ...    │
│  ▼ test/ │  │      stdio_init_all();            │  │  ▼ I2C0    │
│          │  │      while (1) {                  │  │     0x68   │
│          │  │          gpio_toggle(PICO_LED);   │  │  ▼ UART0   │
│          │  │          sleep_ms(500);           │  │     TX/RX  │
│          │  │      }                            │  │            │
│          │  │  }                                │  │            │
│          │  └──────────────────────────────────┘  │            │
├──────────┴────────────────────────────────────────┴────────────┤
│ Output Console / Problems / Serial Monitor (tabbed, 200px)     │
├─────────────────────────────────────────────────────────────────┤
│ Status Bar (24px)  [Ready]  Ln 42, Col 12  ● Build: Success    │
└─────────────────────────────────────────────────────────────────┘
```

**Alignment:** Left-aligned throughout. Toolbar icons + text. Status bar: left status, right technical data.

---

## Component-Specific Design

### Menu Bar
- Height: 28px, background `--bg-elevated`, border-bottom `--border-subtle`
- Text: `--fg-primary`, hover `--bg-hover`, no rounded corners
- Separators: `--border-subtle`, 1px

### Toolbars
- Height: 32px, background `--bg-elevated`, border-bottom `--border-subtle`
- Buttons: 28x28px icon + 8px padding, `--fg-primary`, hover `--bg-hover`
- Active/checked: bottom border 2px `--accent-copper`
- Group separators: 1px `--border-subtle` vertical, 8px margin

### Editor
- Background: `--bg-deep`
- Line numbers: `--fg-dim`, width auto, right-aligned, 12px padding right
- Current line highlight: `--bg-elevated` (subtle, no border)
- Selection: `--selection`
- Cursor: `--accent-copper`, 2px wide, blinking
- Bracket match: underline `--accent-copper`
- Whitespace chars: `--fg-dim` at 0.3 opacity

### Dock Widgets (Project Explorer, Peripheral View, Output)
- Title bar: 26px, `--bg-elevated`, border-bottom `--border-subtle`
- Title text: `--fg-muted`, 12px, uppercase tracking 0.5px (ONLY place for caps)
- Content: `--bg-deep`, tree/table items 24px height
- Hover: `--bg-hover`, selected: `--bg-hover` + left border 3px `--accent-copper`
- No rounded corners on any dock widget

### Output Console / Problems / Serial Monitor (Bottom Tabbed)
- Tab bar: 26px, `--bg-elevated`, border-top `--border-subtle`
- Tabs: `--fg-muted` inactive, `--fg-primary` active, no rounded corners
- Active tab: bottom border 2px `--accent-copper`
- Console text: `JetBrains Mono` 12px, `--fg-primary`
- Error lines: `--status-err` left border 3px
- Warning lines: `--status-warn` left border 3px
- Build progress: subtle inline `--accent-copper` bar

### Status Bar
- Height: 24px, `--bg-elevated`, border-top `--border-subtle`
- Segments: `--fg-primary` text, `--fg-muted` labels
- Build status indicator: 8px colored circle (ok/warn/err colors)
- No gripper, no size grip

### Dialogs (Settings, Project Wizard, About)
- Background: `--bg-elevated`, border 1px `--border-subtle`
- Title bar: 36px, `--bg-elevated`, border-bottom `--border-subtle`
- Buttons: 32px height, 16px horizontal padding
  - Primary: `--accent-copper` bg, `#0D0F11` text, no border
  - Secondary: transparent, `--fg-primary`, border `--border-subtle`
  - Hover primary: `--accent-copper-dim`, hover secondary: `--bg-hover`
- Inputs: `--bg-deep` bg, `--border-subtle` border, `--border-focus` focus
- Checkboxes/radios: custom, `--accent-copper` accent

### Welcome View
- Centered card, max-width 640px, padding 48px
- Background: `--bg-elevated`, border 1px `--border-subtle`
- Logo/icon: 64px, `--accent-copper`
- Title: 28px, `--fg-primary`, weight 600
- Subtitle: 14px, `--fg-muted`
- Action buttons: full-width, 40px height, primary style
- Recent projects: list, 40px rows, hover `--bg-hover`

---

## Motion & Interaction

- **Zero decorative animation** — No fade-in, slide-up, bounce
- **Functional only:**
  - Dock widget drag: live preview, no animation
  - Tab switch: instant
  - Menu open: instant (Qt default)
  - Hover transitions: 80ms ease-out (background only)
  - Focus ring: instant appearance
- **Respects `prefers-reduced-motion`** — All transitions disabled

---

## Accessibility

- Contrast ratios: All text ≥ 4.5:1 (WCAG AA)
- Focus visible: 2px solid `--border-focus` offset 1px on all interactive elements
- Color not sole indicator: Errors have icon + left border + color
- Scalable: Respects system font size, minimum 11px monospace

---

## What This Avoids (Anti-Patterns)

| Pattern | Why Not Here |
|---------|-------------|
| Warm cream bg + terracotta accent | Reads as AI default, not technical tool |
| Near-black + acid green | "Hacker" aesthetic, not professional IDE |
| Rounded cards everywhere | Reduces density, wastes space |
| Gradient washes | Decoration without function |
| ALL-CAPS eyebrow labels | Only for dock titles (technical convention) |
| Soft shadows (rgba(0,0,0,.1)) | No elevation metaphor in dense IDE |
| Numbered step markers (01/02/03) | Not a wizard flow |
| Spaced em-dash labels | Not a marketing page |

---

## Implementation Approach

1. **Single QSS file** — `resources/styles/picolab.qss` loaded at startup
2. **CSS custom properties** (Qt 6 supports via `qproperty-`) for theme switching
3. **No inline styles** — All styling in QSS
4. **Widget subclasses only where needed** — Custom title bars, tab bars
5. **Palette-based fallback** — QSS enhances, doesn't replace palette

---

## Risk & Unknowns

- **Qt 6 QSS limitations** — Some custom properties may need palette hack
- **Native menubar on macOS** — May need separate handling
- **High-DPI scaling** — Test 1.5x, 2x; ensure 1px borders don't disappear
- **Font availability** — Bundle `JetBrains Mono` + `IBM Plex Sans` as resources