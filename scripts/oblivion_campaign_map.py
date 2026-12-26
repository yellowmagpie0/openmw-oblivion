"""Use the map's place list in a private 1280x720 campaign display."""
import ctypes as c
import ctypes.util
from difflib import SequenceMatcher
import io
from itertools import product
import subprocess
import time


def screen():
    from PIL import Image
    win = subprocess.check_output(['xdotool', 'search', '--onlyvisible', '--name', 'OpenMW'],
                                  text=True, timeout=10).splitlines()[-1]
    image = Image.open(io.BytesIO(subprocess.check_output(['import', '-window', win, 'png:-'], timeout=10)))
    if image.size != (1280, 720):
        raise RuntimeError(f'Unexpected window size {image.size}')
    return image


class Text:
    def __init__(self):
        lib = c.CDLL(ctypes.util.find_library('tesseract'))

        def bind(name, result, *args):
            func = getattr(lib, 'Tess' + name)
            func.restype, func.argtypes = result, args
            return func

        ptr, num = c.c_void_p, c.c_int
        self.delete = bind('BaseAPIDelete', None, ptr)
        self.image = bind('BaseAPISetImage', None, ptr, c.c_char_p, num, num, num, num)
        self.text = bind('BaseAPIGetUTF8Text', ptr, ptr)
        self.release = bind('DeleteText', None, ptr)
        self.api = bind('BaseAPICreate', ptr)()
        if bind('BaseAPIInit3', num, ptr, c.c_char_p, c.c_char_p)(self.api, None, b'eng'):
            self.delete(self.api)
            raise RuntimeError('Install English Tesseract data')
        self.segment = bind('BaseAPISetPageSegMode', None, ptr, num)

    def read(self, im, mode=7):
        self.segment(self.api, mode)
        from PIL import Image, ImageOps
        gray = ImageOps.invert(ImageOps.grayscale(im))
        gray = ImageOps.autocontrast(gray.resize((im.width * 3, im.height * 3), Image.Resampling.BICUBIC))
        self.image(self.api, gray.tobytes(), gray.width, gray.height, 1, gray.width)
        raw = self.text(self.api)
        if not raw:
            raise RuntimeError('Text recognition failed')
        try:
            return c.string_at(raw).decode().strip()
        finally:
            self.release(raw)


def matches_place(destination, label):
    target, text = destination.lower(), label.lower()
    # Long district names are clipped at the right edge. The first
    # 30 characters still include the distinctive district or university.
    if target.startswith('imperial city') and len(target) > 32 and len(text) >= 30:
        target, text = target[:30], text[:30]
    # The wide map font loses the descender of y at the row boundary.
    # Only repair aligned glyphs in names of the same length.
    if len(target) == len(text):
        text = ''.join('y' if a == 'y' and b in 'ui' else b for a, b in zip(target, text))
    score = SequenceMatcher(None, target, text).ratio()
    if score <= .90:
        return False
    # Both Cheydinhal gates can clear the threshold. OCR sometimes reads
    # "East" as "Gast", so compare alternatives instead of requiring exact text.
    for first, second in (('east', 'west'), ('west', 'east'), ('north', 'south'), ('south', 'north')):
        if target.endswith(' ' + first + ' gate'):
            alternative = target.removesuffix(first + ' gate') + second + ' gate'
            return score > SequenceMatcher(None, alternative, text).ratio()
    return True


def travel(game, destination):
    reader = Text()
    try:
        game.key('Tab')
        time.sleep(.6)
        for _ in range(6):
            game.x('mousemove', 660, 410)
            time.sleep(.3)
            # Include the left edge of the wider Oblivion W.
            button = screen().crop((1170, 239, 1245, 258))
            label = ''.join(ch for ch in reader.read(button).lower() if ch.isalpha())
            if label not in ('world', 'local'):
                # Separate gold lettering from bright snow behind the translucent button.
                from PIL import ImageChops
                red, _, blue = button.convert('RGB').split()
                gold = reader.read(ImageChops.subtract(red, blue))
                label = ''.join(ch for ch in gold.lower() if ch.isalpha())
            if max(SequenceMatcher(None, label, mode).ratio() for mode in ('world', 'local')) < .72:
                # Line segmentation can discard the entire button on a bright background.
                label = ''.join(ch for ch in reader.read(button, 8).lower() if ch.isalpha())
            if SequenceMatcher(None, label, 'local').ratio() >= .72:
                break
            if SequenceMatcher(None, label, 'world').ratio() >= .72:
                game.click(1212, 247)
        else:
            raise RuntimeError(f'Map mode unavailable ({label})')
        game.click(1147, 51)
        game.x('mousemove', 1050, 159, 'click', '--repeat', 60, '--delay', 16, 4, 'mousemove', 660, 400)
        for _ in range(22):
            time.sleep(.45)
            image = screen()
            # At the scroll limit the last page can be offset by a partial row.
            rows = (*range(76, 257, 18), 250, 232)
            # Scrolling and font metrics can move the baseline one pixel.
            for offset, y in product((1, 0), rows):
                label = reader.read(image.crop((822, y-8+offset, 1142, y+9+offset)))
                if matches_place(destination, label):
                    pos = game.mark()
                    game.click(935, y)
                    game.click(1213, 53)
                    game.click(612, 372)
                    result = game.wait(pos, r'Fast travelled to (.+?) \(', 100)
                    if result[1] != destination:
                        raise RuntimeError(f'Wrong destination {result[1]}')
                    game.wait(game.mark(), 'Course player ', 90)
                    return
            game.x('mousemove', 1050, 159, 'click', '--repeat', 8, '--delay', 25, 5, 'mousemove', 660, 400)
        raise RuntimeError(f'Cannot find {destination}')
    finally:
        reader.delete(reader.api)
