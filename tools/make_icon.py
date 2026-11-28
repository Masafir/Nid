"""Génère assets/nid.png et assets/nid.ico (Pillow requis)."""
import io
import struct
from pathlib import Path
from PIL import Image, ImageDraw

S = 1024
root = Path(__file__).resolve().parent.parent / "assets"
root.mkdir(exist_ok=True)

# Dégradé diagonal bleu Plume -> sarcelle : même famille que Mue et Plume.
grad = Image.new("RGBA", (S, S))
a, b = (45, 104, 220), (20, 160, 150)
px = grad.load()
for y in range(S):
    for x in range(S):
        t = (x + y) / (2 * S)
        px[x, y] = tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3)) + (255,)
mask = Image.new("L", (S, S), 0)
ImageDraw.Draw(mask).rounded_rectangle((40, 40, S - 40, S - 40), radius=230, fill=255)
icon = Image.new("RGBA", (S, S))
icon.paste(grad, (0, 0), mask)

d = ImageDraw.Draw(icon)
white = (255, 255, 255, 255)
soft = (255, 255, 255, 150)
# Trois fenêtres rangées : une grande à gauche, deux à droite.
L, T, R, B, g = 215, 250, 809, 690, 34
mid = (L + R) // 2
d.rounded_rectangle((L, T, mid - g // 2, B), radius=48, fill=white)
d.rounded_rectangle((mid + g // 2, T, R, (T + B) // 2 - g // 2), radius=48, fill=white)
d.rounded_rectangle((mid + g // 2, (T + B) // 2 + g // 2, R, B), radius=48, fill=soft)
# Le nid : un arc qui les recueille.
d.arc((150, 430, S - 150, 880), start=20, end=160, fill=white, width=56)

icon.resize((256, 256), Image.LANCZOS).save(root / "nid.png")


def dib(img):
    """Entrée ICO au format bitmap (BGRA + masque) : celui qu'attendent la barre des tâches
    et l'Explorateur pour les petites tailles. Pillow n'écrit que du PNG."""
    w, h = img.size
    header = struct.pack("<IiiHHIIiiII", 40, w, h * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    px = img.load()
    rows = []
    for y in range(h - 1, -1, -1):  # de bas en haut
        rows.append(b"".join(struct.pack("BBBB", px[x, y][2], px[x, y][1], px[x, y][0], px[x, y][3]) for x in range(w)))
    stride = ((w + 31) // 32) * 4
    mask = bytearray()
    for y in range(h - 1, -1, -1):
        bits = bytearray(stride)
        for x in range(w):
            if px[x, y][3] == 0:
                bits[x // 8] |= 0x80 >> (x % 8)
        mask += bits
    return header + b"".join(rows) + bytes(mask)


sizes = [16, 20, 24, 32, 40, 48, 64, 96, 256]
entries = []
for s in sizes:
    img = icon.resize((s, s), Image.LANCZOS)
    if s == 256:
        buf = io.BytesIO()
        img.save(buf, "PNG")
        entries.append((s, buf.getvalue()))
    else:
        entries.append((s, dib(img)))
out = struct.pack("<HHH", 0, 1, len(entries))
offset = 6 + 16 * len(entries)
for s, data in entries:
    out += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(data), offset)
    offset += len(data)
(root / "nid.ico").write_bytes(out + b"".join(d for _, d in entries))
print("ok")
