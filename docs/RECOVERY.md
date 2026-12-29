# If something sounds wrong

1. **Bypass.** The power button in the mixer, or `pawdioctl bypass on`. Streams go straight to the device.
2. **Undo**, or **Effects › Back to flat**.
3. **Recover.** Works without the interface, and when the engine hangs:

   ```sh
   pawdioctl recover
   ```

   It stops both programs, sets the processing settings aside as
   `config.json.before-recovery-<date>`, and tells you which device plays now. Volumes, names and
   profiles are kept. To go back, quit Pawdio and rename the copy to `config.json`.

4. Still silent? The problem is outside Pawdio:

   ```sh
   systemctl --user restart wireplumber pipewire pipewire-pulse
   ```

Nothing needs to be undone in PipeWire, WirePlumber or Plasma: Pawdio does not change their files.

## Removing Pawdio

```sh
pawdioctl recover
sudo pacman -R pawdio
rm -r ~/.config/pawdio ~/.config/autostart/org.pawdio.Pawdio.desktop   # optional: your settings
```
