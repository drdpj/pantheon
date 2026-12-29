"""Set guide.md as a book.   usage: make_guide.py [OUTPUT]

It looks like Acorn's Panos Guide to Operations, of 1985: a charcoal cover with a pale label, Palatino
outside and Times inside. The fonts are those that Windows has. Needs ReportLab (pip install reportlab).

This knows only the Markdown that the guide uses: headings, lists, tables, pictures, and blocks of
what is typed.
"""

import pathlib
import re
import sys

from reportlab.lib import colors
from reportlab.lib.enums import TA_LEFT
from reportlab.lib.pagesizes import A5
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.utils import ImageReader
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (
    BaseDocTemplate,
    CondPageBreak,
    Frame,
    Image,
    KeepTogether,
    NextPageTemplate,
    PageBreak,
    PageTemplate,
    Paragraph,
    Preformatted,
    Spacer,
    Table,
    TableStyle,
)
from reportlab.platypus.tableofcontents import TableOfContents

HERE = pathlib.Path(__file__).resolve().parent
FONTS = pathlib.Path('C:/Windows/Fonts')
ISSUE = 'Issue 1'

CHARCOAL = colors.HexColor('#2d2a2c')
LABEL = colors.HexColor('#e0e5e7')
PALE_BLUE = colors.HexColor('#c9dadd')
INK = colors.HexColor('#1c1a1b')
WHITE = colors.HexColor('#f4f1f1')

WIDTH, HEIGHT = A5
INNER, OUTER, TOP, BOTTOM = 54, 40, 54, 50
TEXT_WIDTH = WIDTH - INNER - OUTER
INDENT = 14
LARGEST_WHOLE_TABLE = 12  # rows that must be on one page
FRONT_PAGES = 4  # the cover, its back, and the contents. Chapter 1 begins on page 1 after those

for name, file in {
    'Text': 'times',
    'Text-Bold': 'timesbd',
    'Text-Italic': 'timesi',
    'Text-BoldItalic': 'timesbi',
    'Typed': 'lucon',
    'Cover': 'pala',
}.items():
    pdfmetrics.registerFont(TTFont(name, FONTS / f'{file}.ttf'))
pdfmetrics.registerFontFamily(
    'Text', normal='Text', bold='Text-Bold', italic='Text-Italic', boldItalic='Text-BoldItalic'
)


def style(name, font='Text', size=10, leading=12.4, **options):
    return ParagraphStyle(
        name, fontName=font, fontSize=size, leading=leading, alignment=TA_LEFT, **options
    )


BODY = style('body', spaceAfter=6.5)
INTRODUCES = style('introduces', spaceAfter=6.5)
CHAPTER = style('chapter', 'Text-Bold', 15, 18, spaceAfter=22)
SECTION = style('section', 'Text-Bold', 11, 13.5, spaceBefore=13, spaceAfter=7, keepWithNext=1)
ITEM = style('item', leftIndent=INDENT, bulletIndent=2, spaceAfter=2.5)
CELL = style('cell', size=9.3, leading=11.3)
HEAD = style('head', 'Text-Italic', 9.3, 11.3)
CAPTION = style('caption', 'Text-Italic', 9, 11, spaceBefore=4, spaceAfter=10)
TYPED = style('typed', 'Typed', 7.6, 10.2, leftIndent=INDENT, spaceBefore=1, spaceAfter=8)
CONTENTS = [
    style('contents1', 'Text-Bold', 10, 12, spaceBefore=5),
    style('contents2', size=10, leading=12, leftIndent=0),
]


def curly(text):
    return text.replace("'", '\u2019')


def inline(text):
    """Turn a line's Markdown into what ReportLab reads."""
    text = text.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')
    pieces = re.split(r'(`[^`]+`)', text)
    for i, piece in enumerate(pieces):
        if piece.startswith('`'):
            pieces[i] = f'<font name="Typed" size="7.8">{piece[1:-1]}</font>'
        else:
            piece = re.sub(r'\*\*(.+?)\*\*', r'<b>\1</b>', piece)
            piece = re.sub(r'\*(.+?)\*', r'<i>\1</i>', piece)
            pieces[i] = curly(piece)
    return ''.join(pieces)


# ---- The pages ----


class Guide(BaseDocTemplate):
    """Left and right pages, with the chapter's name in the outer corner."""

    def __init__(self, path):
        super().__init__(
            str(path), pagesize=A5, title='Pantheon User Guide', author='Pantheon', subject=ISSUE
        )
        self.chapter = ''
        cover = Frame(0, 0, WIDTH, HEIGHT, id='cover')
        self.addPageTemplates([PageTemplate('cover', [cover], onPage=draw_cover)])
        for name, left in ('right', INNER), ('left', OUTER):
            frame = Frame(
                left, BOTTOM, TEXT_WIDTH, HEIGHT - TOP - BOTTOM, 0, 0, 0, 0, id=f'{name} frame'
            )
            other = 'left' if name == 'right' else 'right'
            template = PageTemplate(
                name, [frame], onPageEnd=self.draw_edges, autoNextPageTemplate=other
            )
            self.addPageTemplates([template])

    def handle_documentBegin(self):
        self.chapter = ''
        super().handle_documentBegin()

    def handle_pageBegin(self):
        super().handle_pageBegin()
        self.begins_chapter = False

    def draw_edges(self, canvas, _):
        """The chapter at the top, unless it begins here, and the page's number at the bottom."""
        page = canvas.getPageNumber()
        if page == 2:
            return
        number = str(page - FRONT_PAGES) if page > FRONT_PAGES else ('iii', 'iv')[page - 3]
        is_right = page % 2 == 1
        canvas.setFont('Text', 8)
        left = INNER if is_right else OUTER
        draw = canvas.drawRightString if is_right else canvas.drawString
        edge = left + TEXT_WIDTH if is_right else left
        if self.chapter and not self.begins_chapter:
            draw(edge, HEIGHT - 32, self.chapter)
        draw(edge, 28, number)
        canvas.drawCentredString(left + TEXT_WIDTH / 2, 28, ISSUE)

    def afterFlowable(self, flowable):
        level = getattr(flowable, 'level', None)
        if level is None:
            return
        page = self.page - FRONT_PAGES
        key = f'part{flowable.number}'
        self.canv.bookmarkPage(key)
        self.canv.addOutlineEntry(f'{flowable.number} {flowable.words}', key, level, closed=True)
        self.notify('TOCEntry', (level, f'{flowable.number}\t{flowable.words}', page, key))
        if level == 0:
            self.chapter = flowable.words
            self.begins_chapter = True


class Contents(TableOfContents):
    """Three columns, as in Acorn's guide: the number, the words, and the page."""

    def wrap(self, width, height):
        rows = []
        for level, text, page, key in self._lastEntries or [(0, '\t', 0, None)]:
            number, words = text.split('\t')
            link = f'<a href="#{key}">{words}</a>' if key else words
            rows.append(
                [Paragraph(number, CONTENTS[level]), Paragraph(link, CONTENTS[level]), str(page)]
            )
        self._table = Table(rows, colWidths=[34, width - 64, 30])
        self._table.setStyle(
            TableStyle(
                [
                    ('FONT', (2, 0), (2, -1), 'Text', 10),
                    ('ALIGN', (2, 0), (2, -1), 'RIGHT'),
                    ('VALIGN', (0, 0), (-1, -1), 'BOTTOM'),
                    ('LEFTPADDING', (0, 0), (-1, -1), 0),
                    ('RIGHTPADDING', (0, 0), (-1, -1), 0),
                    ('TOPPADDING', (0, 0), (-1, -1), 0),
                    ('BOTTOMPADDING', (0, 0), (-1, -1), 0.6),
                ]
            )
        )
        self.width, self.height = self._table.wrapOn(self.canv, width, height)
        return self.width, self.height


def draw_temple(canvas, x, y, size):
    """The Pantheon from the front, in the place of Acorn's acorn. "size" is half its width."""

    def block(half_width, bottom, top, colour=WHITE, middle=0.0):
        canvas.setFillColor(colour)
        canvas.rect(
            x + (middle - half_width) * size,
            y + bottom * size,
            2 * half_width * size,
            (top - bottom) * size,
            stroke=0,
            fill=1,
        )

    def gable(half_width, bottom, top, colour):
        path = canvas.beginPath()
        path.moveTo(x - half_width * size, y + bottom * size)
        path.lineTo(x, y + top * size)
        path.lineTo(x + half_width * size, y + bottom * size)
        path.close()
        canvas.setFillColor(colour)
        canvas.drawPath(path, stroke=0, fill=1)

    # The dome, with the rings of steps round its foot, and the round wall that carries it.
    canvas.setFillColor(WHITE)
    canvas.wedge(
        x - 0.78 * size, y - 0.12 * size, x + 0.78 * size, y + 0.92 * size, 0, 180, stroke=0, fill=1
    )
    block(0.86, 0.33, 0.40)
    block(0.94, 0.25, 0.32)
    block(1.0, -0.66, 0.23)
    # The porch stands in front of that, with a gap all round so that it can be seen.
    gable(0.90, 0.02, 0.50, PALE_BLUE)
    block(0.80, -0.66, 0.05, PALE_BLUE)
    gable(0.74, 0.07, 0.42, WHITE)
    block(0.74, -0.06, 0.03)
    for column in range(6):
        block(0.055, -0.60, -0.10, middle=(column - 2.5) * 0.264)
    block(0.80, -0.70, -0.62)
    block(1.0, -0.80, -0.72)


def draw_cover(canvas, _):
    """A charcoal cover with a pale label and a small square, as Acorn Scientific's books had."""
    canvas.setFillColor(CHARCOAL)
    canvas.rect(0, 0, WIDTH, HEIGHT, stroke=0, fill=1)
    label_height = WIDTH * 0.163
    bottom = HEIGHT * 0.965 - label_height
    left, right = WIDTH * 0.04, WIDTH * 0.768
    square_left, square_right = WIDTH * 0.785, WIDTH * 0.955
    canvas.setFillColor(LABEL)
    canvas.rect(left, bottom, right - left, label_height, stroke=0, fill=1)
    canvas.setFillColor(PALE_BLUE)
    canvas.rect(square_left, bottom, square_right - square_left, label_height, stroke=0, fill=1)
    canvas.setFillColor(INK)
    title = 'PANTHEON'
    room = (right - left) * 0.92
    size = 10 * room / pdfmetrics.stringWidth(title, 'Cover', 10)
    canvas.setFont('Cover', size)
    capitals = size * 0.69
    canvas.drawCentredString(
        (left + right) / 2, bottom + (label_height - capitals) / 2 + size * 0.01, title
    )
    middle = (square_left + square_right) / 2
    draw_temple(canvas, middle, bottom + label_height / 2, label_height * 0.40)
    canvas.setFillColor(WHITE)
    for row, words in enumerate(('USER', 'GUIDE')):
        text = canvas.beginText()
        text.setFont('Cover', 14)
        text.setCharSpace(1)
        width = pdfmetrics.stringWidth(words, 'Cover', 14) + len(words) - 1
        text.setTextOrigin(middle - width / 2, bottom - 18 - 15 * row)
        text.textOut(words)
        canvas.drawText(text)


# ---- The text ----


def heading(text, number, level):
    paragraph = Paragraph(f'{number}&nbsp;&nbsp;{inline(text)}', (CHAPTER, SECTION)[level])
    paragraph.level, paragraph.number, paragraph.words = level, number, curly(text)
    return paragraph


def table(rows):
    """Rows of cells. The first column is as wide as it needs to be, but not over half."""
    head, *body = rows
    cells = [[Paragraph(inline(c), HEAD) for c in head]]
    cells += [[Paragraph(inline(c), CELL) for c in row] for row in body]
    plain = [[re.sub(r'[`*]', '', c) for c in row] for row in rows]
    typed = [any('`' in row[i] for row in body) for i in range(len(head))]
    heads = [pdfmetrics.stringWidth(c, 'Text-Italic', 9.3) + 10 for c in head]
    widths = [
        max(
            pdfmetrics.stringWidth(
                row[i], 'Typed' if typed[i] else 'Text', 7.8 if typed[i] else 9.3
            )
            for row in plain
        )
        + 12
        for i in range(len(head) - 1)
    ]
    limit = TEXT_WIDTH * (0.5 if len(widths) == 1 else 0.34)
    widths = [max(min(w, limit), least) for w, least in zip(widths, heads, strict=False)]
    made = Table(cells, colWidths=[*widths, TEXT_WIDTH - sum(widths)], repeatRows=1, hAlign='LEFT')
    made.setStyle(
        TableStyle(
            [
                ('VALIGN', (0, 0), (-1, -1), 'TOP'),
                ('LEFTPADDING', (0, 0), (-1, -1), 0),
                ('RIGHTPADDING', (0, 0), (-1, -1), 8),
                ('TOPPADDING', (0, 0), (-1, -1), 1.5),
                ('BOTTOMPADDING', (0, 0), (-1, -1), 1.5),
                ('LINEBELOW', (0, 0), (-1, 0), 0.4, INK),
            ]
        )
    )
    made.spaceBefore, made.spaceAfter = 3, 10
    return made


def picture(caption, name):
    path = (HERE / name).resolve()
    width, height = ImageReader(str(path)).getSize()
    shown = TEXT_WIDTH if width > 1000 else TEXT_WIDTH * 0.75
    image = Image(str(path), shown, shown * height / width, hAlign='LEFT')
    return KeepTogether([image, Paragraph(inline(caption), CAPTION)])


def parts_of(text):
    """Split the Markdown into (kind, content)."""
    lines = iter(text.splitlines())
    paragraph = []
    for line in lines:
        is_text = line and not re.match(r'(#|```|- |\||!\[)', line)
        if paragraph and not is_text:
            yield 'text', ' '.join(paragraph)
            paragraph = []
        if is_text:
            paragraph.append(line)
        elif line.startswith('```'):
            block = []
            for typed in lines:
                if typed.startswith('```'):
                    break
                block.append(typed)
            yield 'typed', '\n'.join(block)
        elif line:
            yield {'#': 'heading', '-': 'item', '|': 'row', '!': 'picture'}[line[0]], line
    if paragraph:
        yield 'text', ' '.join(paragraph)


def add_shown(story, shown):
    """Add an example or a table, on one page with the text that introduces it."""
    if isinstance(shown, Table) and len(shown._cellvalues) > LARGEST_WHOLE_TABLE:
        story.append(shown)
        return
    group = [shown]
    while story and getattr(story[-1], 'style', None) in (INTRODUCES, SECTION):
        group.insert(0, story.pop())
    story.append(KeepTogether(group))


def story_of(text):
    """The guide's own pages, after the contents."""
    story, rows = [], []
    chapter = section = 0
    number = ''
    for kind, content in [*parts_of(text), ('end', '')]:
        if kind != 'row' and rows:
            add_shown(story, table([rows[0], *rows[2:]]))
            rows = []
        if kind == 'heading' and content.startswith('# '):
            words = content[2:]
            section = 0
            if re.match(r'[A-Z] ', words):  # an appendix
                number, words = words[0], words[2:]
            else:
                chapter += 1
                number = str(chapter)
            story += [PageBreak(), heading(words, number, 0)]
        elif kind == 'heading':
            section += 1
            story += [CondPageBreak(70), heading(content[3:], f'{number}.{section}', 1)]
        elif kind == 'item':
            story.append(Paragraph(inline(content[2:]), ITEM, bulletText='-'))
        elif kind == 'row':
            rows.append([c.strip() for c in content.strip('|').split('|')])
        elif kind == 'picture':
            story.append(picture(*re.match(r'!\[(.*)\]\((.*)\)', content).groups()))
        elif kind == 'typed':
            add_shown(story, Preformatted(content, TYPED))
        elif kind == 'text':
            # What it speaks of must be on the same page.
            story.append(Paragraph(inline(content), INTRODUCES if content[-1] == ':' else BODY))
        # A list needs some room after its last item.
        if kind != 'item' and len(story) > 1 and getattr(story[-2], 'style', None) is ITEM:
            story.insert(-1, Spacer(0, 4))
    return story


IMPRINT = """\
Pantheon is an experiment, and comes with no promise that it is fit for anything. It has only been
run in an emulator.

Pantheon has the MIT licence. It contains work of other people, which NOTICE.md lists with its
licences. Panos, its programs and its disc are Acorn Computers’.

This book follows the look of the *Panos Guide to Operations*, which Acorn published in July 1985.
It has nothing to do with Acorn, and none of its text is from there.

Every example at the prompt that says what the machine answers was typed into Pantheon by a test,
*tests/guide.py*, and gave that answer.
"""


def main():
    output = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent / 'pantheon-guide.pdf'
    text = (HERE / 'guide.md').read_text(encoding='utf8')
    story = [NextPageTemplate('left'), Spacer(1, 1), PageBreak()]
    story += [Spacer(0, HEIGHT - TOP - BOTTOM - 215)]
    story += [Paragraph(inline(p), BODY) for p in IMPRINT.split('\n\n')]
    story += [PageBreak(), Paragraph('Contents', CHAPTER), Contents()]
    story += story_of(text)
    Guide(output).multiBuild(story)
    print('made', output.name)


if __name__ == '__main__':
    main()
