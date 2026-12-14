# Lumen

My own firmware for HDZero goggles.

I fly a BoxPro, and I wanted more out of it. Ripples' firmware is great, but some of its best ideas were kept for donors only. So I built my own take on those ideas, then kept going: a phone page that runs the goggles, a live spotter view, a spectrum scanner, flight stats, quad profiles and a cleaner menu.

Lumen is built on [Ripples' firmware](https://github.com/LVTY-AI/hdzero-goggle), which is built on the official [HDZero goggle firmware](https://github.com/hd-zero/hdzero-goggle). Everything here is free.

<p>
  <img src="docs/img/phone_live.png" width="240" alt="Phone page: channel, quads and recent channels">
  <img src="docs/img/phone_spotter.png" width="240" alt="Spotter view: the goggles' picture on a phone">
  <img src="docs/img/phone_spectrum.png" width="240" alt="Spectrum on the phone">
</p>

## What it does

### From your phone

Join the goggles to your Wi-Fi (or theirs) and open **lumen.local**. Add it to your home screen and it works like an app.

- **Spotter view.** Your buddy watches what you see, live, on their phone. Tap the video for full screen.
- **Channels.** Pick HDZero or analog channels with one tap, and jump back to the last few you flew.
- **Quad profiles.** Save a quad's channel, OSD, audio and logo, then switch the whole setup with one tap.
- **Spectrum.** See which channels are busy and which are clear, and tap a clear one to switch. On analog it shows your channel's signal live and sweeps the band when you ask.
- **Record.** Start and stop recording, and see the goggles' battery, time left and temperature.
- **Clips.** Watch, star, download and delete clips, and clear out the short crash clips.
- **Stats.** Flights today, this week and all time, per quad, with a signal report for each flight.
- **Settings.** Recording, pilot logo, fans, battery warning, picture presets for sun, overcast or dusk, and a drag-and-drop OSD layout.
- **Clock.** The goggles take the phone's time, so clips get the right date.
- **Updates.** The page tells you when a new Lumen release is out.

<img src="docs/img/phone_stats.png" width="240" alt="Flight stats on the phone">

### On the goggles

- **A cleaner menu.** Grouped sidebar, Inter font, switches for on/off options, dial hints, and your own wallpaper and startup logo from the SD card.
- **Spectrum page.** A live sweep of 5300–5950 MHz with the clearest race channels and what's in use.
- **DVR Tools.** Burn your pilot logo into recordings (never into what you see), turn the phone page on or off, delete unstarred clips, and see today's latest flights.
- **Flight timer** on the OSD, and **battery time left** next to the voltage.
- **Still pictures** from the live video.
- **Clips named by date, time and channel**, MP4 recordings that survive a power cut, and an option to stop recording when the video drops.
- **Updates from GitHub.** Get from GitHub on the Updates page downloads the newest release to the SD card.
- **Wi-Fi.** Joins backup networks listed on the SD card and comes up within about 25 seconds of power-on. It can also turn itself off while you record.

<p>
  <img src="docs/img/goggle_spectrum.png" width="420" alt="Spectrum page on the goggles">
  <img src="docs/img/goggle_dvrtools.png" width="420" alt="DVR Tools on the goggles">
</p>

### Under the hood

- Fixed an old bug where the ELRS backpack reader ate a whole CPU core for as long as the backpack was on.
- Faster clip list, faster boot to Wi-Fi, and a phone page that stays connected.

## Goggles

| Goggle | Build | Notes |
| --- | --- | --- |
| BoxPro | `HDZERO_BOXPRO-…bin` | What I fly. Every release is tested on it. |
| Goggle 2 | `HDZERO_GOGGLE2-…bin` | Built from the same code. |
| Goggle 1 | `HDZERO_GOGGLE-…bin` | Built from the same code. No built-in analog receiver, so no spectrum. |

## Install

1. Download the `.bin` for your goggles from [Releases](https://github.com/WrathPak/hdzero-goggle/releases).
2. Copy it to the root of the SD card.
3. On the goggles, open **Updates** and choose **Update Goggle**.

Already on Lumen? Turn on Wi-Fi with internet (a phone hotspot works), open **Updates**, choose **Get from GitHub**, then **Update Goggle**.

<img src="docs/img/goggle_updates.png" width="420" alt="Updates page on the goggles">

## Thanks

Thanks to the HDZero team and everyone who has worked on the goggle firmware, and to Ripples for the firmware Lumen grew out of. MIT licensed, see [LICENSE](LICENSE).
