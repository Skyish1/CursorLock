# CursorLock Design System (`DESIGN.md`)

> Visual system blending **Apple** (continuous-curvature squircle geometry, gallery restraint, typographic hierarchy) × **Linear / Raycast** (monochrome dark surface ladder, 1px micro-hairlines, tactile keycaps).

## 1. Design Philosophy

- **Monochrome Gallery Restraint**: 95% of every view is neutral monochrome surface and crisp ink. Color is never decorative — it appears strictly to convey live lock state (status dot + whisper tint), active switches, and keyboard focus.
- **Apple Continuous Curvature (Squircle)**: Every card, button, segmented pill, search input, checkbox, and keycap uses G2 continuous-curvature cubic Bézier superellipse corners (`cornerSmoothing ≈ 0.6`) rather than circular arcs, eliminating visual "elbows" where straight edges meet curves.
- **Tactile Motion, Zero Idle Cost**: Tab transitions (`220ms EaseOutCubic` horizontal glide + cross-fade), segmented thumb glide, and switch thumb/color interpolation (`160ms EaseOutCubic`) run at ~60fps during interaction and immediately kill the animation timer once settled (`0 Hz` idle).
- **Near-Zero Resident Memory**: Direct2D and DirectWrite are dynamically loaded on first window presentation and fully torn down (along with offscreen DIBs, cached bitmaps, and icon pixel buffers) whenever minimized to the tray, followed by `HeapCompact` and working-set trimming.

---

## 2. Semantic Color System (Default Dark + Optional Light / Follow System)

All foreground/background text pairs satisfy **WCAG AA (≥ 4.5:1)**.

### Dark Mode (Default)

| Token | Hex / RGBA | Role |
|---|---|---|
| `Canvas` | `#0A0A0C` | Window canvas & Win11 DWM titlebar (`DWMWA_USE_IMMERSIVE_DARK_MODE=1`) |
| `Card` | `#141417` | Grouped card surface (`r = 14 DIP` squircle) |
| `CardElevated` | `#1B1B1F` | Secondary controls, segmented track, search field, keycaps |
| `CardHover` | `#222228` | Row / button hover fill |
| `CardPress` | `#2A2A32` | Pressed surface |
| `CardBorder` | `#24242A` | 1px card & control hairline border |
| `TopHighlight` | `rgba(255,255,255,0.06)` | 1px subtle top edge gleam on dark cards & segmented thumb |
| `Divider` | `#202026` | Inset 1px divider between rows |
| `TextPrimary` | `#F5F5F7` | Titles, process names, primary labels (`17.5:1`) |
| `TextSecondary` | `#98989D` | Window titles, subtitles, group headers (`6.8:1`) |
| `TextTertiary` | `#7A7A82` | Offline rows, placeholders, disabled glyphs (`4.7:1`) |
| `PrimaryBtnBg` | `#F5F5F7` (Hover `#FFFFFF`, Press `#DCDCE2`) | Monochrome Apple primary CTA |
| `PrimaryBtnFg` | `#0A0A0C` | Ink on primary CTA |
| `Accent` | `#0A84FF` | Checked checkbox fill & keyboard focus ring |
| `SwitchOn` / `Off` | `#30D158` / `#32323A` | Apple pill switch track |
| `StatusOk` | Dot `#30D158` / Fg `#4ADE80` / Pill `rgba(48,209,88,0.13)` | Locked |
| `StatusWarn` | Dot `#FF9F0A` / Fg `#FFB340` / Pill `rgba(255,159,10,0.13)` | Unlocked / Target not running / Risky hotkey |
| `StatusOff` | Dot `#FF453A` / Fg `#FF6961` / Pill `rgba(255,69,58,0.13)` | Disabled / No target |
| `StatusIdle` | Dot `#8E8E93` / Fg `#AEAEB2` / Pill `rgba(142,142,147,0.14)` | Idle |

### Light Mode (Optional / Follow System)

| Token | Hex / RGBA | Role |
|---|---|---|
| `Canvas` | `#F5F5F7` | Window canvas & Win11 DWM titlebar (`DWMWA_USE_IMMERSIVE_DARK_MODE=0`) |
| `Card` | `#FFFFFF` | Grouped card surface (`r = 14 DIP` squircle) |
| `CardElevated` | `#EBEBF0` | Segmented track, search field, keycaps |
| `CardHover` | `#F2F2F7` | Row / button hover fill |
| `CardPress` | `#E5E5EC` | Pressed surface |
| `CardBorder` | `#E3E3E8` | 1px hairline border |
| `Divider` | `#ECECF1` | Inset 1px divider |
| `TextPrimary` | `#1D1D1F` | Primary ink (`16.8:1`) |
| `TextSecondary` | `#5E5E66` | Secondary ink (`6.5:1`) |
| `TextTertiary` | `#6E6E73` | Tertiary / offline ink (`5.1:1`) |
| `PrimaryBtnBg` | `#1D1D1F` (Hover `#333338`, Press `#000000`) | Monochrome Apple primary CTA |
| `PrimaryBtnFg` | `#FFFFFF` | Ink on primary CTA |
| `Accent` | `#0071E3` | Checked checkbox fill & keyboard focus ring |
| `SwitchOn` / `Off` | `#34C759` / `#D1D1D6` | Apple pill switch track |
| `StatusOk` | Dot `#28A745` / Fg `#1B7F3A` / Pill `#EAF7EE` | Locked |
| `StatusWarn` | Dot `#F59E0B` / Fg `#9A5B00` / Pill `#FFF4E0` | Warn |
| `StatusOff` | Dot `#E53935` / Fg `#C62828` / Pill `#FDECEC` | Off |
| `StatusIdle` | Dot `#8E8E93` / Fg `#5E5E66` / Pill `#EFEFF4` | Idle |

---

## 3. Geometry & Typography

- **Font stack (Native Win32 ClearType at exact physical pixel size — zero GDI+ transform blur)**:
  - **English & Numeric/Keycaps**: `Segoe UI Variable Text` (`400 Regular`) + native optical `Segoe UI Variable Text Semibold` (`600`, auto-fallback `Segoe UI` / `Segoe UI Semibold` on Win10 — zero faux-bold).
  - **Simplified Chinese**: `Microsoft YaHei UI` (`400 Regular` for body/subtitles/inactive segments/secondary buttons; `700 Bold` reserved strictly for active tab, primary CTA, active segment, and section titles) paired with `Segoe UI Variable Text Semibold` for numeric steppers and keycaps.
- **Measured Cap-Height Optical Centering**: On font init / DPI change, each font renders a live probe (`H0` / `设H`) onto a scratch DIB to measure true visible ink vertical midpoint `capMid` (excluding asymmetric descenders & internal leading), centering every pill, button, tab, stepper, and badge to **`±1 px`** across 100%–250% DPI.
- **Scale**: Body/Row `13.0 DIP Regular`, Tabs/Buttons `12.2 DIP Regular/Semibold`, Numeric Steppers/Keycaps `11.8 DIP Semibold`, Section Headers `11.5 DIP Semibold`, Subtitles `11.5 DIP Regular`, Segmented Pills & Badges `11.2 DIP Regular/Semibold`.
- **Squircle radii**: Cards `16 DIP` exact Apple $G^2$ continuous curvature ($\kappa(0)\equiv 0$, $\kappa(1)\equiv 1/r$), Segmented Track `10 DIP` (Thumb `8 DIP`), Buttons `10 DIP`, Steppers `8 DIP`, Checkboxes `5.5 DIP`, Keycaps `6.5 DIP`, Switches & Status Badges `full pill`.
- **Window sizing**: `440 DIP` fixed width, `640 DIP` default height (fits all 3 settings cards including Language row and risky-hotkey warning without scrollbar), `468 DIP` minimum height, vertically resizable.

---

## 4. Layout & Interaction Principles

- **Lock View**:
  1. Compact centered segmented control (`锁定 | 设置`) with smooth gliding thumb.
  2. **Hero Status Card**: subtle status radial aura + crisp vector glyph + monochrome status pill + subtitle + animated Apple master switch + real-measured keycap hotkey strip.
  3. **Target Process Card**: pinned **checked targets first** (running → offline), then other running apps; integrated top search bar (`Ctrl+F` or click to filter live, clear button `×`); clean empty-state guidance when no match.
  4. Compact bottom toolbar: `刷新` · `+ 添加程序…` (monochrome primary) · `清空`.
- **Settings View**:
  - Instant-apply grouped cards: **解锁热键** / **外观与行为** (includes `主题外观：深色 | 浅色 | 跟随系统` 3-segment control + 5 animated switches) / **检测频率** (animated/tactile steppers).
