#!/usr/bin/env python3
"""
Add, remove, rename or move a source file of the game DLL in every build file that names it.

The DLL's .cpp and .h files are listed by hand in several places, and a file added in one and forgotten in
another breaks one of the builds:

  CvGameCoreDLL_Expansion2/*.vcxproj           ClCompile (.cpp) and ClInclude (.h) items of every Visual
                                               Studio project (VoxPopuli, the default one, vs2010, vs2012,
                                               vs2015)
  CvGameCoreDLL_Expansion2/*.vcxproj.filters   the same items with the Solution Explorer folder of each file
  build_vp_clang*.py                           the CPP = [...] list of the clang builds (the 64-bit build in
                                               64bit/, when present, compiles this same list)
  64bit/tools/x64-dll/narrowing-baseline.tsv   when present: the 64-bit build's warning baseline names files by
                                               path, so a rename or a move updates its file column

The solutions (*.sln) name the projects, not source files, and are not changed.

Usage (from anywhere; paths are relative to CvGameCoreDLL_Expansion2, '/' or '\\' both work):

  python scripts/dll_source_files.py check
  python scripts/dll_source_files.py add    CvFoo.cpp [--create] [--filter NAME]
  python scripts/dll_source_files.py remove CvFoo.cpp [--delete]
  python scripts/dll_source_files.py rename CvFoo.cpp CvBar.cpp
  python scripts/dll_source_files.py move   CvFoo.cpp Lua [--filter NAME]

  A .cpp path also covers the .h of the same name next to it when that header exists or is listed anywhere
  (--no-header: the .cpp only). A .h path covers the header alone. Every command takes --dry-run, which
  prints the changes as a diff and writes nothing, and --root to name the repository root (default: the
  folder above this script).

Each file keeps its encoding, byte order mark, line endings, indentation and entry layout: new entries copy
the layout most entries of that file already have (the VoxPopuli project's per-file precompiled header
settings, for instance) and go in sorted position next to the entries of the same folder. Nothing is
written unless every file can be changed.

check reports every source file that is listed in one place and missing from another, listed twice in one
place, or listed but missing on disk, and exits with 1 when it finds any. Files on disk that no place lists
are printed for information only.

Standard library only; Python 3.8 or later.
"""

import argparse
import difflib
import os
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

PROJECT_DIR = 'CvGameCoreDLL_Expansion2'
PCH_CPP = '_precompile.cpp'
BASELINE = Path('64bit') / 'tools' / 'x64-dll' / 'narrowing-baseline.tsv'
KIND_OF_EXT = {'.cpp': 'ClCompile', '.h': 'ClInclude'}

ENTRY_RE = re.compile(r'<(ClCompile|ClInclude)\b[^>]*?\bInclude="([^"]*)"[^>]*?(/?)>')
FILTER_RE = re.compile(r'<Filter>([^<]*)</Filter>')
FILTER_DEF_RE = re.compile(r'<Filter\s+Include="([^"]*)"')
PY_ITEM_RE = re.compile(r"""^(\s*)(['"])(.*?)\2(\s*,?\s*(?:#.*)?)$""")


class Refused(Exception):
    pass


# ---------------------------------------------------------------------------------------------------------------
# Paths

def norm(path: str) -> str:
    """A path relative to the project folder, with backslashes, as the project files write it."""
    p = path.strip().replace('/', '\\')
    while p.startswith('.\\'):
        p = p[2:]
    if p.lower().startswith(PROJECT_DIR.lower() + '\\'):
        p = p[len(PROJECT_DIR) + 1:]
    if not p or p.startswith('\\') or ':' in p or '..' in p.split('\\'):
        raise Refused(f'{path}: give a path inside {PROJECT_DIR}')
    return p


def key(path: str) -> str:
    return path.replace('/', '\\').lower()


def folder(path: str) -> str:
    return path.rpartition('\\')[0].lower()


def ext(path: str) -> str:
    return os.path.splitext(path)[1].lower()


def header_of(cpp: str) -> str:
    return cpp[:-len('.cpp')] + '.h'


# ---------------------------------------------------------------------------------------------------------------
# Text files that keep their bytes

class TextFile:
    def __init__(self, path: Path):
        self.path = path
        raw = path.read_bytes()
        self.bom = raw.startswith(b'\xef\xbb\xbf')
        text = raw[3:].decode('utf-8') if self.bom else raw.decode('utf-8')
        self.lines = text.splitlines(keepends=True)
        self.original = list(self.lines)
        crlf = sum(1 for l in self.lines if l.endswith('\r\n'))
        self.eol = '\r\n' if crlf * 2 >= len(self.lines) and crlf else '\n'

    def eol_near(self, index: int) -> str:
        for i in (index - 1, index, index + 1):
            if 0 <= i < len(self.lines):
                line = self.lines[i]
                if line.endswith('\r\n'):
                    return '\r\n'
                if line.endswith('\n'):
                    return '\n'
        return self.eol

    def changed(self) -> bool:
        return self.lines != self.original

    def data(self) -> bytes:
        body = ''.join(self.lines).encode('utf-8')
        return (b'\xef\xbb\xbf' + body) if self.bom else body

    def diff(self, root: Path) -> str:
        name = self.path.relative_to(root).as_posix()
        return ''.join(difflib.unified_diff([l.rstrip('\r\n') + '\n' for l in self.original],
                                            [l.rstrip('\r\n') + '\n' for l in self.lines],
                                            'a/' + name, 'b/' + name, n=1))


def insert_position(names: list, new: str) -> int:
    """Index in names before which `new` goes: after the entry of the same folder that sorts just before it,
    else before the first entry of that folder, else after the entry of any folder that sorts just before it."""
    k, d = key(new), folder(new)
    same = [i for i, n in enumerate(names) if folder(n) == d]
    pool = same if same else list(range(len(names)))
    below = [i for i in pool if key(names[i]) < k]
    if below:
        return max(below, key=lambda i: key(names[i])) + 1
    if not pool:
        return len(names)
    return min(pool, key=lambda i: key(names[i]))


# ---------------------------------------------------------------------------------------------------------------
# Visual Studio project and filters files

class Entry:
    def __init__(self, kind, path, start, end):
        self.kind, self.path, self.start, self.end = kind, path, start, end   # end: last line, inclusive


class XmlPlace:
    """A .vcxproj or .vcxproj.filters file, edited line by line."""

    def __init__(self, path: Path, root: Path):
        self.file = TextFile(path)
        self.root = root
        self.name = path.relative_to(root).as_posix()
        self.is_filters = path.name.lower().endswith('.filters')
        self.parse()

    def parse(self):
        self.entries = []
        lines = self.file.lines
        i = 0
        while i < len(lines):
            found = ENTRY_RE.findall(lines[i])
            if len(found) > 1:
                raise Refused(f'{self.name}:{i + 1}: more than one item on a line; edit it by hand')
            if found:
                kind, include, closed = found[0]
                end = i
                if not closed:
                    close = re.compile(r'</' + kind + r'\s*>')
                    while end < len(lines) and not close.search(lines[end]):
                        end += 1
                    if end == len(lines):
                        raise Refused(f'{self.name}:{i + 1}: no </{kind}> for {include}')
                self.entries.append(Entry(kind, include, i, end))
                i = end + 1
            else:
                i += 1
        self.filters = [m.group(1) for l in lines for m in [FILTER_DEF_RE.search(l)] if m]

    def listed(self, kind):
        return [e.path for e in self.entries if e.kind == kind]

    def find(self, kind, path):
        return [e for e in self.entries if e.kind == kind and key(e.path) == key(path)]

    def entry_lines(self, e):
        return self.file.lines[e.start:e.end + 1]

    def filter_of(self, e):
        for line in self.entry_lines(e):
            m = FILTER_RE.search(line)
            if m:
                return m.group(1)
        return None

    def shape(self, e, keep_filter=True):
        """The entry's text with its path taken out (and its filter, unless keep_filter): entries of one layout
        share a shape."""
        text = ''.join(l.rstrip('\r\n') + '\n' for l in self.entry_lines(e))
        text = text.replace('Include="' + e.path + '"', 'Include="\0path"', 1)
        return text if keep_filter else FILTER_RE.sub('<Filter>\0filter</Filter>', text)

    def template(self, kind, path, filt=None):
        """The layout for a new item: the most common one among the items of the same folder (all items of that
        kind when the folder has none), its Solution Explorer filter included. With filt, the most common layout
        that has a filter, given that filter."""
        pool = [e for e in self.entries if e.kind == kind and key(os.path.basename(e.path)) != key(PCH_CPP)
                and key(e.path) != key(path)]
        if not pool:
            raise Refused(f'{self.name}: no {kind} item to copy the layout from')
        if filt is not None:
            shapes = Counter(self.shape(e, False) for e in pool if self.filter_of(e) is not None)
            if shapes:
                return shapes.most_common(1)[0][0].replace('\0filter', filt)
        same = [e for e in pool if folder(e.path) == folder(path)] or pool
        return Counter(self.shape(e) for e in same).most_common(1)[0][0]

    def make_lines(self, kind, path, filt, eol):
        text = self.template(kind, path, filt).replace('\0path', path)
        return [l + eol for l in text.split('\n')[:-1]]

    def remove(self, kind, path):
        """Takes the item out; returns its lines (or None when it was not listed)."""
        hits = self.find(kind, path)
        if not hits:
            return None
        if len(hits) > 1:
            raise Refused(f'{self.name}: {path} is listed {len(hits)} times; fix that by hand first (see check)')
        e = hits[0]
        lines = self.file.lines[e.start:e.end + 1]
        del self.file.lines[e.start:e.end + 1]
        self.parse()
        return lines

    def insert(self, kind, path, lines):
        same = [e for e in self.entries if e.kind == kind]
        if not same:
            raise Refused(f'{self.name}: no {kind} item to place {path} next to')
        pos = insert_position([e.path for e in same], path)
        at = same[pos - 1].end + 1 if pos > 0 else same[0].start
        self.file.lines[at:at] = lines
        self.parse()
        return at

    def filter_note(self, kind, path):
        if not self.is_filters:
            return ''
        f = self.filter_of(self.find(kind, path)[0])
        return f'filter {f}' if f is not None else 'no filter'

    def chosen_filter(self, filt_override):
        return filt_override if self.is_filters and filt_override in self.filters else None

    def add(self, kind, path, filt_override=None):
        if self.find(kind, path):
            return 'already listed'
        same = [e for e in self.entries if e.kind == kind]
        eol = self.file.eol_near(same[0].start if same else 0)
        self.insert(kind, path, self.make_lines(kind, path, self.chosen_filter(filt_override), eol))
        return self.filter_note(kind, path)

    def relocate(self, kind, old, new, filt_override=None):
        """A rename keeps the item's own lines (per-file settings, its filter) with the new path. In a filters
        file, a move to another folder or a --filter that this file defines builds the item anew, as add does."""
        hits = self.find(kind, old)
        if not hits:
            return None
        e = hits[0]
        filt = self.chosen_filter(filt_override)
        lines = self.remove(kind, old)
        if self.is_filters and (filt is not None or folder(old) != folder(new)):
            eol = lines[0][len(lines[0].rstrip('\r\n')):] or self.file.eol
            lines = self.make_lines(kind, new, filt, eol)
        else:
            # Change only the Include value of the item's own tag (the first line).
            lines = [lines[0].replace('Include="' + e.path + '"', 'Include="' + new + '"', 1)] + lines[1:]
        self.insert(kind, new, lines)
        return self.filter_note(kind, new)


# ---------------------------------------------------------------------------------------------------------------
# The clang build scripts' CPP = [...] list

class PyListPlace:
    def __init__(self, path: Path, root: Path):
        self.file = TextFile(path)
        self.root = root
        self.name = path.relative_to(root).as_posix()
        self.parse()

    @staticmethod
    def found_in(path: Path) -> bool:
        try:
            return re.search(r'^CPP\s*=\s*\[', path.read_text(encoding='utf-8', errors='replace'), re.M) is not None
        except OSError:
            return False

    def parse(self):
        lines = self.file.lines
        start = next((i for i, l in enumerate(lines) if re.match(r'CPP\s*=\s*\[\s*$', l)), None)
        if start is None:
            raise Refused(f'{self.name}: no "CPP = [" line (one item per line is the layout this script edits)')
        end = next((i for i in range(start + 1, len(lines)) if re.match(r'\]\s*$', lines[i])), None)
        if end is None:
            raise Refused(f'{self.name}: the CPP list has no closing "]" line')
        self.start, self.end = start, end
        self.items = []          # (line index, path relative to the project folder)
        prefix = PROJECT_DIR.lower() + '\\'
        for i in range(start + 1, end):
            m = PY_ITEM_RE.match(lines[i].rstrip('\r\n'))
            if not m:
                continue
            value = m.group(3).replace('\\\\', '\\').replace('/', '\\')
            if value.lower().startswith(prefix):
                self.items.append((i, value[len(prefix):]))
        self.pch = None
        for l in lines:
            m = re.match(r"""PCH_CPP\s*=\s*(['"])(.*?)\1""", l)
            if m:
                self.pch = m.group(2).replace('\\\\', '\\')
                break

    def listed(self, kind):
        if kind != 'ClCompile':
            return []
        names = [p for _, p in self.items]
        if self.pch and self.pch.lower().startswith(PROJECT_DIR.lower() + '\\'):
            names.append(self.pch[len(PROJECT_DIR) + 1:])
        return names

    def find(self, path):
        return [(i, p) for i, p in self.items if key(p) == key(path)]

    def literal(self, path, like_line):
        m = PY_ITEM_RE.match(like_line.rstrip('\r\n'))
        indent, quote, value, tail = m.groups()
        sep = '\\\\' if '\\\\' in value else ('/' if '/' in value else '\\\\')
        body = PROJECT_DIR + sep + path.replace('\\', sep)
        eol = like_line[len(like_line.rstrip('\r\n')):] or self.file.eol
        return f'{indent}{quote}{body}{quote}{tail}{eol}'

    def remove(self, path):
        hits = self.find(path)
        if not hits:
            return None
        if len(hits) > 1:
            raise Refused(f'{self.name}: {path} is listed {len(hits)} times; fix that by hand first (see check)')
        i = hits[0][0]
        line = self.file.lines.pop(i)
        self.parse()
        return line

    def insert(self, path, like_line=None):
        if not self.items:
            raise Refused(f'{self.name}: the CPP list is empty; nothing to copy the layout from')
        pos = insert_position([p for _, p in self.items], path)
        at = self.items[pos - 1][0] + 1 if pos > 0 else self.items[0][0]
        if like_line is None:
            like_line = self.file.lines[self.items[pos - 1][0] if pos > 0 else self.items[0][0]]
        self.file.lines.insert(at, self.literal(path, like_line))
        self.parse()

    def add(self, path):
        if self.find(path):
            return 'already listed'
        self.insert(path)
        return ''

    def relocate(self, old, new):
        line = self.remove(old)
        if line is None:
            return None
        self.insert(new, like_line=line)
        return ''


# ---------------------------------------------------------------------------------------------------------------
# The 64-bit build's narrowing baseline (rename and move only)

class BaselinePlace:
    def __init__(self, path: Path, root: Path):
        self.file = TextFile(path)
        self.name = path.relative_to(root).as_posix()
        header = next((l for l in self.file.lines if l.startswith('config\t')), None)
        cols = header.rstrip('\r\n').split('\t') if header else []
        self.col = cols.index('file') if 'file' in cols else None

    def relocate(self, old, new):
        if self.col is None:
            return None
        o = (PROJECT_DIR + '/' + old.replace('\\', '/'))
        n = (PROJECT_DIR + '/' + new.replace('\\', '/'))
        count = 0
        for i, line in enumerate(self.file.lines):
            if line.startswith('#') or line.startswith('config\t'):
                continue
            cells = line.split('\t')
            if len(cells) > self.col and cells[self.col].lower() == o.lower():
                cells[self.col] = n
                self.file.lines[i] = '\t'.join(cells)
                count += 1
        return f'{count} rows' if count else None


# ---------------------------------------------------------------------------------------------------------------
# The repository

class Repo:
    def __init__(self, root: Path):
        self.root = root.resolve()
        self.project = self.root / PROJECT_DIR
        if not self.project.is_dir():
            raise Refused(f'{self.root}: no {PROJECT_DIR} folder; give the repository root with --root')
        self.xml = [XmlPlace(p, self.root) for p in sorted(self.project.iterdir())
                    if p.is_file() and (p.name.lower().endswith('.vcxproj') or p.name.lower().endswith('.vcxproj.filters'))]
        self.py = [PyListPlace(p, self.root) for p in sorted(self.root.glob('build_vp_clang*.py'))
                   if PyListPlace.found_in(p)]
        b = self.root / BASELINE
        self.baseline = BaselinePlace(b, self.root) if b.is_file() else None
        if not self.xml and not self.py:
            raise Refused(f'{self.root}: no project file and no clang build script found')

    def places(self):
        return self.xml + self.py

    def files(self):
        return [p.file for p in self.places()] + ([self.baseline.file] if self.baseline else [])

    def exists(self, path):
        return (self.project / path.replace('\\', os.sep)).is_file()

    def listed_anywhere(self, kind, path):
        return any(key(path) in {key(n) for n in p.listed(kind)} for p in self.places())

    def tracked(self, path):
        try:
            cp = subprocess.run(['git', 'ls-files', '--error-unmatch', '--', str(path)], cwd=self.root,
                                capture_output=True, text=True)
            return cp.returncode == 0
        except OSError:
            return False


# ---------------------------------------------------------------------------------------------------------------
# Commands

def targets(repo: Repo, path: str, no_header: bool, create: bool = False):
    """The files one command covers: [(kind, path)]."""
    p = norm(path)
    e = ext(p)
    if e == '':
        p, e = p + '.cpp', '.cpp'
    if e not in KIND_OF_EXT:
        raise Refused(f'{path}: only .cpp and .h files are listed in the build files')
    if key(os.path.basename(p)) == key(PCH_CPP):
        raise Refused(f'{PCH_CPP} is the precompiled header unit, set up by hand in every build file')
    out = [(KIND_OF_EXT[e], p)]
    if e == '.cpp' and not no_header:
        h = header_of(p)
        if create or repo.exists(h) or repo.listed_anywhere('ClInclude', h):
            out.append(('ClInclude', h))
    return out


def cmd_check(repo: Repo, only=None) -> int:
    """Every name listed in some place and missing from another, listed twice, or listed but not on disk."""
    chosen = [p for p in repo.places() if not only or any(o.lower() in p.name.lower() for o in only)]
    if not chosen:
        print('check: no place matches --place')
        return 2
    problems = 0
    print('places: ' + ', '.join(p.name for p in chosen))
    for kind, label in (('ClCompile', '.cpp'), ('ClInclude', '.h')):
        # .cpp: every place; .h: the project and filters files (the clang scripts list no headers).
        places = [p for p in chosen if kind == 'ClCompile' or isinstance(p, XmlPlace)]
        if not places:
            continue
        names = {}
        for p in places:
            for n in p.listed(kind):
                names.setdefault(key(n), n)
        print(f'{label} files: {len(names)} names in {len(places)} places')
        for p in places:
            dup = sorted(k for k, c in Counter(key(n) for n in p.listed(kind)).items() if c > 1)
            if dup:
                print(f'  {p.name} lists twice: ' + ', '.join(names[k] for k in dup))
                problems += len(dup)
        gone = {k for k in names if not repo.exists(names[k])}
        for k in sorted(gone):
            where = [p.name for p in places if k in {key(n) for n in p.listed(kind)}]
            print(f'  not on disk, listed in {len(where)}: {names[k]} ({", ".join(where)})')
            problems += 1
        for p in places:
            have = {key(n) for n in p.listed(kind)}
            lack = sorted(k for k in names if k not in have and k not in gone)
            if lack:
                print(f'  {p.name} lacks {len(lack)}: ' + ', '.join(names[k] for k in lack))
                problems += len(lack)
        if not only:
            on_disk = sorted(str(f.relative_to(repo.project)).replace('/', '\\')
                             for f in repo.project.rglob('*' + label) if f.is_file())
            unlisted = [f for f in on_disk if key(f) not in names]
            if unlisted:
                print('  (information) on disk, listed nowhere: ' + ', '.join(unlisted))
    print('check: OK' if not problems else f'check: {problems} problem(s)')
    return 1 if problems else 0


def report(lines, place, what):
    """One note line per place that changed (what is None: the place did not list the file)."""
    if what is not None:
        lines.append(f'  {place.name}: {what}' if what else f'  {place.name}')


def cmd_add(repo, args):
    tg = targets(repo, args.path, args.no_header, args.create)
    actions, notes = [], []
    if args.create:
        for kind, p in tg:
            if not repo.exists(p):
                actions.append(('create', p, tg))
    for kind, p in tg:
        if not repo.exists(p) and not args.create:
            raise Refused(f'{p} is not on disk (create it first, or pass --create)')
        notes.append(f'{p}:')
        for place in repo.places():
            if isinstance(place, PyListPlace):
                if kind == 'ClCompile':
                    report(notes, place, place.add(p))
            else:
                report(notes, place, place.add(kind, p, args.filter))
    return actions, notes


def cmd_remove(repo, args):
    tg = targets(repo, args.path, args.no_header)
    actions, notes = [], []
    for kind, p in tg:
        notes.append(f'{p}:')
        hit = False
        for place in repo.places():
            if isinstance(place, PyListPlace):
                r = place.remove(p) if kind == 'ClCompile' else None
            else:
                r = place.remove(kind, p)
            if r is not None:
                hit = True
                report(notes, place, '')
        if not hit:
            if (kind, p) == tg[0]:
                raise Refused(f'{p} is not listed anywhere')
            notes.append('  (listed nowhere)')
        if args.delete and repo.exists(p):
            actions.append(('delete', p, None))
    return actions, notes


def cmd_relocate(repo, args, new_of):
    tg = targets(repo, args.path, args.no_header)
    actions, notes = [], []
    for kind, old in tg:
        new = new_of(old)
        if key(new) == key(old) and new == old:
            raise Refused(f'{old}: the new path is the same')
        if repo.listed_anywhere(kind, new) and key(new) != key(old):
            raise Refused(f'{new} is already listed; remove it first')
        notes.append(f'{old} -> {new}:')
        hit = False
        for place in repo.places():
            if isinstance(place, PyListPlace):
                r = place.relocate(old, new) if kind == 'ClCompile' else None
            else:
                r = place.relocate(kind, old, new, args.filter)
            if r is not None:
                hit = True
            report(notes, place, r)
        if repo.baseline:
            report(notes, repo.baseline, repo.baseline.relocate(old, new))
        if not hit:
            if (kind, old) == tg[0]:
                raise Refused(f'{old} is not listed anywhere')
            notes.append('  (listed nowhere)')
        if not args.build_files_only:
            if repo.exists(old):
                if repo.exists(new) and key(new) != key(old):
                    raise Refused(f'{new} is already on disk')
                actions.append(('move', old, new))
            elif repo.exists(new):
                notes.append(f'  (on disk {new} is already in place)')
            else:
                raise Refused(f'{old} is not on disk (pass --build-files-only to change the build files alone)')
    return actions, notes


def mentions(repo, olds):
    """Files the script does not edit that still name an old path or include an old header: printed as hints."""
    hints = []
    names = list(olds)
    for base in (repo.root / '64bit',):
        if not base.is_dir():
            continue
        for f in base.rglob('*.py'):
            try:
                text = f.read_text(encoding='utf-8', errors='replace')
            except OSError:
                continue
            for o in names:
                if os.path.basename(o) in text:
                    hints.append(f'  {f.relative_to(repo.root).as_posix()} names {os.path.basename(o)}')
                    break
    headers = [os.path.basename(o) for o in olds if ext(o) == '.h']
    if headers:
        pat = re.compile(r'#\s*include\s*["<]([^">]*)[">]')
        for f in sorted(repo.project.rglob('*')):
            if not f.is_file() or ext(f.name) not in ('.cpp', '.h', '.inl'):
                continue
            try:
                text = f.read_text(encoding='utf-8', errors='replace')
            except OSError:
                continue
            for m in pat.finditer(text):
                if os.path.basename(m.group(1).replace('\\', '/')).lower() in [h.lower() for h in headers]:
                    hints.append(f'  {f.relative_to(repo.root).as_posix()} includes {m.group(1)}')
                    break
    return hints


def create_text(repo, p, tg):
    if ext(p) == '.h':
        return '#pragma once\r\n'
    lines = ['#include "CvGameCoreDLLPCH.h"']
    h = header_of(p)
    if any(q == h for _, q in tg):
        lines.append(f'#include "{os.path.basename(h)}"')
    return '\r\n'.join(lines) + '\r\n'


def do_actions(repo, actions, dry):
    for what, a, b in actions:
        pa = repo.project / a.replace('\\', os.sep)
        if what == 'create':
            print(f'create {PROJECT_DIR}/{a.replace(chr(92), "/")}')
            if not dry:
                pa.parent.mkdir(parents=True, exist_ok=True)
                pa.write_bytes(create_text(repo, a, b).encode('utf-8'))
        elif what == 'delete':
            print(f'delete {PROJECT_DIR}/{a.replace(chr(92), "/")}')
            if not dry:
                if repo.tracked(pa):
                    subprocess.run(['git', 'rm', '-q', '--', str(pa)], cwd=repo.root, check=True)
                else:
                    pa.unlink()
        elif what == 'move':
            pb = repo.project / b.replace('\\', os.sep)
            print(f'move   {PROJECT_DIR}/{a.replace(chr(92), "/")} -> {PROJECT_DIR}/{b.replace(chr(92), "/")}')
            if not dry:
                pb.parent.mkdir(parents=True, exist_ok=True)
                if repo.tracked(pa):
                    subprocess.run(['git', 'mv', '--', str(pa), str(pb)], cwd=repo.root, check=True)
                else:
                    os.replace(pa, pb)


def write_files(repo, dry):
    changed = [f for f in repo.files() if f.changed()]
    for f in changed:
        if dry:
            sys.stdout.write(f.diff(repo.root))
        else:
            tmp = f.path.with_name(f.path.name + '.tmp-dll-sources')
            tmp.write_bytes(f.data())
            os.replace(tmp, f.path)
    return changed


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0].strip(),
                                 formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog='Details: the text at the top of this script, or DEVELOPMENT.md.')
    ap.add_argument('--root', type=Path, default=Path(__file__).resolve().parent.parent,
                    help='the repository root (default: the folder above scripts/)')
    sub = ap.add_subparsers(dest='cmd', required=True)

    def common(p, header=True):
        p.add_argument('--dry-run', action='store_true', help='print the changes, write nothing')
        if header:
            p.add_argument('--no-header', action='store_true', help='leave the .h of the same name alone')

    p = sub.add_parser('check', help='report files listed in one place and not another')
    p.add_argument('--place', action='append', metavar='TEXT',
                   help='only the places whose path contains TEXT (repeatable): --place VoxPopuli --place build_vp')
    p = sub.add_parser('add', help='list a file in every build file')
    p.add_argument('path')
    p.add_argument('--create', action='store_true', help='also create the file(s) when missing')
    p.add_argument('--filter', help='Solution Explorer folder, in each .filters file that defines it')
    common(p)
    p = sub.add_parser('remove', help='take a file out of every build file')
    p.add_argument('path')
    p.add_argument('--delete', action='store_true', help='also delete the file(s) (git rm when tracked)')
    common(p)
    p = sub.add_parser('rename', help='rename a file in its folder, on disk and in every build file')
    p.add_argument('path')
    p.add_argument('new_name')
    p.add_argument('--filter', help=argparse.SUPPRESS)
    p.add_argument('--build-files-only', action='store_true', help='do not move the file(s) on disk')
    common(p)
    p = sub.add_parser('move', help='move a file to another folder, on disk and in every build file')
    p.add_argument('path')
    p.add_argument('new_folder', help='folder relative to CvGameCoreDLL_Expansion2 ("." for the top)')
    p.add_argument('--filter', help='Solution Explorer folder, in each .filters file that defines it')
    p.add_argument('--build-files-only', action='store_true', help='do not move the file(s) on disk')
    common(p)
    args = ap.parse_args(argv)

    try:
        repo = Repo(args.root)
        if args.cmd == 'check':
            return cmd_check(repo, args.place)
        olds = [] if args.cmd == 'add' else [p for _, p in targets(repo, args.path, args.no_header)]
        if args.cmd == 'add':
            actions, notes = cmd_add(repo, args)
        elif args.cmd == 'remove':
            actions, notes = cmd_remove(repo, args)
        else:
            if args.cmd == 'rename':
                new_name = args.new_name.replace('/', '\\')
                if '\\' in new_name:
                    raise Refused('rename takes a file name; use move to change the folder')
                stem = os.path.splitext(new_name)[0]

                def new_of(old):
                    return (old.rpartition('\\')[0] + '\\' if '\\' in old else '') + stem + os.path.splitext(old)[1]
            else:
                dest = args.new_folder.replace('/', '\\').strip('\\')
                dest = '' if dest in ('', '.') else norm(dest)

                def new_of(old):
                    base = old.rpartition('\\')[2]
                    return dest + '\\' + base if dest else base
            actions, notes = cmd_relocate(repo, args, new_of)
    except Refused as e:
        print(f'dll_source_files: refused: {e}', file=sys.stderr)
        return 2

    print('\n'.join(notes))
    do_actions(repo, actions, args.dry_run)
    changed = write_files(repo, args.dry_run)
    verb = 'would change' if args.dry_run else 'changed'
    print(f'{verb} {len(changed)} file(s)' + (': ' + ', '.join(f.path.relative_to(repo.root).as_posix()
                                                             for f in changed) if changed else ''))
    hints = mentions(repo, olds) if olds else []
    if hints:
        print('not changed, check by hand:')
        print('\n'.join(hints))
    return 0


if __name__ == '__main__':
    sys.exit(main())
