# Pencil Time

![Pencil Time](screenshots/banner.png)

A digital watchface for the Pebble Round 2 (`gabbro`, 260 x 260) and the Pebble Time 2 (`emery`, 200 x 228) that looks handwritten in soft pencil.

![The eight color choices](screenshots/colors.png)

![12 hour time on the Pebble Round 2](screenshots/12_hour.png)

![24 and 12 hour time on the Pebble Time 2](screenshots/time_2.png)

## What it shows

- **Middle:** the time, in 24 hour format, or in 12 hour format with a small AM or PM, after the digits on the Round 2 and below them on the Time 2.
- **Above:** weekday, day and month, in English.
- **Below:** today's steps, the latest heart rate (Time 2 only, the Round 2 has no sensor), and the battery. Each shading line is 10%. The shading is green, and red from 20% down.

There are 10 versions of each digit, so the digits of 11:11 are all different.

## Privacy

The watchface reads today's step count from Pebble Health, and on the Time 2 also the latest heart rate, and shows them on the watch. It does not ask for extra heart rate measurements. The phone part only shows the settings page and sends your choices to the watch. Nothing else is stored, and nothing goes to the internet. It shows `--` instead of the steps if Health is off, and instead of the heart rate if there is no measurement from the last 15 minutes.

## Settings

Open the watchface's settings in the Pebble phone app.

- **Pencil and paper:** eight color combinations. The default is black on white.
- **Time format:** same as the watch (the default), 12 hour with AM and PM, or 24 hour.
- **Icons:** right of the numbers (the default), or left of them.

To add a color combination, add it to `COLORS` in both `src/c/main.c` and `src/pkjs/config.js`, in the same order.

## Build

Needs the [Pebble SDK](https://developer.repebble.com/). Built with SDK 4.44, and tested on a Pebble Round 2. The Pebble Time 2 version was only tested in the emulator so far, so feedback from owners is welcome.

```
npm install
pebble build
pebble install --emulator gabbro    # or emery
```

`src/c/handwriting.c` holds the strokes. `tools/make_handwriting.py` makes it from the original files, and is only needed to change the handwriting.

## Handwriting credits

Both sets are licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Keep this credit wherever you publish the watchface, such as in the store description. The strokes were scaled, smoothed and reduced to fewer points, and the pencil texture was added.

- **Digits:** writer 36 of [Pen-Based Recognition of Handwritten Digits](https://archive.ics.uci.edu/dataset/81/pen+based+recognition+of+handwritten+digits), E. Alpaydin and F. Alimoglu, UCI Machine Learning Repository. (Writer 6 in the test file.)
- **Letters:** writer 35 of [UJI Pen Characters (Version 2)](https://archive.ics.uci.edu/dataset/177/uji+pen+characters+version+2), F. Prat, M. J. Castro, D. Llorens, A. Marzal and J. M. Vilar, UCI Machine Learning Repository.

The shoe prints, heart and battery were drawn for this watchface and are not from these sets.

The settings page uses [Clay](https://github.com/pebble-dev/clay), MIT license.

## License

The code is under the [GNU General Public License v3.0](LICENSE). The handwriting data in `src/c/handwriting.c` comes from the two CC BY 4.0 sets credited above.
