"""Independent controlled PDF snapshot / subsequent ODT save oracle. Not PDF fidelity certification."""
import json,subprocess,sys
from zipfile import ZipFile
from xml.etree import ElementTree as E
pdf,odt=sys.argv[1:]
text=subprocess.check_output(['pdftotext','-layout',pdf,'-'],text=True)
lines=[' '.join(x.split()) for x in text.splitlines() if x.strip()]
assert lines==['PDF export 中文','Second line'],repr(lines)
ns={'office':'urn:oasis:names:tc:opendocument:xmlns:office:1.0','text':'urn:oasis:names:tc:opendocument:xmlns:text:1.0'}
with ZipFile(odt) as z:
 assert z.testzip() is None
 root=E.fromstring(z.read('content.xml'))
 paras=[''.join(p.itertext()) for p in root.findall('.//office:body/office:text/text:p',ns)]
 assert paras==['PDF export 中文','Second line Later edit'],repr(paras)
print(json.dumps({'status':'PASS','pdfSnapshot':lines,'odtAfterLaterEdit':paras},ensure_ascii=False))
