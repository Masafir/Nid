"""Génère assets/nid.png et assets/nid.ico (Pillow requis)."""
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
icon.save(root / "nid.ico", sizes=[(16, 16), (20, 20), (24, 24), (32, 32), (48, 48), (64, 64), (256, 256)])
print("ok")
