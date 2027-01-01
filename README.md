# Pencil Time

![Pencil Time](screenshots/banner.png)

A digital or analog watchface for the Pebble Round 2 (`gabbro`, 260 x 260) and the Pebble Time 2 (`emery`, 200 x 228) that looks handwritten in soft pencil.

![The eight color choices](screenshots/colors.png)

![The analog face on both watches](screenshots/analog.png)

![12 hour time on the Pebble Round 2](screenshots/12_hour.png)

![24 and 12 hour time on the Pebble Time 2](screenshots/time_2.png)

## What it shows

Choose the digital or the analog face in the settings.

### Digital

- **Middle:** the time, in 24 hour format, or in 12 hour format with a small AM or PM, after the digits on the Round 2 and below them on the Time 2.
- **Above:** weekday, day and month, in English.
- **Weather, if you turn on the temperature:** the temperature in °C or °F, above the date on the Round 2 and next to the battery on the Time 2. The number's color goes from blue for cold to red for hot. The Round 2 also shows an icon, such as sun, clouds, rain or snow, and a moon on clear nights.
- **Below:** today's steps, the latest heart rate (Time 2 only, the Round 2 has no sensor), and the battery. Each shading line is 10%. The shading is green, and red from 20% down.

The time can also be written by hand, every hour or every minute, while the shoe prints walk. This animation is off by default, and does not run during Quiet Time.

What you turn off leaves no hole, the rest moves to fill the space. The time and the date stay in place.

There are 10 versions of each digit, so the digits of 11:11 are all different.

### Analog

A dial with slanted numbers and shaded pencil hands, and always the date.

- **Round 2:** also the steps, and the temperature if you turn it on. They move out of the way of the hands, and the date and the steps are opposite each other when there is room.
- **Time 2:** also the steps, heart rate, battery and temperature, in the corners around the dial.

### Heart rate color

Only on the Time 2, on both faces. The number is blue below 50, and green, amber or red for light, moderate or hard effort. In between it has the pencil color. The limits depend on the age in the settings. It is not medical advice.

## Privacy

The watchface reads today's step count from Pebble Health, and on the Time 2 also the latest heart rate, and shows them on the watch. It does not read the ones you turn off, and does not ask for extra heart rate measurements. The phone part shows the settings page and sends your choices to the watch.

The weather is off until you turn on the temperature. Then the phone part reads the temperature, the condition, and the times of sunrise and sunset from the Pebble app's own weather, for your first weather location there, and sends the temperature and the condition to the watch. It asks again every hour. That is what the Location permission is for, the watchface does not read your position. The Health permission is for the steps and the heart rate.

Your age is only used for the color of the heart rate, and stays on your phone and watch.

The watch keeps your choices and the last weather. The watchface itself has no internet access and sends nothing to anyone. The Pebble app gets the weather from the service you chose there.

It shows `--` instead of the steps if Health is off, and instead of the heart rate if there is no measurement from the last 15 minutes. Weather that is 3 hours old also becomes `--`.

## Settings

Open the watchface's settings in the Pebble phone app.

- **Face:** digital (the default) or analog. Settings that the chosen face does not use are hidden.
- **Pencil and paper:** eight color combinations. The default is black on white.
- **Single color:** draws the icons and the temperature in the pencil color too. Off by default. The battery stays green or red.
- **Time format (digital only):** same as the watch (the default), 12 hour with AM and PM, or 24 hour.
- **Icons (digital only):** right of the numbers (the default), or left of them.
- **Writing animation (digital only):** off (the default), every hour, or every minute. Every minute uses more battery.
- **Show:** turns the steps, the heart rate (Time 2 only), the battery and the temperature on or off. All are on by default, except the temperature. The analog face of the Round 2 has no battery. The temperature also turns on the weather icon on the digital face of the Round 2. It needs a version of the Pebble app with plugins (2.0 or newer), and a weather location there.
- **Your age (Time 2 only):** for the color of the heart rate. The default is 30.

To add a color combination, add it to `COLORS` in both `src/c/colors.c` and `src/pkjs/config.js`, in the same order.

## Build

Needs the [Pebble SDK](https://developer.repebble.com/). Built with SDK 4.44, and tested on a Pebble Round 2. The Pebble Time 2 version was only tested in the emulator so far, so feedback from owners is welcome.

```
npm install
pebble build
pebble install --emulator gabbro    # or emery
```

`src/c/handwriting.c` holds the strokes. `tools/make_handwriting.py` makes it from the original files, and is only needed to change the handwriting. `src/c/numbers.c` holds the numbers of the analog dial, made by `tools/make_numbers.py` from the font.

## Credits

### Handwriting

Both sets are licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Keep this credit wherever you publish the watchface, such as in the store description. The strokes were scaled, smoothed and reduced to fewer points, and the pencil texture was added.

- **Digits:** writer 36 of [Pen-Based Recognition of Handwritten Digits](https://archive.ics.uci.edu/dataset/81/pen+based+recognition+of+handwritten+digits), E. Alpaydin and F. Alimoglu, UCI Machine Learning Repository. (Writer 6 in the test file.)
- **Letters:** writer 35 of [UJI Pen Characters (Version 2)](https://archive.ics.uci.edu/dataset/177/uji+pen+characters+version+2), F. Prat, M. J. Castro, D. Llorens, A. Marzal and J. M. Vilar, UCI Machine Learning Repository.

The shoe prints, heart, battery and weather icons were drawn for this watchface and are not from these sets.

### Numbers of the analog dial

They come from the font [Lobster Two](https://fonts.google.com/specimen/Lobster+Two) Bold Italic, Copyright (c) 2011, Pablo Impallari and Igino Marini, under the [SIL Open Font License 1.1](licenses/OFL.txt). They were turned into small pictures with four shades.

### Settings page

The settings page uses [Clay](https://github.com/pebble-dev/clay), MIT license.

## License

The code is under the [GNU General Public License v3.0](LICENSE). The handwriting data in `src/c/handwriting.c` comes from the two CC BY 4.0 sets credited above, and the dial numbers in `src/c/numbers.c` from a font under the [SIL Open Font License 1.1](licenses/OFL.txt).
