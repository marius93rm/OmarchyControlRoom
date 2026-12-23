# Omarchy Control Room

- This is a personal native Qt Quick/C++ app for the iMac running Omarchy.
- Keep all seven modules visible in the maximized work area. The Hyprland top bar reserves 48 px and must remain visible.
- The dashboard is opened manually. Do not add an autostart entry or change Omarchy's global configuration.
- Follow the active Omarchy palette live. Keep the requested Italian interface as the app's own language preference.
- Network work must be asynchronous and each source must fail independently with a visible timestamp and status.
- Never put personal API keys, Navidrome credentials, listening records, RSS cache contents, or account names in this repository.
- Use `bin/build` and `bin/test` from this project directory. For visual checks use `omarchy agent look app`; do not launch the long-running desktop app from an agent shell.
- Keep `config/*.example.json` free of secrets. Webcam URLs and RSS feeds supplied by Marius belong in the local user configuration.
