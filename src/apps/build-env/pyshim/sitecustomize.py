# Debian's Pillow 9 takes font file names only as str; myNBT's build passes a pathlib.Path (newer Pillow accepts it).
try:
    from PIL import ImageFont
    _truetype = ImageFont.truetype
    def truetype(font=None, *args, **kwargs):
        if hasattr(font, '__fspath__'):
            font = font.__fspath__()
        return _truetype(font, *args, **kwargs)
    ImageFont.truetype = truetype
except ImportError:
    pass
