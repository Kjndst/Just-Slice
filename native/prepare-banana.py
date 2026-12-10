from pathlib import Path
import os
os.environ.setdefault("QT_QPA_PLATFORM","offscreen")
from PySide6.QtGui import QGuiApplication,QImage,QPainter
from PySide6.QtCore import QRectF
from PySide6.QtSvg import QSvgRenderer
from PIL import Image
r=Path(__file__).resolve().parent
app=QGuiApplication([])
svg=QSvgRenderer(str(r/"vector-cels/banana.svg")); assert svg.isValid()
im=QImage(512,512,QImage.Format.Format_RGBA8888);im.fill(0)
p=QPainter(im);p.setRenderHint(QPainter.RenderHint.Antialiasing);svg.render(p,QRectF(0,0,512,512));p.end()
img=Image.frombytes("RGBA",(512,512),bytes(im.constBits())).resize((256,256),Image.Resampling.LANCZOS)
img.save(r/"assets/banana.png",optimize=True)
print("Banana rendered")

\n