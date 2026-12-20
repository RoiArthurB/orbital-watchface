# Orbital

A Pebble Time Steel watchface. Your next 12 hours are an orbit around a wireframe planet: the ship is now, waypoints are your meetings, and the next one is called out with its full title and a countdown.

<p align="center">
  <img src="docs/screenshots/morning.png" width="164" alt="Morning: next event in 1 hour 48, all-day event strip">
  <img src="docs/screenshots/meeting-soon.png" width="164" alt="Two events at 14:00 in 8 minutes">
  <img src="docs/screenshots/night.png" width="164" alt="Night: blue planet, dentist tomorrow">
  <img src="docs/screenshots/free.png" width="164" alt="Nothing in the next 12 hours">
</p>

Pick one of six planets, or a random one each day. Orange by day, blue with city lights at night:

<p align="center"><img src="docs/screenshots/planets.png" alt="The six planets by day and by night"></p>

<sub>Screenshots come from the Pebble emulator (basalt) with sample events, at 2× scale. CI takes fresh ones on every push.</sub>

Two parts:

- `watchface/`: the Pebble watchface in C. Redraws once a minute, no animation loop.
- `android/`: a small companion app. It reads the calendars that DAVx5 (or any sync app) puts in Android's calendar and sends the next events to the watch through Gadgetbridge. It also holds the settings.

## Get the builds

Download `orbital-vX.Y.Z.pbw` and `orbital-companion-vX.Y.Z.apk` from the latest release under **Releases**. Every push also builds both parts in **Actions → Build** (`orbital-watchface` and `orbital-companion`).

## Make a release

Tag `main` and push the tag:

```sh
git tag v1.0.0
git push origin v1.0.0
```

CI builds both parts, runs the emulator and end-to-end tests, then publishes the release with the two files and notes listing the merged pull requests. The tag's version goes into both apps.

Android only updates an app signed with the same key, so sign releases with your own key once:

```sh
keytool -genkeypair -keystore orbital.jks -alias orbital -keyalg RSA -keysize 4096 -validity 10000
base64 -w0 orbital.jks
```

Add three repository secrets under **Settings → Secrets and variables → Actions**: `ANDROID_KEYSTORE` (the base64 output), `ANDROID_KEYSTORE_PASSWORD` and `ANDROID_KEY_ALIAS` (`orbital`). Use the same password for the key when keytool asks. Keep `orbital.jks` safe. Without the secrets, releases are signed with a throwaway debug key, so each new APK has to be installed after uninstalling the old one.

## Install

1. In Gadgetbridge, tap the gear icon on your Pebble's card, open **Developer**, and turn on **Allow 3rd party Android App access**. Then disconnect and reconnect the watch: Gadgetbridge only reads this switch when it connects.
2. Open the `.pbw` file with Gadgetbridge on the phone to install the face.
3. Install the companion APK, open **Orbital**, allow calendar and location access.
4. Pick your planet, distance unit, calendars and waypoint shapes, then tap **Send to watch now**. The line under the button says whether Gadgetbridge accepted it.

The app then refreshes the watch every 30 minutes and whenever a calendar changes.

## Build locally

Watchface (Linux, macOS or WSL), per the [Pebble SDK page](https://developer.repebble.com/sdk/):

```sh
uv tool install pebble-tool        # Python 3.10 to 3.13
pebble sdk install latest
cd watchface
pebble build
pebble install --emulator basalt
```

The face draws text with its own small renderer (the system one needs more stack than a watchface has to spare), from bitmap fonts packed by `tools/fontpack.py`. To change sizes or characters, edit that script and run it once (`pip install freetype-py`).

Companion app (JDK 21 and the Android SDK, or open `android/` in Android Studio):

```sh
cd android
gradle wrapper --gradle-version 9.9.4   # once
./gradlew assembleRelease
```

## Settings

| Setting | Choices | Default |
| --- | --- | --- |
| Planet | Globe, ringed, geodesic, dot sphere, banded, cratered moon, random each day | Globe |
| Spin on wrist flick | On / off | Off |
| Distance bar | Kilometres or steps, with a daily goal | 7 km |
| Day and night | Phone location or manual coordinates | Phone location |
| Calendars | Which calendars to show, and a waypoint shape for each | All visible |

Waypoint colours come from your calendar colours, snapped to the Pebble's 64 colours.

## Credits

The idea of building a very personal watchface came from Jonas Hietala's post [Designing a personal Pebble watchface](https://www.jonashietala.se/blog/2026/06/26/designing_a_personal_pebble_watchface/).

### Fonts

Barlow Condensed, by the Barlow Project Authors, under the SIL Open Font License (`tools/fonts/OFL.txt`).
