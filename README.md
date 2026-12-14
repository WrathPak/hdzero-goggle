# Lumen

My own firmware for HDZero goggles.

I fly a BoxPro, and I wanted more out of it. The best goggle features I'd seen were kept for donors only, so I built my own take on those ideas, then kept going: a new menu, a spectrum scanner, better recording, flight stats, updates straight from GitHub, and a phone app with a live spotter view.

Everything here is free.

<img src="docs/img/goggle_menu.png" width="860" alt="The Lumen menu on the goggles">

## In the goggles

### A new menu

- Rounded panel with a sidebar grouped into six sections: Video Link, Display, Recording, Network, Power and General.
- Inter font, a tighter layout and room for longer pages on the 1080p panel.
- Switches for on/off options, smooth highlights and page changes.
- Dial hints along the bottom, so you always know what scroll, press and hold do.
- A slim status bar with the video link, ELRS, Wi-Fi and a battery symbol.
- Your own wallpaper behind the menu and your own startup logo, read from the SD card.

### Finding a clear channel

- **Spectrum page.** Sweeps 5300–5950 MHz with the analog receiver and shows every video transmitter nearby, HDZero or analog. It lists the clearest race channels and which ones are in use, with peak hold.
- **Recent channel.** Bind it to a goggle button and it flips back through the last channels you flew.

<img src="docs/img/goggle_spectrum.png" width="860" alt="Spectrum page on the goggles">

### Recording

- **MP4s that survive a power cut.** Unplug the battery mid-flight and the clip still plays.
- **Clips named by date, time and channel**, so you can find a flight without opening ten files.
- **Snapshot.** Bind it to a button to save a still picture from the live video.
- **Stops by itself.** A recording you started yourself stops when the video is gone.
- **Pilot logo.** Burn your logo into a corner of the recordings, never into what you see.
- **DVR Tools page.** Logo corner and size, phone access, delete unstarred clips, SD card time left, and your latest flights of the day.
- A faster clip list in Playback.

<img src="docs/img/goggle_dvrtools.png" width="860" alt="DVR Tools on the goggles">

### On screen

- **Flight timer** on the OSD, running while you record.
- **Battery time left** next to the goggles' voltage.

### Wi-Fi and updates

- **Get from GitHub.** On the Updates page, it downloads the newest Lumen release to the SD card. Then choose Update Goggle.
- Wi-Fi comes up about 25 seconds after power-on, and the goggles answer at **lumen.local**.
- Backup Wi-Fi networks and SSH keys are read from the SD card.
- An option to turn Wi-Fi off while you record.

<img src="docs/img/goggle_updates.png" width="860" alt="Updates page on the goggles">

### Fixes

- The ELRS backpack reader no longer eats a whole CPU core for as long as the backpack is on.

## On your phone

Join the goggles to your Wi-Fi (or theirs) and open **lumen.local**. Add it to your home screen and it works like an app.

- **Spotter view.** Your buddy watches what you see, live.
- **Channels and quad profiles.** One tap to change channel, or to switch a whole quad's setup.
- **Spectrum.** Busy and clear channels, and on analog your channel's signal live.
- **Clips and stats.** Watch and download clips, clear out short crash clips, and see flights per day, week and quad with a signal report for each.
- **Settings.** Recording, fans, battery warning, picture presets and a drag-and-drop OSD layout. The goggles also take the phone's clock.

<p>
  <img src="docs/img/phone_live.png" width="200" alt="Phone page: channel, quads and recent channels">
  <img src="docs/img/phone_spotter.png" width="200" alt="Spotter view: the goggles' picture on a phone">
  <img src="docs/img/phone_spectrum.png" width="200" alt="Spectrum on the phone">
  <img src="docs/img/phone_stats.png" width="200" alt="Flight stats on the phone">
</p>

## Goggles

| Goggle | Build | Notes |
| --- | --- | --- |
| BoxPro | `HDZERO_BOXPRO-…bin` | What I fly. Every release is tested on it. |
| Goggle 2 | `HDZERO_GOGGLE2-…bin` | Built from the same code. |
| Goggle 1 | `HDZERO_GOGGLE-…bin` | Built from the same code. No built-in analog receiver, so no spectrum. |

## Install

1. Download the `.bin` for your goggles from [Releases](https://github.com/WrathPak/lumen/releases).
2. Copy it to the root of the SD card.
3. On the goggles, open **Updates** and choose **Update Goggle**.

Already on Lumen? Turn on Wi-Fi with internet (a phone hotspot works), open **Updates**, choose **Get from GitHub**, then **Update Goggle**.

## Thanks

Lumen started from [Ripples' firmware](https://github.com/LVTY-AI/hdzero-goggle), which is built on the open-source [HDZero goggle firmware](https://github.com/hd-zero/hdzero-goggle). Big thanks to Ripples, and to the HDZero team and everyone who has worked on the goggle firmware. MIT licensed, see [LICENSE](LICENSE).
