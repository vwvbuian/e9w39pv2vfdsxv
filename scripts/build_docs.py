#!/usr/bin/env python3
"""Regenerate REPRODUCING.docx / TODO_RESPONSES.docx from their Markdown files.
Run from the repository root after closing Word (Windows locks open .docx files).
- numbered section headings: larger bold font (18pt title, 16pt sections)
- markdown pipe tables -> real Word tables
- fenced code blocks -> monospace paragraphs
- TODO items in TODO_RESPONSES.docx: bold with yellow highlight
"""
import os, re, zipfile
from xml.sax.saxutils import escape

TODO_RPR = '<w:rPr><w:b/><w:highlight w:val="yellow"/></w:rPr>'
BOLD_RPR = '<w:rPr><w:b/></w:rPr>'

def rpr_for(size_half_pt=None, bold=False, todo=False):
    if todo:
        return ('<w:rPr><w:b/><w:highlight w:val="yellow"/>' +
                (f'<w:sz w:val="{size_half_pt}"/><w:szCs w:val="{size_half_pt}"/>' if size_half_pt else '') +
                '</w:rPr>')
    if size_half_pt:
        return f'<w:rPr><w:b/><w:sz w:val="{size_half_pt}"/><w:szCs w:val="{size_half_pt}"/></w:rPr>'
    if bold:
        return BOLD_RPR
    return ''

def inline_runs(line, highlight_todo=False, size_half_pt=None, force_bold=False, mono=False):
    parts = re.split(r'(\*\*[^*]+\*\*)', line)
    out = []
    for part in parts:
        if not part:
            continue
        bold = part.startswith('**') and part.endswith('**') and len(part) > 4
        text = part[2:-2] if bold else part
        text = re.sub(r'`([^`]+)`', r'\1', text)
        if not text:
            continue
        todo = highlight_todo and 'TODO' in text
        if force_bold or size_half_pt is not None or todo:
            rpr = rpr_for(size_half_pt=size_half_pt, bold=True, todo=todo)
        elif mono:
            rpr = '<w:rPr><w:rFonts w:ascii="Consolas" w:hAnsi="Consolas"/><w:sz w:val="18"/><w:szCs w:val="18"/></w:rPr>'
        elif bold:
            rpr = BOLD_RPR
        else:
            rpr = ''
        out.append('<w:r>' + rpr + '<w:t xml:space="preserve">' + escape(text) + '</w:t></w:r>')
    return ''.join(out)

def paragraph(text, highlight_todo=False, size_half_pt=None, mono=False):
    return '<w:p>' + inline_runs(text, highlight_todo, size_half_pt, mono=mono) + '</w:p>'

def split_table_row(line):
    s = line.strip()
    if s.startswith('|'):
        s = s[1:]
    if s.endswith('|'):
        s = s[:-1]
    return [c.strip() for c in s.split('|')]

def is_separator(line):
    cells = split_table_row(line)
    return len(cells) >= 1 and all(re.match(r'^:?-{2,}:?$', c.replace(' ', '')) for c in cells)

def make_table(rows, highlight_todo=False, total_width=9000):
    ncols = max(len(r) for r in rows)
    col_w = max(1000, total_width // max(1, ncols))
    borders = ('<w:tblBorders>'
               '<w:top w:val="single" w:sz="4" w:space="0" w:color="auto"/>'
               '<w:left w:val="single" w:sz="4" w:space="0" w:color="auto"/>'
               '<w:bottom w:val="single" w:sz="4" w:space="0" w:color="auto"/>'
               '<w:right w:val="single" w:sz="4" w:space="0" w:color="auto"/>'
               '<w:insideH w:val="single" w:sz="4" w:space="0" w:color="auto"/>'
               '<w:insideV w:val="single" w:sz="4" w:space="0" w:color="auto"/>'
               '</w:tblBorders>')
    grid = ''.join(f'<w:gridCol w:w="{col_w}"/>' for _ in range(ncols))
    xml = [f'<w:tbl><w:tblPr><w:tblW w:w="0" w:type="auto"/>{borders}<w:tblLayout w:type="autofit"/></w:tblPr>'
           f'<w:tblGrid>{grid}</w:tblGrid>']
    for ri, row in enumerate(rows):
        cells = row + [''] * (ncols - len(row))
        trpr = '<w:trPr><w:tblHeader/></w:trPr>' if ri == 0 else ''
        xml.append('<w:tr>' + trpr)
        for cell in cells:
            xml.append(f'<w:tc><w:tcPr><w:tcW w:w="{col_w}" w:type="dxa"/></w:tcPr>'
                       + paragraph(cell, highlight_todo=highlight_todo, size_half_pt=None, mono=False)
                       + '</w:tc>')
        xml.append('</w:tr>')
    xml.append('</w:tbl>')
    return ''.join(xml)

def markdown_to_word_body(md, highlight_todo=False):
    lines = md.splitlines()
    out = []
    i = 0
    n = len(lines)
    while i < n:
        line = lines[i].rstrip()
        # fenced code block
        if line.strip().startswith('```'):
            i += 1
            code_lines = []
            while i < n and not lines[i].strip().startswith('```'):
                code_lines.append(lines[i].rstrip())
                i += 1
            i += 1  # skip closing fence
            for cl in code_lines:
                if cl.strip():
                    out.append('<w:p>' + inline_runs(cl, highlight_todo=False, mono=True) + '</w:p>')
            continue
        # markdown table
        if line.lstrip().startswith('|') and i + 1 < n and is_separator(lines[i + 1]):
            start = i
            table_lines = [line]
            i += 1
            sep_seen = False
            while i < n and lines[i].lstrip().startswith('|'):
                if not sep_seen and is_separator(lines[i]):
                    sep_seen = True
                    i += 1
                    continue
                table_lines.append(lines[i].rstrip())
                i += 1
            rows = [split_table_row(x) for x in table_lines]
            out.append(make_table(rows, highlight_todo=highlight_todo))
            continue
        # headings
        level = 0
        while level < len(line) and line[level] == '#':
            level += 1
        if level > 0 and line[level:level+1] == ' ':
            text = line[level+1:]
            size = 36 if level == 1 else 32  # 18pt title, 16pt sections
            out.append(paragraph(text, highlight_todo=False, size_half_pt=size))
            i += 1
            continue
        if not line:
            out.append('<w:p/>')
        else:
            out.append(paragraph(line, highlight_todo=highlight_todo))
        i += 1
    return ''.join(out)

def build(md_path, template_docx, out_docx, highlight_todo=False):
    md = open(md_path, encoding="utf-8").read()
    body = markdown_to_word_body(md, highlight_todo=highlight_todo)
    doc = ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\n'
           '<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">'
           '<w:body>' + body +
           '<w:sectPr><w:pgMar w:top="1440" w:right="1440" w:bottom="1440" w:left="1440"/>'
           '<w:pgSz w:w="11906" w:h="16838"/></w:sectPr></w:body></w:document>')
    tmp = out_docx + ".tmp"
    with zipfile.ZipFile(template_docx, "r") as zin, zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as zout:
        for item in zin.infolist():
            data = zin.read(item.filename)
            if item.filename == "word/document.xml":
                data = doc.encode("utf-8")
            zout.writestr(item, data)
    os.replace(tmp, out_docx)
    print("wrote", out_docx)

if __name__ == "__main__":
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    os.chdir(root)
    build("REPRODUCING.md", "REPRODUCING.docx", "REPRODUCING.docx", highlight_todo=False)
    build("TODO_RESPONSES.md", "REPRODUCING.docx", "TODO_RESPONSES.docx", highlight_todo=True)
