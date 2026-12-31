// The order must match COLORS in src/c/main.c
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
        messageKey: 'COLORS',
        label: 'Pencil and paper',
        defaultValue: '0',
        options: COLORS.map(function(colors, index) {
          return { label: label(colors), value: String(index) };
        })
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
      }
    ]
  },
  { type: 'submit', defaultValue: 'Save' }
];
