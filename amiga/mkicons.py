#!/usr/bin/env python3
"""mkicons.py: the Workbench icons of the TeX drawer, from templates.

usage: mkicons.py TEMPLATEDIR OUTDIR

TEMPLATEDIR holds Drawer.info and Plate.info (MagicWB, by Martin
Huttenloher) and Install.info (OS 3.5 colour icon with a planar
placeholder).  Written to OUTDIR:

  TeX.info               the drawer, with the TeX logo on its front
  TeX-Shell.info         plate with the TeX logo; project icon, IconX
  Install-Packages.info  the Installer icon; its colour image also as a
                         3-plane image in MagicWB colours for OS 3.0/3.1
"""
import os, struct, sys

NO_POS = 0x80000000
MWB = [(0x95, 0x95, 0x95), (0, 0, 0), (255, 255, 255), (0x3b, 0x67, 0xa2),
       (0x7b, 0x7b, 0x7b), (0xaf, 0xaf, 0xaf), (0xaa, 0x90, 0x7c), (0xff, 0xa9, 0x97)]


def parse(d):
    o = {"hdr": bytearray(d[:78])}
    gr, sr = struct.unpack(">LL", d[22:30])
    o["type"] = d[48]
    deftool, tooltypes, cx, cy, drawer, toolwin, stack = struct.unpack(">LLllLLl", d[50:78])
    userdata = struct.unpack(">L", d[44:48])[0]
    p = 78
    o["drawerdata"] = None
    if drawer:
        o["drawerdata"] = d[p:p + 56]
        p += 56
    o["imgs"] = []
    for present in (gr, sr):
        if not present:
            continue
        le, te, w, h, depth = struct.unpack(">hhhhh", d[p:p + 10])
        rb = ((w + 15) // 16) * 2
        size = rb * h * depth
        planes = bytearray(d[p + 20:p + 20 + size])
        o["imgs"].append(dict(le=le, te=te, w=w, h=h, depth=depth, rb=rb, planes=planes))
        p += 20 + size

    def rdstr(p):
        n = struct.unpack(">L", d[p:p + 4])[0]
        return d[p + 4:p + 4 + n].rstrip(b"\0").decode("latin-1"), p + 4 + n
    o["deftool"] = None
    if deftool:
        o["deftool"], p = rdstr(p)
    o["tooltypes"] = []
    if tooltypes:
        n = struct.unpack(">L", d[p:p + 4])[0]
        p += 4
        for _ in range(n // 4 - 1):
            s, p = rdstr(p)
            o["tooltypes"].append(s)
    o["dd2"] = None
    if drawer and userdata == 1 and d[p:p + 4] != b"FORM":
        o["dd2"] = d[p:p + 6]
        p += 6
    o["rest"] = d[p:]
    return o


def write(o, fn):
    h = o["hdr"]
    w = max(i["w"] for i in o["imgs"])
    hh = max(i["h"] for i in o["imgs"])
    struct.pack_into(">hh", h, 12, w, hh)
    struct.pack_into(">LL", h, 22, 1, 1 if len(o["imgs"]) > 1 else 0)
    h[48] = o["type"]
    struct.pack_into(">LLLL", h, 50, 1 if o["deftool"] else 0, 1 if o["tooltypes"] else 0,
                     NO_POS, NO_POS)
    struct.pack_into(">L", h, 66, 1 if o["drawerdata"] else 0)
    out = bytearray(h)
    if o["drawerdata"]:
        out += o["drawerdata"]
    for i in o["imgs"]:
        out += struct.pack(">hhhhhLBBL", 0, 0, i["w"], i["h"], i["depth"], 1,
                           (1 << i["depth"]) - 1, 0, 0)
        out += i["planes"]

    def wrstr(s):
        b = s.encode("latin-1") + b"\0"
        return struct.pack(">L", len(b)) + b
    if o["deftool"]:
        out += wrstr(o["deftool"])
    if o["tooltypes"]:
        out += struct.pack(">L", (len(o["tooltypes"]) + 1) * 4)
        for t in o["tooltypes"]:
            out += wrstr(t)
    if o["dd2"]:
        out += o["dd2"]
    out += o["rest"]
    open(fn, "wb").write(out)


def setpix(img, x, y, c):
    if not (0 <= x < img["w"] and 0 <= y < img["h"]):
        return
    for pl in range(img["depth"]):
        off = pl * img["rb"] * img["h"] + y * img["rb"] + x // 8
        bit = 0x80 >> (x % 8)
        if c & (1 << pl):
            img["planes"][off] |= bit
        else:
            img["planes"][off] &= ~bit & 0xff


# the TeX logo in Topaz 8 (from Kickstart 3.1), the E lowered and tucked
# under the T's arm
T = ["######", "  ##  ", "  ##  ", "  ##  ", "  ##  ", "  ##  ", "  ##  "]
E = ["######", "##    ", "##    ", "####  ", "##    ", "##    ", "######"]
X = ["##    ##", " ##  ## ", "  ####  ", "   ##   ", "  ####  ", " ##  ## ", "##    ##"]


def logo():
    pts = set()
    for y, r in enumerate(T):
        pts |= {(x, y) for x, ch in enumerate(r) if ch == "#"}
    for y, r in enumerate(E):
        pts |= {(x + 6, y + 2) for x, ch in enumerate(r) if ch == "#"}
    for y, r in enumerate(X):
        pts |= {(x + 12, y) for x, ch in enumerate(r) if ch == "#"}
    return pts            # 20 x 9


def draw_logo(img, x0, y0, scale=1):
    pts = logo()
    big = {(x * scale + a, y * scale + b) for x, y in pts for a in range(scale) for b in range(scale)}
    for x, y in big:                      # white highlight, then black
        setpix(img, x0 + x + 1, y0 + y + 1, 2)
    for x, y in big:
        setpix(img, x0 + x, y0 + y, 1)


# ---- OS 3.5 colour icon (FORM ICON) ----
class Bits:
    def __init__(s, d):
        s.d, s.p = d, 0

    def get(s, n):
        v = 0
        for _ in range(n):
            byte = s.d[s.p >> 3] if (s.p >> 3) < len(s.d) else 0
            v = (v << 1) | ((byte >> (7 - (s.p & 7))) & 1)
            s.p += 1
        return v


def rle(data, depth, count):
    b, out = Bits(data), []
    while len(out) < count:
        n = b.get(8)
        if n < 128:
            out += [b.get(depth) for _ in range(n + 1)]
        elif n > 128:
            out += [b.get(depth)] * (257 - n)
    return out[:count]


def colour_images(form):
    p, face, imgs = 12, None, []
    while p < len(form):
        cid = form[p:p + 4]
        n = struct.unpack(">L", form[p + 4:p + 8])[0]
        c = form[p + 8:p + 8 + n]
        if cid == b"FACE":
            face = (c[0] + 1, c[1] + 1)
        elif cid == b"IMAG":
            trans, ncol, flags, icomp, pcomp, depth = c[0], c[1] + 1, c[2], c[3], c[4], c[5]
            ib = struct.unpack(">H", c[6:8])[0] + 1
            pb = struct.unpack(">H", c[8:10])[0] + 1
            w, h = face
            pix = rle(c[10:10 + ib], depth, w * h) if icomp else list(c[10:10 + w * h])
            pal = None
            if flags & 2:
                pd = c[10 + ib:10 + ib + pb]
                v = rle(pd, 8, ncol * 3) if pcomp else list(pd[:ncol * 3])
                pal = [tuple(v[i * 3:i * 3 + 3]) for i in range(ncol)]
            imgs.append(dict(w=w, h=h, pix=pix, pal=pal, trans=trans if flags & 1 else None))
        p += 8 + n + (n & 1)
    for i in imgs:
        if i["pal"] is None:
            i["pal"] = imgs[0]["pal"]
    return imgs


def mwb_index(rgb):
    r, g, b = rgb
    if g > r + 30 and g > b + 30:       # MagicWB has no green: blue instead
        r, g, b = r, b, g
    return min(range(8), key=lambda i: sum((a - c) ** 2 for a, c in zip((r, g, b), MWB[i])))


def planar(ci):
    w, h = ci["w"], ci["h"]
    img = dict(w=w, h=h, depth=3, rb=((w + 15) // 16) * 2)
    img["planes"] = bytearray(img["rb"] * h * 3)
    for y in range(h):
        for x in range(w):
            v = ci["pix"][y * w + x]
            setpix(img, x, y, 0 if v == ci["trans"] else mwb_index(ci["pal"][v]))
    return img


def main(tdir, odir):
    os.makedirs(odir, exist_ok=True)
    o = parse(open(os.path.join(tdir, "Drawer.info"), "rb").read())
    draw_logo(o["imgs"][0], 25, 5)      # closed drawer: right of the handle
    draw_logo(o["imgs"][1], 24, 7)      # open: front moved down and left
    write(o, os.path.join(odir, "TeX.info"))

    o = parse(open(os.path.join(tdir, "Plate.info"), "rb").read())
    draw_logo(o["imgs"][0], 7, 5, 2)
    draw_logo(o["imgs"][1], 8, 6, 2)
    o["type"] = 4                         # project: IconX runs the script
    o["deftool"] = "C:IconX"
    o["tooltypes"] = ["DELAY=0"]
    write(o, os.path.join(odir, "TeX-Shell.info"))

    o = parse(open(os.path.join(tdir, "Install.info"), "rb").read())
    o["imgs"] = [planar(ci) for ci in colour_images(o["rest"])]
    o["tooltypes"] = ["SCRIPT=Install-Packages", "APPNAME=TeX Live", "MINUSER=AVERAGE"]
    write(o, os.path.join(odir, "Install-Packages.info"))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
