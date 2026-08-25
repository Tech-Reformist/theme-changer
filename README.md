#themes-changer

Simple theme-pack selector for the MySpin Cinnamon spin (LMDE 7, Wayland).
Click a card to switch GTK theme, icon theme, cursor theme, Cinnamon theme
and wallpaper in one action. All changes are plain per-user GSettings
writes via libgio — no root, no pkexec.

## Build

    sudo apt install build-essential pkg-config libgtk-3-dev libxapp-dev
    make            # produces ./myspin-themes
    make run

## Packs

Manifests are plain text, one pack per file, `*.conf`, loaded at startup from:

- `/usr/share/myspin-themes/packs`  (system; ships with the spin)
- `~/.config/myspin-themes/packs`   (per-user; same filename overrides system)

Keys: `name`, `gtk-theme`, `icon-theme`, `cursor-theme`, `cinnamon-theme`,
`wallpaper`. See `packs/*.conf` for examples. New packs require restarting
the app (packs are scanned once at launch).

The Advanced tab sets the four themes independently; its dropdowns are
populated by scanning `/usr/share/themes`, `/usr/share/icons`,
`~/.local/share/{themes,icons}`, `~/.themes`, `~/.icons` and
`/usr/share/cinnamon/themes`.

## Notes

- GTK/icon/Cinnamon/wallpaper changes apply live (Cinnamon watches these keys).
- On Wayland, cursor theme changes typically show up in apps started
  afterwards; log out/in to change cursors session-wide.
- The top bar shows which pack matches the current GSettings state on
  launch; if nothing matches exactly it says "No pack active".
- Possible follow-up: mirror cinnamon-settings' `~/.icons/default/index.theme`
  write to make Wayland cursor switching even more reliable.
