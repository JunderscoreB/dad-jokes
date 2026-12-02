# Dad Jokes for PebbleOS

A charming, highly configurable Pebble smartwatch app that delivers a healthy dose of groans right to your wrist. Version 1.6.3 brings improved settings reliability, preview-only tune cycling, modern PebbleOS manifest v2 permissions, and full offline built-in joke support across classic and modern Pebble hardware.

## Features

* **Universal Hardware Support:** Cleanly laid out for all Pebble models—including classic rectangular displays and round screens on Chalk (Pebble Time Round) and Gabbro (Core Devices Pebble Round 2), plus touch support where available.
* **Offline Built-In Joke Library:** Over 1,100 built-in dad jokes are stored directly on the watch so you can read jokes even without a Bluetooth connection.
* **Favorite & Custom Joke Rosters:** Long-press **Select** (or tap the heart icon on touch-enabled watches) to save any joke to your favorites list, or paste your own custom jokes (one per line) in the Pebble app settings. Choose between Built-In Only, Mix Built-In & Custom, or Custom Only.
* **PebbleOS Timeline Integration:** Opt-in to receive a daily "Joke of the Day" pushed directly to your Pebble Timeline for a quick laugh without opening the app.
* **Flexible Delivery Schedules:**
  * *Specific Time:* Set an exact time (e.g., 12:30 PM) to receive your daily joke.
  * *Random Window:* Specify a block of time (e.g., 9:00 AM to 5:59 PM) and choose either hourly or per-day delivery frequency. The app schedules wakeups at randomized, staggered intervals.
* **Quiet Time Aware:** Automatically respects your Pebble's system-wide Quiet Time (Do Not Disturb). Scheduled wakeups during Quiet Time skip displaying and alerting and quietly reschedule the next joke.
* **Flexible Input, Timeout & Flick-to-Dismiss:** Scroll long jokes with **Up/Down** (or drag on touch displays), press **Select** for the next joke, and exit anytime with **Back**, a configurable auto-timeout, or **Wrist-Flick to Dismiss**.
* **Light & Dark Mode + Font Sizing:** Choose between Light and Dark themes and four font sizes (Small, Medium, Large, Extra Large).
* **Custom Polyphonic Audio Alerts:** Exclusively for Emery hardware with built-in speakers (Pebble Time 2 / Core Time 2). Choose your punchline alert, or set it to "Random" (with a 1-hour anti-repeat guarantee), and long-press **Up/Down** to preview tunes without changing your saved setting:
  * Classic Digital Beep
  * Ba-Dum-Tss (Rimshot)
  * Fart
  * Circus March (Entrance of the Gladiators)
  * Super Mario Bros Theme
  * Mexican Hat Dance
  * The Legend of Zelda Theme
* **Volume Override:** Override the default system volume directly inside the app's settings.

## Usage

1. Open the app from your Pebble launcher (or let scheduled wakeups launch it automatically).
2. Use the **Up** and **Down** buttons (or touch-drag) to scroll longer jokes.
3. Press **Select** (middle button) to advance to the next joke.
4. **Long-press Select** (or tap the bottom-left heart icon on touch watches) to add the current joke to your Favorites / Custom list.
5. On speaker-equipped watches, **long-press Up or Down** to preview the available alert tunes without altering your saved sound setting.
6. **Flick your wrist**, press **Back**, or wait for the auto-timeout to return to your watchface.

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

## License

Open-source under the MIT License.
