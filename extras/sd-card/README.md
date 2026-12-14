# Optional SD card extras

Lumen can show a menu wallpaper and a startup logo. Neither ships in the
firmware, so they don't use app space. Copy the `lumen` folder for your goggles
to the root of the SD card:

| Goggles | Copy this folder | Picture size |
|---|---|---|
| BoxPro | `boxpro/lumen` | 1280×720 |
| Goggle 1 and 2 | `goggle-fhd/lumen` | 1920×1080 |

The card should then have `/lumen/wallpaper.jpg` and the other files at its root.

| File | What it does |
|---|---|
| `wallpaper.jpg` | Picture behind the menu. |
| `wallpaper_blur.jpg` | A blurred, darker copy of it, seen through the frosted panel. Both wallpaper files are needed. |
| `startup.jpg` | Full-screen logo shown for a few seconds when the goggles start. |

Remove a file and that feature turns off: no wallpaper means the plain dark panel, and no
`startup.jpg` means no logo. You can use your own pictures if they are the right size and
JPG files. The goggles read them at startup, so restart them after changing the card.

## Pilot logo on recordings

Put PNG files with a transparent background in `/lumen/logos` on the card, then pick one under
**DVR Tools → Pilot Logo**, along with its corner and size. The logo goes into the recording only;
you never see it in the goggles. Any size works: the goggles scale it down. `wrathpak.png` is an
example.

## Backup Wi-Fi networks

The goggles join the network saved in the Wi-Fi menu first. To add fallbacks, such as your phone's
hotspot for downloading clips at the field, create `/lumen/wifi.txt` with one network per line:

```
# network name,password
Brett's iPhone,hotspot-password
Field Router,another-password
```

Network names can't contain commas; passwords can. Up to 8 networks are read, tried in the order
listed. Leave the password empty for an open network.

## Getting clips onto your phone

With Wi-Fi on and **DVR Tools → Phone Download** on, DVR Tools shows an address such as
`http://192.168.4.40`. Open it on a phone on the same network (home Wi-Fi, the goggles' own
hotspot, or the phone's hotspot from `wifi.txt`) to play, download or delete clips.

## Credits

The wallpapers are renders of the "Garagetrack (IlikeBananas-tribute)" whoop course in
[WebFPVSimulator](https://github.com/Mathew-Harvey/WebFPVSimulator), with the WebFPV
branding and the pilot cut-out hidden. They are licensed under the GNU General Public
License v3.0 or later, like the simulator, separately from this firmware.
