# Unic Brand & App Icon Pack

## Colours
| Name | Hex | Use |
|---|---|---|
| Unic Violet | `#5B4BFF` | Primary accent, leaf, buttons, links |
| Violet Light | `#7A6BFF` | Gradient end, hover |
| Void | `#05050A` | Main dark background |
| Surface | `#0E0B1C` | Cards, panels on dark |
| Mist | `#E4E4EE` | White gradient end, borders on light |
| White | `#FFFFFF` | Logo on dark, text on dark |
| Ink | `#0B0B14` | Logo / text on light |

## Logo usage
- Use `*-white` / colour versions on dark backgrounds, `*-dark` on light backgrounds.
- `mono-white` / `mono-black` are for single-colour printing, stamps, embossing, watermarks.
- Clear space: keep at least the width of the "n" stem (about 1/12 of the wordmark width) free on all sides.
- Minimum sizes: wordmark 80 px wide (digital), glyph 16 px. Below 48 px use the small-size icon variants already built into the favicon/ICO files.
- Don't stretch, rotate, recolour the leaf, add shadows or place on busy backgrounds.

## Folder guide
- `logo/svg`, `logo/png` – wordmark and glyph (U mark) in colour, dark, mono-white, mono-black.
- `icons/masters` – SVG/PNG master icons (desktop, mobile).
- `icons/desktop/windows` – `unic.ico`, PNGs 16-512, MSIX/Store tiles, splash.
- `icons/desktop/macos` – `unic.icns`, `unic.iconset`, 1024 PNG (824 tile + shadow, Apple template).
- `icons/desktop/linux` – hicolor PNG set + scalable SVG.
- `icons/desktop/electron`, `icons/desktop/tauri` – drop-in icon folders.
- `icons/mobile/ios/AppIcon.appiconset` – every iPhone/iPad size + `Contents.json` + 1024 App Store icon (opaque, no alpha).
- `icons/mobile/android/res` – legacy, round, adaptive background/foreground/monochrome (themed icon) for every density + adaptive XML. `play-store-icon-512.png` for Google Play.
- `icons/web` – favicon.ico/svg, apple-touch-icon, PWA icons (incl. maskable), `site.webmanifest`, `head-snippet.html`, `og-image.png`.
- `banners` – OG, GitHub social preview, X/Twitter, LinkedIn, Facebook, YouTube, README (dark + light), Product Hunt.
- `splash` – universal/iPhone/Android splash screens, Android 12 splash icon.
- `installer` – Windows NSIS/Inno Setup images (BMP), macOS DMG background (@1x/@2x).
- `social` – avatars.
- `brand-sheet.png` – one-page overview.

## Quick use
**Android:** copy `icons/mobile/android/res/*` into `app/src/main/res/`.
**iOS (Xcode):** replace `Assets.xcassets/AppIcon.appiconset` with the provided folder.
**Web:** copy `icons/web/*` to your site root and paste `head-snippet.html` into `<head>`.
**Electron (electron-builder):** put `icons/desktop/electron/*` in your `build/` folder.
**Tauri:** copy `icons/desktop/tauri/*` into `src-tauri/icons/`.
