"""Browse the world map in a private 1280x720 campaign display."""
import ctypes as c
import ctypes.util
import io
import re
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


def travel(game, destination, *, arrival_notice=None):
    game.key('F4')
    time.sleep(.9)

    def next_place():
        pos = game.mark()
        game.key('Page_Down')
        return game.wait(pos, r'M9 native map selection index=(\d+) name=([^\r\n]+)', 12)

    for _ in range(2):
        game.click(198, 600)  # World map tab, below the map viewport.
        time.sleep(.7)
        try:
            selection = next_place()
        except TimeoutError:
            continue
        break
    else:
        raise RuntimeError('World map could not be opened')

    seen = set()
    while True:
        index, name = selection[1], selection[2]
        if index in seen:
            raise RuntimeError(f'Cannot find {destination}')
        seen.add(index)
        if name == destination:
            break
        selection = next_place()

    pos = game.mark()
    game.key('Return')
    time.sleep(.8)
    game.click(640, 361)
    result = game.wait(pos, r'Fast travelled to (.+?) \(', 100)
    if result[1] != destination:
        raise RuntimeError(f'Wrong destination {result[1]}')
    if arrival_notice:
        after_travel = game.mark()
        if arrival_notice not in game.since(pos):
            event = game.wait(after_travel, r'Course player |' + re.escape(arrival_notice), 90)
            if event[0] == 'Course player ':
                return
        time.sleep(2)
        game.key('Return')
    game.wait(game.mark(), 'Course player ', 90)
