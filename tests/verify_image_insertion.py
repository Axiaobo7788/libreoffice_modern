#!/usr/bin/env python3
"""Independent ODT oracle for owned PNG and JPEG insertion."""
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
   images.append(image_signature(z.read(href)))
  return paragraphs,images
def image_signature(payload):
 with Image.open(io.BytesIO(payload)) as image:
  image.load()
  pixels = hashlib.sha256(image.convert('RGBA').tobytes()).hexdigest()
  # The pinned native JPEG workflow preserves the compressed source itself.
  embedded_jpeg = hashlib.sha256(payload).hexdigest() if image.format == 'JPEG' else None
  return image.size,pixels,embedded_jpeg
source,image_path,*saved=sys.argv[1:];assert len(saved) in (4,5)
expected,original=inspect(source);assert not original
signature=image_signature(Path(image_path).read_bytes())
checks=[]
for i,(path,count) in enumerate(zip(saved,(1,0,1,1,1))):
 paragraphs,images=inspect(path)
 wanted=list(expected)
 if i==4:wanted[-1]+=" Continue 中文"
 assert paragraphs==wanted,(path,paragraphs,wanted)
 assert images==([signature] if count else []),(path,images,signature)
 checks.append({'file':Path(path).name,'embeddedImages':count,'paragraphsPreserved':True,'pixelsPreserved':True})
print(json.dumps({'status':'PASS','scope':'Owned ODT PNG/JPEG insertion, Undo/Redo and offline reopen','checks':checks},ensure_ascii=False))
