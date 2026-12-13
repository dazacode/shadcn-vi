"""Generates shadcn-vi's docs from the component list and the headers.

Pure Python 3, no packages:

    python -I scripts/gen_docs.py            write README.md's generated blocks and docs/site/*.html
    python -I scripts/gen_docs.py --check    exit 1 if any of them is out of date (CI)
    python -I scripts/gen_docs.py --stage D  also assemble the deployable site in D (pages + images), to open locally

Inputs
  docs/components.json   [{slug, name, description, header, preview}, ...]. While it does not exist, the planned
                         component list below stands in and previews show as "pending".
  docs/components/*.png  one preview per component; docs/hero.png, docs/components/gallery-{dark,light}.png
  include/shadcn_vi/*.hpp  the API reference is built from the declarations and the comments above them
  docs/site/_src/*.html  hand-written page bodies; a comment at the top gives the title and description

Outputs
  README.md              the blocks between <!-- gen:NAME --> and <!-- /gen:NAME --> markers
  docs/site/*.html       every page, with the shared head (SEO, Open Graph, JSON-LD), navigation and footer
  docs/site/sitemap.xml

On the deployed site the images live under images/ (docs/*.png -> images/, docs/components/ -> images/components/).
"""
import html
import json
import os
import re
import shutil
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
DOCS = os.path.join(ROOT, 'docs')
SITE = os.path.join(DOCS, 'site')
SRC = os.path.join(SITE, '_src')
INCLUDE = os.path.join(ROOT, 'include', 'shadcn_vi')
README = os.path.join(ROOT, 'README.md')

BASE_URL = 'https://dazacode.github.io/shadcn-vi/'
REPO_URL = 'https://github.com/dazacode/shadcn-vi'
SITE_NAME = 'shadcn-vi'

# The component set planned for 1.0, in shadcn/ui's own names. Used until docs/components.json exists, and to fill
# fields an entry leaves out.
PLANNED = [
    ('accordion', 'Stacked headings that each expand to show a section of content.'),
    ('alert', 'A callout for important information, with an optional icon and description.'),
    ('alert-dialog', 'A modal dialog that interrupts with an important message and waits for a response.'),
    ('aspect-ratio', 'Lays content out at a fixed width-to-height ratio.'),
    ('avatar', 'A rounded image with a fallback for a missing picture.'),
    ('badge', 'A small label for a status or a count.'),
    ('breadcrumb', 'The path to the current view as a row of links.'),
    ('button', 'Default, secondary, outline, ghost and destructive buttons in several sizes, with icons.'),
    ('button-group', 'Buttons joined into one control.'),
    ('calendar', 'A month grid for picking a date.'),
    ('card', 'A bordered surface with a header, content and footer.'),
    ('carousel', 'A row of slides with previous and next controls.'),
    ('chart', 'Bar, line and area charts in the theme\'s chart colours.'),
    ('checkbox', 'A box the player can tick and untick.'),
    ('collapsible', 'A panel that expands and collapses.'),
    ('combobox', 'A select with a filter field.'),
    ('command', 'A searchable list of commands: a command palette.'),
    ('context-menu', 'A menu of actions for the focused item.'),
    ('data-table', 'A table with sorting, row selection and paging.'),
    ('date-picker', 'A field that opens a calendar.'),
    ('dialog', 'A modal window over the rest of the UI.'),
    ('drawer', 'A panel that slides in from the bottom edge.'),
    ('dropdown-menu', 'A menu that opens from a button.'),
    ('empty', 'A placeholder for a view with no content yet.'),
    ('field', 'A label, control, description and error message laid out together.'),
    ('hover-card', 'A preview card shown while an item has focus.'),
    ('input', 'A single-line text field.'),
    ('input-group', 'An input with icons, text or buttons attached.'),
    ('input-otp', 'A row of one-character cells for a one-time code.'),
    ('item', 'A row with media, a title, a description and actions.'),
    ('kbd', 'A key cap for keyboard and controller hints.'),
    ('label', 'Text that names a control.'),
    ('material', 'An Apple-style translucent panel with a hairline border and a wide shadow (not in shadcn/ui).'),
    ('menubar', 'A horizontal bar of menus, as in desktop applications.'),
    ('navigation-menu', 'Top-level links with panels of sub-links.'),
    ('pagination', 'Previous, next and page-number controls.'),
    ('popover', 'Floating content anchored to a control.'),
    ('progress', 'A bar that shows how far a task has got.'),
    ('radio-group', 'A set of options of which exactly one is selected.'),
    ('resizable', 'Panels with a handle between them that changes their sizes.'),
    ('scroll-area', 'A region that scrolls its content, with a thin scrollbar.'),
    ('select', 'A list of options that opens from a trigger.'),
    ('separator', 'A 1 px line between pieces of content.'),
    ('sheet', 'A panel that slides in from a screen edge.'),
    ('sidebar', 'A collapsible side navigation panel.'),
    ('skeleton', 'A placeholder shape shown while content loads.'),
    ('slider', 'A track with a thumb for choosing a value in a range.'),
    ('sonner', 'A toast notification that slides in from a screen corner.'),
    ('spinner', 'An animated loading indicator.'),
    ('switch', 'An on/off toggle.'),
    ('table', 'Rows and columns with a header and an optional caption.'),
    ('tabs', 'Views switched by a row of tab triggers.'),
    ('textarea', 'A multi-line text field.'),
    ('toggle', 'A two-state button.'),
    ('toggle-group', 'A set of toggles, single or multiple choice.'),
    ('tooltip', 'A short label shown next to the focused item.'),
]
SPECIAL_NAMES = {'input-otp': 'Input OTP'}

# Pages in navigation order: (file, nav label). Bodies come from docs/site/_src/<file>, except the generated ones.
PAGES = [
    ('index.html', 'Overview'),
    ('getting-started.html', 'Getting started'),
    ('example.html', 'Example mod'),
    ('components.html', 'Components'),
    ('theming.html', 'Theming'),
    ('api.html', 'API reference'),
    ('faq.html', 'FAQ'),
]
HEADER_ORDER = ['shadcn_vi.hpp', 'core.hpp', 'components.hpp', 'layout.hpp', 'anim.hpp', 'text_dwrite.hpp',
                'backend_shvi.hpp', 'backend_gdiplus.hpp']
SKIP_HEADERS = {'assets.hpp'}   # generated texture data


def esc(s):
    return html.escape(s, quote=True)


def rel(path):
    return os.path.relpath(path, ROOT).replace(os.sep, '/')


def exists(rel_path):
    return os.path.isfile(os.path.join(ROOT, rel_path))


# ---- components ------------------------------------------------------------------------------------------------------
def slug_name(slug):
    return SPECIAL_NAMES.get(slug, ' '.join(w.capitalize() for w in slug.split('-')))


def load_components():
    """The component list and whether it came from docs/components.json."""
    planned = {slug: desc for slug, desc in PLANNED}
    path = os.path.join(DOCS, 'components.json')
    real = os.path.isfile(path)
    if real:
        with open(path, encoding='utf-8') as f:
            data = json.load(f)
        if isinstance(data, dict):
            data = data.get('components', [])
    else:
        data = [{'slug': slug} for slug, _ in PLANNED]
    out = []
    for e in data:
        slug = e.get('slug', '').strip()
        if not slug:
            continue
        preview = e.get('preview') or f'docs/components/{slug}.png'
        preview = preview.lstrip('./')
        if not preview.startswith('docs/'):
            preview = 'docs/' + preview
        out.append({
            'slug': slug,
            'name': e.get('name') or slug_name(slug),
            'description': (e.get('description') or planned.get(slug, '')).strip(),
            'header': os.path.basename((e.get('header') or '').strip().replace('\\', '/')),
            'preview': preview,
            'has_preview': exists(preview),
        })
    return out, real


def site_image(repo_path):
    """docs/x.png -> images/x.png (the deployed layout)."""
    return 'images/' + repo_path[len('docs/'):]


# ---- README blocks ---------------------------------------------------------------------------------------------------
def readme_components(comps):
    rows = ['| Component | Preview | Header | Description |', '|---|---|---|---|']
    for c in comps:
        name = f'[{c["name"]}]({BASE_URL}components.html#{c["slug"]})'
        if c['has_preview']:
            prev = (f'<a href="{c["preview"]}"><img src="{c["preview"]}" alt="{esc(c["name"])} preview" '
                    f'width="200"></a>')
        else:
            prev = 'pending'
        header = f'`{c["header"]}`' if c['header'] else 'pending'
        rows.append(f'| {name} | {prev} | {header} | {c["description"]} |')
    return '\n'.join(rows)


def readme_screenshots():
    shots = []
    for path, alt in [('docs/components/gallery-dark.png', 'Every component in the dark theme'),
                      ('docs/components/gallery-light.png', 'Every component in the light theme'),
                      ('docs/player.png', 'The Spotify Radio mod\'s player panel and toast, drawn with shadcn-vi')]:
        if exists(path):
            shots.append((path, alt))
    if not any(p.startswith('docs/components/gallery') for p, _ in shots) and exists('docs/components.png'):
        shots.insert(0, ('docs/components.png', 'The component sheet'))
    if not shots:
        return '_Screenshots are rendered by the preview target (`cmake --build build --target preview`)._'
    return '\n\n'.join(f'![{alt}]({path})' for path, alt in shots)


def replace_block(text, name, body):
    pat = re.compile(r'(<!-- gen:%s -->\n)(.*?)(<!-- /gen:%s -->)' % (name, name), re.S)
    if not pat.search(text):
        raise SystemExit(f'README.md has no <!-- gen:{name} --> block')
    return pat.sub(lambda m: m.group(1) + body.rstrip('\n') + '\n' + m.group(3), text, count=1)


# ---- header parsing (API reference) ----------------------------------------------------------------------------------
def mask_code(text):
    """text with comments and string / char literal contents blanked (same length), so braces can be counted."""
    out = list(text)
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith('//', i):
            j = text.find('\n', i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = ' '
            i = j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if out[k] != '\n':
                    out[k] = ' '
            i = j
        elif c in '"\'':
            # Skip digit separators such as 1'000.
            if c == "'" and i > 0 and text[i - 1].isalnum() and i + 1 < n and text[i + 1].isalnum() and \
                    text[i - 1].isdigit():
                i += 1
                continue
            j = i + 1
            while j < n and text[j] != c and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            for k in range(i + 1, min(j, n)):
                out[k] = ' '
            i = j + 1
        else:
            i += 1
    return ''.join(out)


def header_summary(lines):
    """The comment block at the top of a header, before #pragma once."""
    out = []
    for line in lines:
        s = line.strip()
        if s.startswith('//'):
            out.append(s[2:].strip())
        elif s == '':
            if out:
                out.append('')
        else:
            break
    return out


RULE = re.compile(r'^-{2,}.*-{4,}$|^-{4,}')


def doc_comment(lines, start):
    """The // lines directly above lines[start], without section rules."""
    out = []
    i = start - 1
    while i >= 0 and lines[i].strip().startswith('//'):
        out.append(lines[i].strip()[2:].strip())
        i -= 1
    out.reverse()
    return [l for l in out if not RULE.match(l)]


def decl_name(sig):
    m = re.match(r'(?:template\s*<.*?>\s*)?(?:struct|class|enum\s+class|enum|union)\s+(\w+)', sig)
    if m:
        return m.group(1), 'type'
    m = re.match(r'using\s+(\w+)', sig)
    if m:
        return m.group(1), 'alias'
    if '(' in sig and not re.search(r'[={]', sig.split('(')[0]):
        m = re.search(r'(operator\S+|~?\w+)\s*$', sig.split('(')[0].strip())
        return (m.group(1) if m else sig.split('(')[0].strip()), 'function'
    # Variables, possibly several declarators: inline constexpr Type xs{12, 16}, sm{14, 20};
    names = []
    for n in re.findall(r'(\w+)\s*(?:\[[^\]]*\])?\s*(?:\{|=)', mask_code(sig)):
        if n not in names:
            names.append(n)
    return (', '.join(names) if names else sig.rstrip(';').split()[-1]), 'variable'


def collapse_body(body_lines, masked_lines, is_class):
    """A struct / class body with member function bodies collapsed and private sections dropped."""
    out = []
    depth = 0
    private = is_class
    skip_to = None
    for line, m in zip(body_lines, masked_lines):
        opens, closes = m.count('{'), m.count('}')
        s = line.strip()
        if skip_to is not None:
            depth += opens - closes
            if depth <= skip_to:
                skip_to = None
            continue
        if depth == 0 and re.match(r'^(public|private|protected)\s*:', s):
            private = not s.startswith('public')
            continue
        if private:
            depth += opens - closes
            continue
        if depth == 0 and opens > closes:
            # A member whose body runs over several lines: keep the line up to its brace.
            cut = m.index('{')
            out.append(line[:cut].rstrip() + ' { ... }')
            skip_to = depth
            depth += opens - closes
            continue
        depth += opens - closes
        if s or (out and out[-1].strip()):
            out.append(line)
    # Dedent to the body's own indent.
    while out and not out[-1].strip():
        out.pop()
    ind = min((len(l) - len(l.lstrip()) for l in out if l.strip()), default=0)
    return [l[ind:].rstrip() for l in out]


def parse_header(path):
    with open(path, encoding='utf-8') as f:
        text = f.read()
    lines = text.split('\n')
    masked = mask_code(text).split('\n')
    summary = header_summary(lines)
    decls = []
    depth = 0          # braces that are not namespaces
    ns_stack = []      # brace kinds: 'ns' or 'x'
    namespaces = []
    i = 0
    while i < len(lines):
        line, m = lines[i], masked[i]
        s = line.strip()
        if depth == 0 and s and not s.startswith('//') and not s.startswith('#') and not s.startswith('}'):
            nm = re.match(r'namespace\s+([\w:]*)\s*\{', s)
            if nm:
                ns_stack.append('ns')
                namespaces.append(nm.group(1))
                i += 1
                continue
            if re.match(r'namespace\s+\w+\s*=', s) or s.startswith('extern "C"'):
                i += 1
                continue
            # A declaration: gather lines until its braces close and it ends.
            start = i
            d = 0
            j = i
            while j < len(lines):
                mj = masked[j]
                d += mj.count('{') - mj.count('}')
                end = mj.rstrip()
                if d <= 0 and (end.endswith(';') or end.endswith('}')):
                    break
                j += 1
            chunk, mchunk = lines[start:j + 1], masked[start:j + 1]
            decls.append(make_decl(chunk, mchunk, doc_comment(lines, start), namespaces))
            i = j + 1
            continue
        for ch in m:
            if ch == '{':
                ns_stack.append('x')
                depth += 1
            elif ch == '}' and ns_stack:
                if ns_stack.pop() == 'ns':
                    if namespaces:
                        namespaces.pop()
                else:
                    depth -= 1
        i += 1
    return summary, [d for d in decls if d and d['ns'].startswith('shadcn_vi')]


def make_decl(chunk, mchunk, doc, namespaces):
    joined_m = '\n'.join(mchunk)
    first = chunk[0].strip()
    is_type = re.match(r'(template\s*<.*?>\s*)?(struct|class|enum|union)\b', first) and '(' not in first.split('{')[0]
    if first.startswith('static_assert') or first.startswith('using namespace'):
        return None
    if is_type and '{' in joined_m:
        # Head up to the opening brace, body collapsed, closing line.
        open_line = next(k for k, ml in enumerate(mchunk) if '{' in ml)
        head = ' '.join(l.strip() for l in chunk[:open_line + 1])
        head = head[:head.index('{')].rstrip() if '{' in head else head
        if open_line == len(chunk) - 1:
            # One line: struct X { ... };
            code = ' '.join(l.strip() for l in chunk)
        else:
            body = collapse_body(chunk[open_line + 1:-1], mchunk[open_line + 1:-1], first.startswith('class') or
                                 ' class ' in head)
            code = head + ' {\n' + '\n'.join(('    ' + l) if l else '' for l in body) + '\n};'
        sig = head
    else:
        # Functions: the signature up to the body. Variables and aliases: the whole statement.
        if '{' in joined_m and '(' in joined_m.split('{')[0] and '=' not in joined_m.split('(')[0]:
            cut = joined_m.index('{')
            flat = '\n'.join(chunk)[:cut]
            code = re.sub(r'\s+', ' ', flat).strip() + ';'
        else:
            code = re.sub(r'[ \t]+', ' ', '\n'.join(l.strip() for l in chunk)).strip()
            code = re.sub(r'\s*//.*$', '', code, flags=re.M)
            if len(code) > 400:
                code = code[:code.index('{')].rstrip() + ' { ... };' if '{' in code else code[:400] + ' ...'
        sig = code
    name, kind = decl_name(sig.strip())
    return {'name': name, 'kind': kind, 'code': code, 'doc': doc, 'ns': '::'.join(n for n in namespaces if n)}


def headers():
    files = sorted(f for f in os.listdir(INCLUDE) if f.endswith('.hpp') and f not in SKIP_HEADERS) \
        if os.path.isdir(INCLUDE) else []
    return sorted(files, key=lambda f: (HEADER_ORDER.index(f) if f in HEADER_ORDER else len(HEADER_ORDER), f))


# ---- HTML ------------------------------------------------------------------------------------------------------------
def prose(lines):
    """Comment lines to paragraphs (blank comment lines split them; indented lines become code)."""
    paras, cur, code = [], [], []

    def flush():
        if cur:
            paras.append('<p>' + inline(' '.join(cur)) + '</p>')
            cur.clear()
        if code:
            paras.append('<pre><code>' + esc('\n'.join(code)) + '</code></pre>')
            code.clear()

    for l in lines:
        if not l.strip():
            flush()
        elif l.startswith('  ') or re.match(r'^(sv::|#include|ui\.|text\.)', l):
            if cur:
                flush()
            code.append(l.rstrip())
        else:
            if code:
                flush()
            cur.append(l.strip())
    flush()
    return '\n'.join(paras)


def inline(s):
    """Escapes, then marks `code` spans."""
    s = esc(s)
    return re.sub(r'`([^`]+)`', r'<code>\1</code>', s)


def anchor(*parts):
    return '-'.join(re.sub(r'[^a-z0-9]+', '-', p.lower()).strip('-') for p in parts if p)


def api_body():
    files = headers()
    toc, sections = [], []
    for f in files:
        summary, decls = parse_header(os.path.join(INCLUDE, f))
        stem = f[:-4]
        toc.append(f'<li><a href="#{anchor(stem)}"><code>{esc(f)}</code></a></li>')
        seen = {}
        items = []
        for d in decls:
            base = anchor(stem, d['name'])
            seen[base] = seen.get(base, 0) + 1
            aid = base if seen[base] == 1 else f'{base}-{seen[base]}'
            ns = f'<span class="ns">{esc(d["ns"].replace("shadcn_vi", "sv"))}::</span>' if d['ns'] else ''
            items.append(
                f'<article class="decl" id="{aid}">\n'
                f'<h3><a href="#{aid}">{ns}<code>{esc(d["name"])}</code></a> <span class="kind">{d["kind"]}</span></h3>\n'
                + (prose(d['doc']) + '\n' if d['doc'] else '')
                + f'<pre><code>{esc(d["code"])}</code></pre>\n</article>')
        sections.append(
            f'<section class="api-header" id="{anchor(stem)}">\n'
            f'<h2><code>&lt;shadcn_vi/{esc(f)}&gt;</code></h2>\n'
            f'{prose(summary)}\n' + '\n'.join(items) + '\n</section>')
    if not files:
        sections.append('<p>No headers found.</p>')
    return f'''<div class="page-head">
<h1>API reference</h1>
<p class="lede">Every public declaration in <code>include/shadcn_vi/</code>, with the comment written above it in the
header. Everything lives in namespace <code>shadcn_vi</code>; <code>shadcn_vi.hpp</code> adds the alias
<code>sv</code>. This page is generated from the headers by <code>scripts/gen_docs.py</code>.</p>
</div>
<nav class="toc" aria-label="Headers"><h2>Headers</h2><ul>
{chr(10).join(toc)}
<li><code>assets.hpp</code> (generated texture data, not listed)</li>
</ul></nav>
{chr(10).join(sections)}'''


def components_body(comps, real):
    cards, sections = [], []
    for c in comps:
        img = site_image(c['preview'])
        thumb = (f'<img src="{img}" alt="" loading="lazy" width="400" height="225">' if c['has_preview']
                 else '<span class="pending">Preview pending</span>')
        cards.append(f'<li><a href="#{c["slug"]}">{thumb}<span>{esc(c["name"])}</span></a></li>')
        figure = (f'<figure><a href="{img}"><img src="{img}" alt="{esc(c["name"])} rendered by shadcn-vi" '
                  f'loading="lazy"></a></figure>' if c['has_preview']
                  else '<p class="pending-box">The preview for this component is not rendered yet.</p>')
        header = (f'<p class="meta">Header: <a href="api.html#{anchor(c["header"][:-4] if c["header"].endswith(".hpp") else c["header"])}">'
                  f'<code>&lt;shadcn_vi/{esc(c["header"])}&gt;</code></a></p>' if c['header'] else '')
        shadcn = '' if c['slug'] == 'material' else (
            f'<p class="meta">shadcn/ui reference: <a href="https://ui.shadcn.com/docs/components/{c["slug"]}">'
            f'ui.shadcn.com/docs/components/{c["slug"]}</a></p>')
        sections.append(f'''<section class="component" id="{c["slug"]}">
<h2><a href="#{c["slug"]}">{esc(c["name"])}</a></h2>
<p>{inline(c["description"])}</p>
{figure}
{header}
{shadcn}
</section>''')
    note = '' if real else ('\n<p class="note">The component previews are being rendered for 1.0. Until they are, '
                            'this page lists the planned set.</p>')
    gallery = ''
    for path, label in [('docs/components/gallery-dark.png', 'Dark theme'),
                        ('docs/components/gallery-light.png', 'Light theme')]:
        if exists(path):
            gallery += (f'<figure><a href="{site_image(path)}"><img src="{site_image(path)}" '
                        f'alt="Every shadcn-vi component, {label.lower()}" loading="lazy"></a>'
                        f'<figcaption>{label}</figcaption></figure>\n')
    gallery = f'<div class="gallery">\n{gallery}</div>' if gallery else ''
    return f'''<div class="page-head">
<h1>Components</h1>
<p class="lede">{len(comps)} components that follow shadcn/ui, redrawn for ScriptHook VI with rectangles, text and
images.
Each preview is rendered offline by the GDI+ preview backend from the same layout code a mod runs in game.</p>{note}
</div>
{gallery}
<ul class="component-grid">
{chr(10).join(cards)}
</ul>
{chr(10).join(sections)}'''


def read_src(name):
    path = os.path.join(SRC, name)
    with open(path, encoding='utf-8') as f:
        text = f.read()
    meta = {}
    m = re.match(r'\s*<!--(.*?)-->\s*', text, re.S)
    if m:
        for line in m.group(1).strip().splitlines():
            if ':' in line:
                k, v = line.split(':', 1)
                meta[k.strip()] = ' '.join(v.split())
        text = text[m.end():]
    return meta, text.strip()


def json_ld(page_url, description):
    data = {
        '@context': 'https://schema.org',
        '@type': 'SoftwareSourceCode',
        'name': SITE_NAME,
        'description': description,
        'url': BASE_URL,
        'codeRepository': REPO_URL,
        'programmingLanguage': {'@type': 'ComputerLanguage', 'name': 'C++', 'alternateName': 'C++20'},
        'runtimePlatform': 'Windows, ScriptHook VI',
        'license': 'https://opensource.org/licenses/MIT',
        'author': {'@type': 'Person', 'name': 'dazacode', 'url': 'https://github.com/dazacode'},
        'keywords': 'GTA 6 mod UI, GTA VI ScriptHook, ScriptHookVI menu, shadcn C++, shadcn/ui, '
                    'immediate mode UI, game overlay UI library, header-only C++20',
        'image': BASE_URL + 'images/hero.png',
    }
    if page_url != BASE_URL:
        data = {'@context': 'https://schema.org', '@type': 'TechArticle', 'headline': description,
                'url': page_url, 'isPartOf': {'@type': 'WebSite', 'name': SITE_NAME, 'url': BASE_URL},
                'about': {'@type': 'SoftwareSourceCode', 'name': SITE_NAME, 'codeRepository': REPO_URL}}
    return json.dumps(data, indent=2, ensure_ascii=False).replace('</', '<\\/')


def render(page, title, description, body):
    url = BASE_URL if page == 'index.html' else BASE_URL + page
    full_title = title if page == 'index.html' else f'{title} | {SITE_NAME}'
    nav = '\n'.join(
        f'<li><a href="{"./" if p == "index.html" else p}"{" aria-current=\"page\"" if p == page else ""}>{label}</a></li>'
        for p, label in PAGES)
    return f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{esc(full_title)}</title>
<meta name="description" content="{esc(description)}">
<link rel="canonical" href="{url}">
<link rel="icon" href="favicon.svg" type="image/svg+xml">
<link rel="stylesheet" href="style.css">
<meta name="theme-color" content="#09090b">
<meta property="og:type" content="website">
<meta property="og:site_name" content="{SITE_NAME}">
<meta property="og:title" content="{esc(full_title)}">
<meta property="og:description" content="{esc(description)}">
<meta property="og:url" content="{url}">
<meta property="og:image" content="{BASE_URL}images/hero.png">
<meta property="og:image:width" content="1280">
<meta property="og:image:height" content="640">
<meta property="og:image:alt" content="shadcn-vi: shadcn/ui components drawn in a GTA VI ScriptHook mod">
<meta name="twitter:card" content="summary_large_image">
<meta name="twitter:title" content="{esc(full_title)}">
<meta name="twitter:description" content="{esc(description)}">
<meta name="twitter:image" content="{BASE_URL}images/hero.png">
<script type="application/ld+json">
{json_ld(url, description)}
</script>
</head>
<body>
<a class="skip" href="#main">Skip to content</a>
<header class="site-header">
<div class="wrap">
<a class="brand" href="./"><img src="favicon.svg" alt="" width="24" height="24"><span>shadcn-vi</span></a>
<nav aria-label="Main"><ul>
{nav}
<li><a href="{REPO_URL}">GitHub</a></li>
</ul></nav>
</div>
</header>
<main id="main" class="wrap">
{body}
</main>
<footer class="site-footer">
<div class="wrap">
<p>shadcn-vi is MIT licensed. The design follows <a href="https://ui.shadcn.com">shadcn/ui</a> (MIT) and the icon
shapes follow <a href="https://lucide.dev">Lucide</a> (ISC).</p>
<p>Not affiliated with or endorsed by shadcn, Vercel, Lucide, Rockstar Games or Take-Two Interactive.</p>
<p><a href="{REPO_URL}">Source on GitHub</a> &middot; <a href="{REPO_URL}/blob/main/CHANGELOG.md">Changelog</a>
&middot; <a href="{REPO_URL}/issues">Issues</a></p>
</div>
</footer>
</body>
</html>
'''


def sitemap():
    urls = '\n'.join(f'  <url><loc>{BASE_URL if p == "index.html" else BASE_URL + p}</loc></url>' for p, _ in PAGES)
    return (f'<?xml version="1.0" encoding="UTF-8"?>\n'
            f'<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n{urls}\n</urlset>\n')


def not_found():
    body = '''<div class="page-head">
<h1>Page not found</h1>
<p class="lede">That page does not exist. Try the <a href="./">overview</a>, the
<a href="components.html">component list</a> or the <a href="api.html">API reference</a>.</p>
</div>'''
    html_ = render('404.html', 'Page not found', 'shadcn-vi: page not found.', body)
    # Absolute paths: GitHub Pages serves 404.html for any missing path, at any depth.
    html_ = html_.replace('href="style.css"', f'href="{BASE_URL}style.css"')
    html_ = html_.replace('href="favicon.svg"', f'href="{BASE_URL}favicon.svg"')
    html_ = html_.replace('src="favicon.svg"', f'src="{BASE_URL}favicon.svg"')
    html_ = re.sub(r'href="(\./|[a-z-]+\.html)"', lambda m: f'href="{BASE_URL}{"" if m.group(1) == "./" else m.group(1)}"',
                   html_)
    return html_.replace('<link rel="canonical" href="https://dazacode.github.io/shadcn-vi/404.html">\n', '') \
        .replace('<meta name="description"', '<meta name="robots" content="noindex">\n<meta name="description"')


# ---- main ------------------------------------------------------------------------------------------------------------
def outputs():
    comps, real = load_components()
    files = {}
    with open(README, encoding='utf-8') as f:
        readme = f.read()
    readme = replace_block(readme, 'components', readme_components(comps))
    readme = replace_block(readme, 'screenshots', readme_screenshots())
    files[README] = readme

    generated = {
        'components.html': ('Components: shadcn/ui for GTA VI mods',
                            f'The {len(comps)} shadcn/ui components in shadcn-vi, a C++20 UI library for GTA VI '
                            'ScriptHook mods, each with a rendered preview.',
                            components_body(comps, real)),
        'api.html': ('C++ API reference',
                     'API reference for shadcn-vi: the Ui context, theme, components, layout, animation and '
                     'backends of the header-only C++20 ScriptHook VI UI library.',
                     api_body()),
    }
    for page, _ in PAGES:
        if page in generated:
            title, desc, body = generated[page]
        else:
            meta, body = read_src(page)
            title, desc = meta.get('title', SITE_NAME), meta.get('description', '')
        files[os.path.join(SITE, page)] = render(page, title, desc, body)
    files[os.path.join(SITE, '404.html')] = not_found()
    files[os.path.join(SITE, 'sitemap.xml')] = sitemap()
    return files, real


def stage(dest):
    """The deployable site: docs/site (without _src) plus docs/*.png and docs/components/ under images/."""
    dest = os.path.abspath(dest)
    if os.path.isdir(dest):
        shutil.rmtree(dest)
    shutil.copytree(SITE, dest, ignore=shutil.ignore_patterns('_src'))
    img = os.path.join(dest, 'images')
    os.makedirs(img, exist_ok=True)
    for f in os.listdir(DOCS):
        if f.lower().endswith(('.png', '.jpg', '.svg')):
            shutil.copy2(os.path.join(DOCS, f), img)
    comp = os.path.join(DOCS, 'components')
    if os.path.isdir(comp):
        shutil.copytree(comp, os.path.join(img, 'components'),
                        ignore=lambda d, names: [n for n in names if not n.lower().endswith(('.png', '.jpg'))])
    open(os.path.join(dest, '.nojekyll'), 'w').close()
    if not os.path.isfile(os.path.join(img, 'hero.png')):
        print('warning: docs/hero.png is missing; the Open Graph image will 404', file=sys.stderr)
    print(f'staged {rel(dest) if dest.startswith(ROOT) else dest}')


def main(argv):
    check = '--check' in argv
    files, real = outputs()
    stale = []
    for path, content in files.items():
        old = None
        if os.path.isfile(path):
            with open(path, encoding='utf-8', newline='') as f:
                old = f.read().replace('\r\n', '\n')
        if old != content:
            stale.append(rel(path))
            if not check:
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, 'w', encoding='utf-8', newline='\n') as f:
                    f.write(content)
    source = 'docs/components.json' if real else 'the planned component list (docs/components.json not found)'
    if check:
        if stale:
            print('out of date (run python scripts/gen_docs.py):\n  ' + '\n  '.join(stale), file=sys.stderr)
            return 1
        print(f'docs up to date ({source})')
    else:
        print(f'components from {source}')
        print('wrote ' + (', '.join(stale) if stale else 'nothing (up to date)'))
    if '--stage' in argv:
        k = argv.index('--stage')
        if k + 1 >= len(argv):
            raise SystemExit('--stage needs a folder')
        stage(argv[k + 1])
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
