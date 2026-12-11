"""Build the SF2 emblem masters (1024px) from the official logo, the same way as the SF3 port's emblem.
usage: emblem.py LOGO OUTDIR"""
import sys, colorsys
from PIL import Image, ImageDraw, ImageFilter, ImageChops, ImageEnhance
logo_p, outdir = sys.argv[1:3]
logo = Image.open(logo_p).convert("RGBA")
N = 1024
R = 0.19

def rounded_mask(n, r=R):
    m = Image.new("L", (n, n), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, n - 1, n - 1), radius=int(n * r), fill=255)
    return m

# --- chrome "2" keyed out of the logo (low saturation = chrome, white outline and dark bevel)
X0, Y0, X1, Y1 = 616, 230, 692, 352    # logo pixels around the numeral (right of the TM, left of the bullet)
BAND = (261, 283)                       # logo rows of the syringe that crosses the numeral
SPAN = (626, 685)                       # numeral's width on those rows
reg = logo.crop((X0, Y0, X1, Y1))
px = reg.load(); w, h = reg.size
keep = Image.new("L", reg.size, 0); kp = keep.load()
for y in range(h):
    in_band = BAND[0] <= y + Y0 < BAND[1]
    for x in range(w):
        r, g, b, a = px[x, y]
        if in_band:
            # The syringe is semi-transparent over the numeral: keep it only inside the numeral's width, so the
            # 2 reads as crossed by it, as in the logo, and no stray line runs off the crop edge.
            if SPAN[0] <= x + X0 <= SPAN[1] and a >= 100:
                kp[x, y] = 255
            continue
        if a < 200: continue
        _, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
        if s < 0.22 or v < 0.25:
            kp[x, y] = 255
keep = keep.filter(ImageFilter.MedianFilter(3))
# Above the syringe the numeral starts at logo x 626; anything left of it there is the edge of the "r" before it.
kp = keep.load()
for y in range(BAND[0] - Y0):
    for x in range(626 - X0):
        kp[x, y] = 0
two = reg.copy(); two.putalpha(keep)
PAD = 15  # room for the glow blur so it is not clipped to the crop rectangle
padded = Image.new("RGBA", (w + 2 * PAD, h + 2 * PAD), (0, 0, 0, 0))
padded.alpha_composite(two, (PAD, PAD)); two = padded; w, h = two.size
scale = (N * 0.80) / (h - 2 * PAD)
two = two.resize((int(w * scale), int(h * scale)), Image.LANCZOS)
tmask = two.getchannel("A")

def background():
    bg = Image.new("RGBA", (N, N), (8, 12, 18, 255))
    g = Image.new("L", (N, N), 0)
    ImageDraw.Draw(g).ellipse((N * .1, N * .1, N * .9, N * .9), fill=150)
    g = g.filter(ImageFilter.GaussianBlur(N * .12))
    tint = Image.new("RGBA", (N, N), (20, 70, 40, 255)); tint.putalpha(g)
    bg.alpha_composite(tint)
    return bg

for kind in ("navy", "small"):
    img = background()
    ox, oy = (N - two.width) // 2, (N - two.height) // 2
    glow = Image.new("RGBA", two.size, (70, 255, 80, 0))
    glow.putalpha(ImageEnhance.Brightness(tmask.filter(ImageFilter.GaussianBlur(N * .03))).enhance(1.0))
    shadow = Image.new("RGBA", two.size, (0, 0, 0, 0)); shadow.putalpha(tmask.filter(ImageFilter.GaussianBlur(N * .01)))
    img.alpha_composite(glow, (ox, oy)); img.alpha_composite(glow, (ox, oy))
    img.alpha_composite(shadow, (ox + 6, oy + 8))
    if kind == "small":
        # Bolder silver body under the chrome so the strokes survive 16-24 px.
        bold = Image.new("RGBA", two.size, (225, 235, 230, 0))
        bold.putalpha(tmask.filter(ImageFilter.MaxFilter(int(N * .03) | 1)))
        img.alpha_composite(bold, (ox, oy))
    img.alpha_composite(two, (ox, oy))
    # thin green rim
    rim = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle((6, 6, N - 7, N - 7), radius=int(N * R) - 6, outline=(80, 220, 90, 200), width=12)
    img.alpha_composite(rim)
    img.putalpha(ImageChops.multiply(img.getchannel("A"), rounded_mask(N)))
    img.save(f"{outdir}/emblem_{kind}.png")
