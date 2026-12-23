"""Apply the Tour pixel layout to artwork from the Native PC checkout."""
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter

# Native/src/original_mode_menu.cpp, records in original mode order.
# Native scene, title, additive glow, title center scaled to 240, width.
ROWS = ((16, 7, 11, 147, 169), (17, 8, 13, 108, 157), (15, 6, 9, 150, 166))
SCALE = Image.Resampling.LANCZOS


def pack(im):
    rgba = np.asarray(im.convert('RGBA'), dtype=np.uint16)
    r, g, b, alpha = np.moveaxis(rgba, 2, 0)
    rgb = ((r*31+127)//255) | (((g*31+127)//255)<<5) | (((b*31+127)//255)<<10)
    return np.where(alpha >= 128, rgb, 0x8000).astype('<u2').tobytes()


def header(mode, common):
    strip = common[3].resize((240, 29), SCALE).crop((0, 0, 240, 24)).convert('RGB')
    title = mode[18].crop(mode[18].getbbox()).resize((172, 17), SCALE)
    strip.paste(title, (12, 3), title)
    return pack(strip)


def banner(mode, row, selected):
    scene, title, glow, center, width = row
    strip = mode[scene].convert('RGB').resize((240, 32), SCALE)
    if selected:
        # The original overlays its glow using additive blending.
        effect = mode[glow].convert('RGB').resize((width+26, 32), SCALE)
        light = Image.new('RGB', strip.size)
        light.paste(effect, (center-effect.width//2, 0))
        strip = ImageChops.add(strip, light, scale=1.1)
    else:
        strip = ImageEnhance.Brightness(strip).enhance(0.42)
        width = width * 77 // 100
    logo = mode[title].crop(mode[title].getbbox())
    logo = logo.resize((width, 21 if selected else 16), SCALE)
    if not selected:
        logo = ImageEnhance.Brightness(logo).enhance(0.76)
    strip.paste(logo, (center-width//2, 16-logo.height//2), logo)
    draw = ImageDraw.Draw(strip)
    if selected:
        draw.line((0, 0, 239, 0), '#ffb727')
        draw.line((0, 31, 239, 31), '#ff8a12')
        draw.polygon(((0, 2), (13, 15), (0, 29)), '#fa5214')
        draw.polygon(((0, 5), (10, 15), (0, 26)), '#fff375')
    else:
        draw.line((0, 31, 239, 31), '#23314b')
    return pack(strip)


def digits(common):
    # 5 x 2 digit cells in the S00 texture bank. Retain a transparent marker
    # for the C overlay and use the separate red sheet below five seconds.
    for atlas in (1, 2):
        for i in range(10):
            x, y = 51 * (i % 5), 48 * (i // 5)
            cell = common[atlas].crop((x, y, x+51, y+48))
            yield pack(cell.resize((15, 15), SCALE))


def packed(im):
    a=np.array(im,dtype=np.uint16)
    rgb=(a[:,:,:3]*31+127)//255
    rgb=rgb[:,:,0]|(rgb[:,:,1]<<5)|(rgb[:,:,2]<<10)
    rgb[a[:,:,3]<95]=0x8000
    assert np.any(rgb!=0x8000)
    return rgb.astype('<u2').tobytes()


def emblem(item):
    tex,size=item
    assert size==(96,64)
    im=Image.new('RGBA',(52,29))
    im.paste(tex.resize((43,29),Image.Resampling.LANCZOS),(4,0))
    return packed(im)


def wordmark(item):
    tex,size=item
    assert size==(256,32)
    tex=tex.crop(tex.getbbox())
    tex.thumbnail((118,16),Image.Resampling.LANCZOS)
    im=Image.new('RGBA',(126,18),'white')
    im.alpha_composite(tex,((im.width-tex.width)//2,(im.height-tex.height)//2))
    return packed(im)


def miniature(item):
    tex,size=item
    assert size==(160,80)
    tex=tex.resize((48,24),Image.Resampling.LANCZOS)
    # A narrow blue-grey rim separates near-black paint from the dark menu.
    a=tex.getchannel('A')
    rim=a.filter(ImageFilter.MaxFilter(3)).point(lambda v: min(255, v*0.54))
    im=Image.new('RGBA',tex.size,(67,87,125))
    im.putalpha(rim)
    im.alpha_composite(tex)
    return packed(im)
