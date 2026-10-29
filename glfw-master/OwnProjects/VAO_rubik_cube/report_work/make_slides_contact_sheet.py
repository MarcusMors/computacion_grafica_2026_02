from pathlib import Path
from PIL import Image, ImageDraw

root = Path(__file__).resolve().parent / "slides_qa"
paths = [root / f"page-{i}.png" for i in range(1, 8)]
thumb_w, thumb_h = 480, 270
margin, label_h = 18, 28
sheet = Image.new("RGB", (margin + 2 * (thumb_w + margin), margin + 4 * (thumb_h + label_h + margin)), "#D9DEDA")
draw = ImageDraw.Draw(sheet)
for index, path in enumerate(paths):
    image = Image.open(path).convert("RGB")
    image.thumbnail((thumb_w, thumb_h), Image.Resampling.LANCZOS)
    col, row = index % 2, index // 2
    x = margin + col * (thumb_w + margin)
    y = margin + row * (thumb_h + label_h + margin)
    sheet.paste(image, (x, y))
    draw.text((x + 4, y + thumb_h + 5), f"Diapositiva {index + 1}", fill="#26363D")
out = root / "contact-sheet.png"
sheet.save(out, optimize=True)
print(out)
