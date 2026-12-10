# Dad Jokes for PebbleOS

A charming, highly configurable Pebble smartwatch app that delivers a healthy dose of groans right to your wrist. Version 1.8.0 upgrades delivery scheduling with up to 3 specific daily times, an optional **Pause During Work / School** midday break with per-day checkboxes for Random Window mode, and a **Manual Only (Off)** mode, alongside improved font-size spacing, offline date-driven **Holiday Mode**, an at-a-glance favorites indicator with previous-joke history, preview-only tune cycling, and full offline built-in joke support across classic and modern Pebble hardware.

## Features

* **Universal Hardware Support:** Cleanly laid out for all Pebble models—including classic rectangular displays and round screens on Chalk (Pebble Time Round) and Gabbro (Core Devices Pebble Round 2), plus touch support where available.
* **Offline Built-In Joke Library:** Over 1,000 built-in dad jokes plus 10 dedicated seasonal holiday packs are stored directly on the watch so you can read jokes even without a Bluetooth connection.
* **Automatic Holiday Mode & Limit:** Automatically switches to themed jokes (both on-watch and in Timeline pins) during 10 seasonal windows—Halloween (Oct), Thanksgiving (Nov), Christmas (Dec 1–25), New Year's (Dec 26–Jan 3), Valentine's Day (Feb 8–14), St. Patrick's Day (Mar 11–17, with Pi Day taking precedence on Mar 14), Easter (6 days prior through Easter Sunday, computed dynamically), Star Wars Day (May 4), and Father's Day (6 days prior through the 3rd Sunday of June). Toggleable in Settings with an optional **Holiday Joke Limit** (per day or per hour) so seasonal packs last longer, preserves your place in the main deck, and yields automatically when **Custom Only** roster mode is selected.
* **Favorite & Custom Joke Rosters:** A bottom-center heart indicator on every watch shows whether the current joke is favorited (filled) or not (hollow). **Long-press Select** (or tap the heart on touch-enabled watches) to favorite/unfavorite built-in and holiday jokes—truly custom jokes added in Settings stay protected from accidental removal on the watch. Choose between Built-In Only, Mix Built-In & Custom, or Custom Only.
* **PebbleOS Timeline Integration:** Opt-in to receive a daily "Joke of the Day" pushed directly to your Pebble Timeline for a quick laugh without opening the app.
* **Flexible Delivery Schedules:**
  * *Specific Time(s):* Set up to **3 exact daily times** (e.g., 7:30 AM before school and 6:00 PM at dinner) to receive your jokes.
  * *Random Window + Work/School Pause:* Specify a block of time (e.g., 7:00 AM to 8:59 PM) and choose either hourly or per-day delivery frequency. Optionally toggle **Pause During Work / School** (e.g., pause 9:00 AM to 4:00 PM on selected days, defaulting to Mon–Fri) to automatically deliver jokes before and after work/school while running all day on days off—including non-standard work weeks.
  * *Manual Only (Off):* Disable scheduled wakeups completely and read jokes on demand (or via Timeline pins only).
* **Quiet Time Aware:** Automatically respects your Pebble's system-wide Quiet Time (Do Not Disturb). Scheduled wakeups during Quiet Time skip displaying and alerting and quietly reschedule the next joke.
* **Flexible Input, History, Timeout & Flick-to-Dismiss:** Scroll long jokes with **Up/Down** (or drag on touch displays), press **Select** for the next joke, **long-press Up** to step back to previous jokes from the current session, and exit anytime with **Back**, a configurable auto-timeout, or **Wrist-Flick to Dismiss**.
* **Light & Dark Mode + Font Sizing:** Choose between Light and Dark themes and four default font sizes (Small, Medium, Large, Extra Large), plus an optional **Dynamic Font Size (Swipe)** toggle on touchscreen watches to swipe right/left to zoom text larger or smaller on the fly.
* **Custom Polyphonic Audio Alerts:** Exclusively for Emery hardware with built-in speakers (Pebble Time 2 / Core Time 2). Choose your punchline alert, or set it to "Random" (with a 1-hour anti-repeat guarantee), and **long-press Down** to preview all standard and seasonal tunes without changing your saved setting:
  * Standard: Classic Digital Beep, Ba-Dum-Tss, Fart, Circus March, Super Mario Bros Theme, Mexican Hat Dance, The Legend of Zelda Theme
  * Seasonal (when Holiday Mode is active): *Jingle Bells*, *We Wish You a Merry Christmas*, *Deck the Halls* (Christmas); *Toccata & Fugue*, *In the Hall of the Mountain King* (Halloween); *Turkey in the Straw* (Thanksgiving); *Auld Lang Syne* (New Year's); *Imperial March* (Star Wars Day) — automatically paired with holiday jokes in Random mode or selectable directly in Settings during their holiday window.
* **Volume Override:** Override the default system volume directly inside the app's settings.

## Usage

1. Open the app from your Pebble launcher (or let scheduled wakeups launch it automatically).
2. Use the **Up** and **Down** buttons (or touch-drag) to scroll longer jokes.
3. Press **Select** (middle button) to advance to the next joke.
4. **Long-press Up** to go back to previous jokes from the current session.
5. **Long-press Select** (or tap the bottom-center heart icon on touch watches) to favorite or unfavorite the current built-in/holiday joke (truly custom jokes stay protected and can be managed in Settings).
6. On speaker-equipped watches, **long-press Down** to preview the available alert tunes without altering your saved sound setting.
7. **Flick your wrist**, press **Back**, or wait for the auto-timeout to return to your watchface.

*Note: Built-in jokes work completely offline on the watch. An active Bluetooth connection is only needed to load custom jokes, save favorites, sync settings, or push Timeline pins.*

## Configuration

All settings are managed via the Pebble mobile app using Pebble Clay:
1. Open the Pebble app on your phone.
2. Navigate to your Apps list and select **Dad Jokes**.
3. Tap **Settings**.
4. Customize your schedule, timeout, audio alert, volume override, theme, font size, wrist-flick behavior, and custom/favorite jokes.
5. Tap **Save Settings** to sync your changes to the watch. Saved settings also refresh automatically whenever the app opens while connected to your phone.

## Compatibility

Fully compatible with PebbleOS 3.0+ and 4.x (including PebbleOS 4.47+ manifest v2 permissions). Built and tested across **Aplite**, **Basalt**, **Chalk**, **Diorite**, **Emery**, **Flint**, and **Gabbro**.

## Development & AI Assistance

This app was developed with AI-assisted coding following the Pebble developer workflow in [Building with AI Coding Agents](https://developer.repebble.com/guides/ai-agents/). All changes are reviewed, compiled against the Pebble SDK across all 7 target platforms (`aplite`, `basalt`, `chalk`, `diorite`, `emery`, `flint`, `gabbro`), and verified on hardware/emulator before release.

## License

Open-source under the MIT License.
