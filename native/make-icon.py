"""Regenerate the Windows taskbar and tray icon from the owner's original PNG."""
from pathlib import Path
from PIL import Image

native = Path(__file__).resolve().parent
source = native / "asset-source" / "just-slice-mascot.png"
assets = native / "assets"
icon = Image.open(source).convert("RGBA")
icon.thumbnail((1024, 1024), Image.Resampling.LANCZOS)
canvas = Image.new("RGBA", (1024, 1024))
canvas.alpha_composite(icon, ((1024 - icon.width) // 2, (1024 - icon.height) // 2))
canvas.save(assets / "fruit.ico", format="ICO", sizes=[(s, s) for s in (16, 24, 32, 48, 64, 128, 256)])
canvas.save(assets / "fruit-icon.png")
print("Just Slice icon embedded at 16/24/32/48/64/128/256 px")
