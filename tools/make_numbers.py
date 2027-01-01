"""Makes src/c/numbers.c, the numbers of the analog dial (needs numpy and pillow).

Usage: python3 make_numbers.py LobsterTwo-BoldItalic.ttf src/c/numbers.c

The font is from https://fonts.google.com/specimen/Lobster+Two
"""
import math, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

font_file, out_file = sys.argv[1:]

# Screen size, height of the middle of the dial, distance of the numbers from it, and font size
WATCHES = [('EMERY', 200, 228, 101, 73, 33), ('GABBRO', 260, 260, 130, 97, 42)]


def levels(number, width, height, middle, radius, size):
    """The whole screen with one number, from 0 for paper to 3 for dark."""
    image = Image.new('L', (width, height))
    angle = number * math.pi / 6
    position = (width / 2 + radius * np.sin(angle), middle - radius * np.cos(angle))
    ImageDraw.Draw(image).text(position, str(number), font=ImageFont.truetype(font_file, size), fill=255, anchor='mm')
    return np.digitize(np.array(image), [60, 120, 185])


with open(out_file, 'w') as out:
    out.write('// Made by tools/make_numbers.py from the font Lobster Two Bold Italic by Pablo Impallari,\n'
              '// SIL Open Font License 1.1.\n#include "numbers.h"\n\n')
    for i, (watch, *sizes) in enumerate(WATCHES):
        out.write(f'#{"elif" if i else "if"} defined(PBL_PLATFORM_{watch})\nconst DialNumber DIAL_NUMBERS[12] = {{\n')
        data = []
        for number in range(1, 13):
            pixels = levels(number, *sizes)
            ys, xs = np.nonzero(pixels)
            x, y, w, h = xs.min(), ys.min(), xs.max() - xs.min() + 1, ys.max() - ys.min() + 1
            out.write(f'    {{ {{ {{ {x}, {y} }}, {{ {w}, {h} }} }}, {len(data)} }},\n')
            for row in pixels[y:y + h, x:x + w]:
                row = [*row, 0, 0, 0]
                data += [row[j] << 6 | row[j + 1] << 4 | row[j + 2] << 2 | row[j + 3] for j in range(0, w, 4)]
        lines = '\n'.join('    ' + ' '.join(f'{byte},' for byte in data[j:j + 28]) for j in range(0, len(data), 28))
        out.write(f'}};\nconst uint8_t DIAL_NUMBER_DATA[] = {{\n{lines}\n}};\n')
    out.write('#endif\n')
