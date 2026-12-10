from pathlib import Path
import os
os.environ.setdefault("QT_QPA_PLATFORM","offscreen")
from PySide6.QtGui import QGuiApplication,QImage,QPainter
from PySide6.QtCore import QRectF
from PySide6.QtSvg import QSvgRenderer
from PIL import Image
r=Path(__file__).resolve().parent
app=QGuiApplication([])
svg=QSvgRenderer(str(r/"vector-cels/potions.svg"));assert svg.isValid()
im=QImage(1024,512,QImage.Format.Format_RGBA8888);im.fill(0)
p=QPainter(im);p.setRenderHint(QPainter.RenderHint.Antialiasing);svg.render(p,QRectF(0,0,1024,512));p.end()
Image.frombytes("RGBA",(1024,512),bytes(im.constBits())).resize((512,256),Image.Resampling.LANCZOS).save(r/"assets/potions.png",optimize=True)
print("Potion atlas rendered")

\n