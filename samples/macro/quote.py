"""견적서.xlsm 견본을 만든다: python3 samples/macro/quote.py 나올.xlsm
매크로는 quote/에 글로 있고, 여기서는 시트의 모양(미끼 견적서)과 숨긴 시트의 글을 만든다. 회사와 사람은 모두 지어낸 것이다."""
import os, sys, zipfile
from xml.sax.saxutils import escape
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pack import NS, X, book

HERE = os.path.dirname(os.path.abspath(__file__)) + '/quote/'
MAIN, REL = NS + 'spreadsheetml/2006/main', NS + 'officeDocument/2006/relationships'
# 꾸밈: (글꼴 번호, 채움 번호, 테두리 번호, 표시 형식, 가로 맞춤)
FONTS = ['<sz val="11"/>', '<b/><sz val="24"/><color rgb="FF1F4E79"/>', '<b/><sz val="11"/>', '<b/><sz val="11"/><color rgb="FFFFFFFF"/>', '<sz val="10"/><color rgb="FF7F7F7F"/>', '<b/><sz val="13"/><color rgb="FFC00000"/>']
FILLS = ['FF1F4E79', 'FFDDEBF7', 'FFFFF2CC']
LOOK = {'': (0, 0, 0, 0, ''), 'title': (1, 0, 0, 0, 'center'), 'key': (2, 3, 1, 0, 'center'), 'val': (0, 0, 1, 0, 'left'), 'date': (0, 0, 1, 164, 'left'), 'head': (3, 2, 1, 0, 'center'),
        'item': (0, 0, 1, 0, 'left'), 'mid': (0, 0, 1, 0, 'center'), 'won': (0, 0, 1, 3, 'right'), 'sum': (2, 3, 1, 3, 'right'), 'total': (5, 4, 1, 3, 'right'), 'dim': (4, 0, 0, 0, 'left')}
KEYS = list(LOOK)

def styles():
    f = ''.join(f'<font>{q}<name val="맑은 고딕"/></font>' for q in FONTS); side = ''.join(f'<{k} style="thin"><color rgb="FFBFBFBF"/></{k}>' for k in ('left', 'right', 'top', 'bottom'))
    fills = '<fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill>' + ''.join(f'<fill><patternFill patternType="solid"><fgColor rgb="{c}"/></patternFill></fill>' for c in FILLS)
    xf = ''.join(f'<xf numFmtId="{n}" fontId="{a}" fillId="{b}" borderId="{c}" xfId="0" applyNumberFormat="1" applyFont="1" applyFill="1" applyBorder="1" applyAlignment="1"><alignment{f" horizontal={chr(34)}{h}{chr(34)}" if h else ""} vertical="center"/></xf>' for a, b, c, n, h in LOOK.values())
    return f'{X}<styleSheet xmlns="{MAIN}"><numFmts count="1"><numFmt numFmtId="164" formatCode="yyyy&quot;년&quot;\\ m&quot;월&quot;\\ d&quot;일&quot;"/></numFmts><fonts count="{len(FONTS)}">{f}</fonts><fills count="{len(FILLS) + 2}">{fills}</fills><borders count="2"><border/><border>{side}</border></borders><cellStyleXfs count="1"><xf/></cellStyleXfs><cellXfs count="{len(LOOK)}">{xf}</cellXfs></styleSheet>'

def sheet(code, cells, cols='', merges=(), more='', view=''):
    rows = {}
    for (r, c), (v, k) in cells.items(): rows.setdefault(r, {})[c] = (v, KEYS.index(k))
    def one(r, c, v, k):
        a = f'r="{"ABCDEFGH"[c - 1]}{r}" s="{k}"'
        return f'<c {a}/>' if v is None else f'<c {a}><v>{v}</v></c>' if isinstance(v, (int, float)) else f'<c {a} t="inlineStr"><is><t xml:space="preserve">{escape(v)}</t></is></c>'
    tall = lambda r: ' ht="42" customHeight="1"' if r == 2 and cols else ''
    d = ''.join(f'<row r="{r}"{tall(r)}>' + ''.join(one(r, c, *rows[r][c]) for c in sorted(rows[r])) + '</row>' for r in sorted(rows))
    m = f'<mergeCells count="{len(merges)}">' + ''.join(f'<mergeCell ref="{q}"/>' for q in merges) + '</mergeCells>' if merges else ''
    return f'{X}<worksheet xmlns="{MAIN}" xmlns:r="{REL}"><sheetPr codeName="{code}"/>{view}<sheetFormatPr defaultRowHeight="18"/>{cols}<sheetData>{d}</sheetData>{m}{more}</worksheet>'

def quote():
    c = {(2, 2): ('견   적   서', 'title'), (4, 2): ('받는 곳', 'key'), (4, 3): ('담당자님 귀하', 'val'), (5, 2): ('보내는 곳', 'key'), (5, 3): ('가온사무기기 (지어낸 회사)', 'val'), (6, 2): ('전화', 'key'), (6, 3): ('000-0000-0000', 'val'), (7, 2): ('유효 기간', 'key'), (7, 3): ('견적일부터 14일', 'val'), (8, 2): ('견적일', 'key'), (8, 3): (None, 'date')}
    for r in range(4, 9): c.update({(r, k): (None, 'val') for k in (4, 5, 6)})
    for k, t in zip((2, 3, 4, 5, 6), ('품목', None, '수량', '단가', '금액')): c[10, k] = (t, 'head')
    for r in range(11, 16): c[r, 2] = (None, 'item'); c[r, 3] = (None, 'item'); c[r, 4] = (None, 'mid'); c[r, 5] = (None, 'won'); c[r, 6] = (None, 'won')
    for r, t, k in ((16, '공급가액', 'sum'), (17, '부가세', 'sum'), (18, '합계', 'total')): c.update({(r, j): (t if j == 2 else None, 'key' if j < 6 else k) for j in range(2, 7)})
    cols = '<cols>' + ''.join(f'<col min="{i}" max="{i}" width="{w}" customWidth="1"/>' for i, w in enumerate((3, 14, 22, 10, 15, 18), 1)) + '</cols>'
    merges = ['B2:F2'] + [f'C{r}:F{r}' for r in range(4, 9)] + [f'B{r}:C{r}' for r in range(10, 16)] + [f'B{r}:E{r}' for r in range(16, 19)]
    return sheet('Sheet1', c, cols, merges, '<drawing r:id="rId1"/>', '<sheetViews><sheetView showGridLines="0" tabSelected="1" workbookViewId="0"><selection activeCell="B2" sqref="B2"/></sheetView></sheetViews>')

def drawing(): # 견적 내용을 가린 안내판. 악성 문서가 매크로를 켜게 하려고 흔히 쓰는 수법이다
    D, S = NS + 'drawingml/2006/main', NS + 'drawingml/2006/spreadsheetDrawing'
    p = lambda t, sz, b: f'<a:p><a:pPr algn="ctr"/><a:r><a:rPr lang="ko-KR" sz="{sz}" b="{b}"><a:solidFill><a:srgbClr val="FFFFFF"/></a:solidFill></a:rPr><a:t>{t}</a:t></a:r></a:p>'
    return f'{X}<xdr:wsDr xmlns:xdr="{S}" xmlns:a="{D}"><xdr:twoCellAnchor><xdr:from><xdr:col>1</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>9</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:to><xdr:col>6</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>18</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to><xdr:sp macro="" textlink=""><xdr:nvSpPr><xdr:cNvPr id="2" name="안내"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="1" cy="1"/></a:xfrm><a:prstGeom prst="rect"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val="44546A"/></a:solidFill></xdr:spPr><xdr:txBody><a:bodyPr anchor="ctr"/>' + p('보호된 견적서입니다', 1600, 1) + p('금액을 보려면 위의 노란 줄에서 [콘텐츠 사용]을 눌러 주세요.', 1600, 1) + '</xdr:txBody></xdr:sp><xdr:clientData/></xdr:twoCellAnchor></xdr:wsDr>'

def main(path):
    mods = [(os.path.splitext(n)[0], open(HERE + n, encoding='utf-8').read(), n.endswith('.cls')) for n in ('ThisWorkbook.cls', 'Quote.bas')]
    names = ('견적서', '단가', '설정'); mods = [mods[0]] + [(f'Sheet{i + 1}', '', 0) for i in range(3)] + mods[1:]; f = book(mods, names); w = f['xl/workbook.xml']
    f['xl/workbook.xml'] = w.replace('<sheet name="설정"', '<sheet name="설정" state="veryHidden"').replace('<sheet name="단가"', '<sheet name="단가" state="hidden"')
    f['[Content_Types].xml'] = f['[Content_Types].xml'].replace('</Types>', '<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/><Override PartName="/xl/drawings/drawing1.xml" ContentType="application/vnd.openxmlformats-officedocument.drawing+xml"/></Types>')
    f['xl/_rels/workbook.xml.rels'] = f['xl/_rels/workbook.xml.rels'].replace('</Relationships>', f'<Relationship Id="rId90" Type="{REL}/styles" Target="styles.xml"/></Relationships>')
    f['xl/styles.xml'] = styles(); f['xl/worksheets/sheet1.xml'] = quote(); f['xl/drawings/drawing1.xml'] = drawing(); f['xl/worksheets/_rels/sheet1.xml.rels'] = f'{X}<Relationships xmlns="{NS}package/2006/relationships"><Relationship Id="rId1" Type="{REL}/drawing" Target="../drawings/drawing1.xml"/></Relationships>'
    items = [('복합기 임대 (12개월)', 2, 385000), ('사무용 의자', 15, 128000), ('회의용 책상', 3, 264000), ('문서 세단기', 2, 97000), ('설치와 배송', 1, 150000)]
    f['xl/worksheets/sheet2.xml'] = sheet('Sheet2', {(r, c): (v, '') for r, row in enumerate(items, 1) for c, v in enumerate(row, 1)})
    setup = [('폴더', 'Photos'), ('폴더', 'Documents'), ('주소', 'http://quote.zero-hour.example/new'), ('쪽지', '견적 안내.txt'), ('글', '파일 {n}개를 잠갔습니다.'), ('글', '이것은 Zero-Hour의 연습용 견본입니다. 진짜가 아닙니다.')]
    f['xl/worksheets/sheet3.xml'] = sheet('Sheet3', {(r, c): (v, '') for r, row in enumerate(setup, 1) for c, v in enumerate(row, 1)})
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for k, v in f.items(): z.writestr(zipfile.ZipInfo(k, (2026, 1, 1, 0, 0, 0)), v, zipfile.ZIP_DEFLATED)
if __name__ == '__main__': main(sys.argv[1])
