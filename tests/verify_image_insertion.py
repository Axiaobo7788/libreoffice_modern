#!/usr/bin/env python3
"""Independent ODT oracle for owned PNG insertion; no source-image availability assumed."""
import hashlib, io, json, sys
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile
from PIL import Image
NS={'office':'urn:oasis:names:tc:opendocument:xmlns:office:1.0','text':'urn:oasis:names:tc:opendocument:xmlns:text:1.0','draw':'urn:oasis:names:tc:opendocument:xmlns:drawing:1.0','xlink':'http://www.w3.org/1999/xlink'}
def inspect(path):
 with ZipFile(path) as z:
  body=ET.fromstring(z.read('content.xml')).find('office:body/office:text',NS)
  assert body is not None
  paragraphs=[''.join(p.itertext()) for p in body.iter() if p.tag in (f"{{{NS['text']}}}p",f"{{{NS['text']}}}h")]
  images=[]
  for node in body.findall('.//draw:image',NS):
   href=node.get(f"{{{NS['xlink']}}}href")
   assert href and href.startswith('Pictures/') and '..' not in Path(href).parts,href
   with Image.open(io.BytesIO(z.read(href))) as image:
    image.load();pixels=image.convert('RGBA');images.append((image.size,hashlib.sha256(pixels.tobytes()).hexdigest()))
  return paragraphs,images
source,png,*saved=sys.argv[1:];assert len(saved) in (4,5)
expected,original=inspect(source);assert not original
with Image.open(png) as image:
 image.load();signature=(image.size,hashlib.sha256(image.convert('RGBA').tobytes()).hexdigest())
checks=[]
for i,(path,count) in enumerate(zip(saved,(1,0,1,1,1))):
 paragraphs,images=inspect(path)
 wanted=list(expected)
 if i==4:wanted[-1]+=" Continue 中文"
 assert paragraphs==wanted,(path,paragraphs,wanted)
 assert images==([signature] if count else []),(path,images,signature)
 checks.append({'file':Path(path).name,'embeddedImages':count,'paragraphsPreserved':True,'pixelsPreserved':True})
print(json.dumps({'status':'PASS','scope':'Owned ODT PNG insertion/Undo/Redo/offline reopen, not arbitrary image or document fidelity','checks':checks},ensure_ascii=False))
