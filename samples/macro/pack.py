"""글로 쓴 모듈을 매크로가 든 엑셀 파일로 묶는다. 엑셀 없이 견본과 시험을 만들려고 직접 쓴 것.
  python3 samples/macro/pack.py 나올.xlsm ThisWorkbook.cls Module1.bas …
이름이 ThisWorkbook이나 Sheet로 시작하면 문서 모듈, .cls는 클래스, 나머지는 보통 모듈이 된다.
형식은 마이크로소프트가 공개한 [MS-OVBA](매크로 묶음)와 [MS-CFB](그것을 담는 파일)를 따른다."""
import os, re, struct, sys, zipfile

def squeeze(d):
    """MS-OVBA 2.4.1의 압축. 4096바이트 토막마다 앞에 나온 글을 가리킨다"""
    out = bytearray(b'\1')
    for at in range(0, len(d), 4096):
        c, i, b = d[at:at + 4096], 0, bytearray()
        while i < len(c):
            flag, piece = 0, bytearray()
            for bit in range(8):
                if i >= len(c): break
                k = max(4, (i - 1).bit_length() if i > 1 else 0); most = (0xffff >> k) + 3; best = (0, 0)
                for n in range(min(most, len(c) - i), 2, -1):  # 가장 긴 것부터. 글이 짧아 느려도 된다
                    j = c.rfind(c[i:i + n], 0, i + n - 1)
                    if j >= 0: best = (n, i - j); break
                if best[0]: flag |= 1 << bit; piece += struct.pack('<H', (best[1] - 1) << (16 - k) | best[0] - 3); i += best[0]
                else: piece.append(c[i]); i += 1
            b += bytes([flag]) + piece
        if len(b) > 4096: out += struct.pack('<H', 0x3000 | 4095) + c.ljust(4096, b'\0')
        else: out += struct.pack('<H', 0xb000 | len(b) - 1) + b
    return bytes(out)

def ole(tree):
    """{이름: 바이트 또는 {…}}를 OLE 파일 하나로"""
    es = [('Root Entry', 5, None)]; kids = {}
    def add(t, me):
        kids[me] = []
        for k, v in sorted(t.items(), key=lambda e: (len(e[0]), e[0].upper())): es.append((k, 1 if isinstance(v, dict) else 2, v)); kids[me].append(len(es) - 1)
        for i in list(kids[me]):
            if isinstance(es[i][2], dict): add(es[i][2], i)
    add(tree, 0); right = {}; child = {}
    def bst(v): # 이름 차례의 나무
        if not v: return 0xffffffff
        m = len(v) // 2; right[v[m]] = (bst(v[:m]), bst(v[m + 1:])); return v[m]
    for p, v in kids.items(): child[p] = bst(v)
    fat, secs, mini, mfat, where = [], [], bytearray(), [], {}
    def put(d):
        if not d: return 0xfffffffe
        s = len(secs); n = (len(d) + 511) // 512
        for i in range(n): secs.append(d[i * 512:i * 512 + 512].ljust(512, b'\0')); fat.append(s + i + 1 if i + 1 < n else 0xfffffffe)
        return s
    for i, (k, t, v) in enumerate(es):
        if t != 2: continue
        if len(v) >= 4096: where[i] = put(v)
        elif v:
            s = len(mfat); n = (len(v) + 63) // 64; mini += v.ljust(n * 64, b'\0'); mfat += [s + j + 1 if j + 1 < n else 0xfffffffe for j in range(n)]; where[i] = s
        else: where[i] = 0xfffffffe
    where[0] = put(bytes(mini)); d = b''
    for i, (k, t, v) in enumerate(es):
        n = k.encode('utf-16le') + b'\0\0'; l, r = right.get(i, (0xffffffff, 0xffffffff)); size = len(mini) if not i else len(v) if t == 2 else 0
        d += n.ljust(64, b'\0') + struct.pack('<HBBIII16sIQQIQ', len(n), t, 1, l, r, child.get(i, 0xffffffff), b'\0' * 16, 0, 0, 0, where.get(i, 0), size)
    while len(d) % 512: d += b'\0' * 68 + b'\xff' * 12 + b'\0' * 48
    at = put(d); mf = put(struct.pack(f'<{len(mfat)}I', *mfat).ljust((len(mfat) + 127) // 128 * 512, b'\xff')); n = 1
    while (len(fat) + n + 127) // 128 > n: n += 1
    first = len(secs); fat += [0xfffffffd] * n; fat += [0xffffffff] * (n * 128 - len(fat)); secs += [struct.pack('<128I', *fat[i * 128:i * 128 + 128]) for i in range(n)]
    head = b'\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1' + b'\0' * 16 + struct.pack('<HHHHH6xIIIIIIIII', 0x3e, 3, 0xfffe, 9, 6, 0, n, at, 0, 4096, mf, (len(mfat) + 127) // 128, 0xfffffffe, 0)
    return head + struct.pack('<109I', *([first + i for i in range(n)] + [0xffffffff] * (109 - n))) + b''.join(secs)

def kind(name): return 2 if name == 'ThisWorkbook' or re.match('Sheet', name) else 0
GUID = {'ThisWorkbook': '00020819', 'Sheet': '00020820', 'class': 'FCFB3D2A'}
def project(mods):
    """[(이름, 글, .cls인가)]를 vbaProject.bin으로"""
    enc = lambda s: s.encode('cp949'); rec = lambda i, b: struct.pack('<HI', i, len(b)) + b
    d = rec(1, struct.pack('<I', 1)) + rec(2, struct.pack('<I', 0x412)) + rec(0x14, struct.pack('<I', 0x412)) + rec(3, struct.pack('<H', 949)) + rec(4, b'VBAProject')
    d += rec(5, b'') + rec(0x40, b'') + rec(6, b'') + rec(0x3d, b'') + rec(7, b'\0' * 4) + rec(8, b'\0' * 4) + struct.pack('<HIIH', 9, 4, 1, 1) + rec(0xc, b'') + rec(0x3c, b'')
    for n, ref in (('stdole', r'*\G{00020430-0000-0000-C000-000000000046}#2.0#0#C:\Windows\System32\stdole2.tlb#OLE Automation'),
                   ('Office', r'*\G{2DF8D04C-5BFA-101B-BDE5-00AA0044DE52}#2.0#0#C:\Program Files\Common Files\Microsoft Shared\OFFICE16\MSO.DLL#Microsoft Office 16.0 Object Library')):
        d += rec(0x16, n.encode()) + rec(0x3e, n.encode('utf-16le')) + rec(0xd, struct.pack('<I', len(ref)) + ref.encode() + b'\0' * 6)
    d += rec(0xf, struct.pack('<H', len(mods))) + rec(0x13, b'\xff\xff'); vba = {}; proj = 'ID="{5A45524F-0000-4000-8000-484F55520000}"\r\n'; wm = b''
    for name, text, cls in mods:
        doc = kind(name); base = GUID.get(name, GUID['Sheet'] if doc else GUID['class'])
        head = f'Attribute VB_Name = "{name}"\r\n'
        if doc or cls: head += f'Attribute VB_Base = "0{{{base}-0000-0000-C000-000000000046}}"\r\nAttribute VB_GlobalNameSpace = False\r\nAttribute VB_Creatable = False\r\nAttribute VB_PredeclaredId = {bool(doc)}\r\nAttribute VB_Exposed = {bool(doc)}\r\nAttribute VB_TemplateDerived = False\r\nAttribute VB_Customizable = {bool(doc)}\r\n'
        text = '\r\n'.join(q for q in text.replace('\r\n', '\n').split('\n') if not q.startswith('Attribute VB_Name'))
        vba[name] = squeeze(enc(head + text)); u = name.encode('utf-16le')
        d += rec(0x19, enc(name)) + rec(0x47, u) + rec(0x1a, enc(name)) + rec(0x32, u) + rec(0x1c, b'') + rec(0x48, b'') + rec(0x31, b'\0' * 4) + rec(0x1e, b'\0' * 4) + rec(0x2c, b'\xff\xff') + rec(0x22 if doc or cls else 0x21, b'') + rec(0x2b, b'')
        proj += f'Document={name}/&H00000000\r\n' if doc else f'{"Class" if cls else "Module"}={name}\r\n'; wm += enc(name) + b'\0' + u + b'\0\0'
    vba['dir'] = squeeze(d + rec(0x10, b'')); vba['_VBA_PROJECT'] = b'\xcc\x61\xff\xff\0\0\0'  # 판이 FFFF면 엑셀이 글에서 다시 만든다
    proj += 'Name="VBAProject"\r\nHelpContextID="0"\r\nVersionCompatible32="393222000"\r\nCMG="0705D8E3D8EDDBF1DBF1DBF1DBF1"\r\nDPB="0E0CD1ECDFF4E7F5E7F5E7"\r\nGC="1517CAF1D6F9D7F9D706"\r\n\r\n[Host Extender Info]\r\n&H00000001={3832D640-CF90-11CF-8E43-00A0C911005A};VBE;&H00000000\r\n\r\n[Workspace]\r\n' + ''.join(f'{m[0]}=0, 0, 0, 0, C\r\n' for m in mods)
    return ole({'VBA': vba, 'PROJECT': enc(proj), 'PROJECTwm': wm + b'\0\0'})

X = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'; NS = 'http://schemas.openxmlformats.org/'
def book(mods, sheets=('Sheet1',)):
    """{zip 안의 이름: 바이트}"""
    R = NS + 'officeDocument/2006/relationships'; M = NS + 'spreadsheetml/2006/main'
    f = {'[Content_Types].xml': f'{X}<Types xmlns="{NS}package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Default Extension="bin" ContentType="application/vnd.ms-office.vbaProject"/><Override PartName="/xl/workbook.xml" ContentType="application/vnd.ms-excel.sheet.macroEnabled.main+xml"/>' + ''.join(f'<Override PartName="/xl/worksheets/sheet{i + 1}.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>' for i in range(len(sheets))) + '</Types>',
         '_rels/.rels': f'{X}<Relationships xmlns="{NS}package/2006/relationships"><Relationship Id="rId1" Type="{R}/officeDocument" Target="xl/workbook.xml"/></Relationships>',
         'xl/workbook.xml': f'{X}<workbook xmlns="{M}" xmlns:r="{R}"><workbookPr codeName="ThisWorkbook"/><sheets>' + ''.join(f'<sheet name="{s}" sheetId="{i + 1}" r:id="rId{i + 1}"/>' for i, s in enumerate(sheets)) + '</sheets></workbook>',
         'xl/_rels/workbook.xml.rels': f'{X}<Relationships xmlns="{NS}package/2006/relationships">' + ''.join(f'<Relationship Id="rId{i + 1}" Type="{R}/worksheet" Target="worksheets/sheet{i + 1}.xml"/>' for i in range(len(sheets))) + f'<Relationship Id="rId{len(sheets) + 1}" Type="http://schemas.microsoft.com/office/2006/relationships/vbaProject" Target="vbaProject.bin"/></Relationships>',
         'xl/vbaProject.bin': project(mods)}
    for i in range(len(sheets)): f[f'xl/worksheets/sheet{i + 1}.xml'] = f'{X}<worksheet xmlns="{M}"><sheetPr codeName="Sheet{i + 1}"/><sheetData/></worksheet>'
    return f
def save(path, mods, sheets=('Sheet1',)):
    names = [m[0] for m in mods]; mods = [(n, '', 0) for n in ['ThisWorkbook'] + [f'Sheet{i + 1}' for i in range(len(sheets))] if n not in names] + list(mods)
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for k, v in book(mods, sheets).items(): z.writestr(zipfile.ZipInfo(k, (2026, 1, 1, 0, 0, 0)), v, zipfile.ZIP_DEFLATED)  # 시각을 못박아 늘 같은 파일이 나오게
if __name__ == '__main__': save(sys.argv[1], [(os.path.splitext(os.path.basename(p))[0], open(p, encoding='utf-8').read(), p.endswith('.cls')) for p in sys.argv[2:]])
