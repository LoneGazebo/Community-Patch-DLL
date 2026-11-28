"""The release tests in the exported 64bit/ folder (ticket 0857): which descriptor a test copies, and the skip of a test
that reads a file only this repository has.

The maintainers' release descriptors (tools/release/releases/) name their machine folders and are not exported. Many
tests copy Release-5.4.8.json (or Release-5.5.json) as the template of a valid descriptor and change the fields they
test; in an export they copy the example beside this file instead (data/release-<v>-example.json: the same fields,
example paths). A test of the committed descriptors themselves, or of another repository-only file, skips there with
the reason. Inside this repository nothing changes: the real files are read, and a missing one still fails (COMMON
rule 9). "An export" is a tree without tracker/, as in proxy/gen/tests/test_dll_source_setting.py.
Imported by test_take_release.py (and so by every test module that imports it).
"""
from __future__ import annotations

import json
import os
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
RELEASES = HERE.parent / 'releases'
IN_EXPORT = not (REPO / 'tracker').is_dir()
EXAMPLE_FORK_URL = 'https://example.invalid/Community-Patch-DLL.git'

# The take_release stage tests write candidate locks whose `repository =` line is the setting fork_url, which here
# comes from deps/local-settings.ini. An export has only the example of that file, so there (and only when neither the
# file nor the variable gives a value) the tests get an example address that names nothing.
if IN_EXPORT and not (REPO / 'deps' / 'local-settings.ini').is_file() and not os.environ.get('C5_FORK_URL'):
    os.environ['C5_FORK_URL'] = EXAMPLE_FORK_URL


def descriptor_path(tag: str = 'Release-5.4.8') -> Path:
    """The committed descriptor of tag, or in an export without it the example of the same fields."""
    real = RELEASES / f'{tag}.json'
    if IN_EXPORT and not real.is_file():
        return HERE / 'data' / f'{tag.lower()}-example.json'
    return real


def descriptor_raw(tag: str = 'Release-5.4.8') -> dict:
    return json.loads(descriptor_path(tag).read_text(encoding='utf-8'))


def skip_without(path: Path, what: str):
    """Skip (unittest's SkipTest, which pytest reports as a skip) when this is an export and path is absent."""
    p = Path(path)
    if IN_EXPORT and not p.exists():
        try:
            name = p.resolve().relative_to(REPO).as_posix()
        except ValueError:
            name = str(p)
        raise unittest.SkipTest(f'an export: {what} ({name}): not exported')


def skip_without_releases():
    skip_without(RELEASES, "the maintainers' release descriptors")
