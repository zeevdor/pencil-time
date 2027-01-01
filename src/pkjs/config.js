// The order must match COLORS in src/c/colors.c
var COLORS = [
  { name: 'Black on white', paper: '#ffffff', pencil: '#000000' },
  { name: 'Blue on white', paper: '#ffffff', pencil: '#0000aa' },
  { name: 'Red on white', paper: '#ffffff', pencil: '#aa0000' },
  { name: 'Green on white', paper: '#ffffff', pencil: '#005500' },
  { name: 'Black on light yellow', paper: '#ffffaa', pencil: '#000000' },
  { name: 'Dark blue on light yellow', paper: '#ffffaa', pencil: '#000055' },
  { name: 'White on black', paper: '#000000', pencil: '#ffffff' },
  { name: 'White on dark blue', paper: '#000055', pencil: '#ffffff' }
];

function label(colors) {
  return '<span style="display:inline-block;width:3.2em;margin-right:.7em;border:1px solid #888;' +
    'border-radius:.3em;text-align:center;font-weight:bold;background:' + colors.paper +
    ';color:' + colors.pencil + '">12:34</span>' + colors.name;
}

module.exports = [
  { type: 'heading', defaultValue: 'Pencil Time' },
  {
    type: 'section',
    items: [
      {
        type: 'radiogroup',
        messageKey: 'ANALOG',
        label: 'Face',
        description: 'Settings that the chosen face does not use are hidden.',
        defaultValue: '0',
        options: [
          { label: 'Digital', value: '0' },
          { label: 'Analog', value: '1' }
        ]
      },
      {
        type: 'radiogroup',
        messageKey: 'COLORS',
        label: 'Pencil and paper',
        defaultValue: '0',
        options: COLORS.map(function(colors, index) {
          return { label: label(colors), value: String(index) };
        })
      },
      {
        type: 'toggle',
        messageKey: 'SINGLE_COLOR',
        label: 'Single color',
        description: 'Draws the icons and the temperature in the pencil color too. Only the battery stays green or red.',
        defaultValue: false
      },
      {
        type: 'radiogroup',
        messageKey: 'TIME_FORMAT',
        label: 'Time format',
        defaultValue: '0',
        options: [
          { label: 'Same as watch', value: '0' },
          { label: '12 hour, with AM and PM', value: '1' },
          { label: '24 hour', value: '2' }
        ]
      },
      {
        type: 'radiogroup',
        messageKey: 'ICON_POSITION',
        label: 'Icons',
        defaultValue: '0',
        options: [
          { label: 'Right of the numbers', value: '0' },
          { label: 'Left of the numbers', value: '1' }
        ]
      },
      {
        type: 'radiogroup',
        messageKey: 'WRITING',
        label: 'Writing animation',
        description: 'Writes the time by hand, and the shoe prints walk meanwhile. Every minute writes only ' +
          'the digits that changed, and uses more battery. Not during Quiet Time.',
        defaultValue: '0',
        options: [
          { label: 'Off', value: '0' },
          { label: 'Every hour', value: '1' },
          { label: 'Every minute', value: '2' }
        ]
      }
    ]
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Show' },
      { type: 'toggle', messageKey: 'SHOW_STEPS', label: 'Steps', defaultValue: true },
      {
        type: 'toggle',
        messageKey: 'SHOW_HEART_RATE',
        label: 'Heart rate',
        defaultValue: true    // Hidden on the Round 2 by index.js, it has no sensor
      },
      {
        type: 'slider',
        messageKey: 'AGE',
        label: 'Your age',
        description: 'Only for the color of the heart rate: green, amber and red for light, moderate ' +
          'and hard effort, blue below 50. It is not medical advice. Your age stays on your phone and watch.',
        defaultValue: 30,
        min: 10,
        max: 100
      },
      { type: 'toggle', messageKey: 'SHOW_BATTERY', label: 'Battery', defaultValue: true },
      {
        type: 'toggle',
        messageKey: 'SHOW_WEATHER',
        label: 'Temperature',
        description: 'The weather comes from the Pebble app, for your first weather location there. Shows -- ' +
          'if there is nothing from the last 3 hours. On the Pebble Round 2 the digital face also has a weather icon.',
        defaultValue: false
      }
    ]
  },
  { type: 'submit', defaultValue: 'Save' }
];
