"""Is a path the repository folder or inside it? (tickets 0829, 0830): the one check every builder and test uses to refuse
an --out, --scratch or --run inside the repository. Python standard library only.

    sys.path.insert(0, str(REPO / 'proxy' / 'gen'))
    from repo_path import inside_repo
    if inside_repo(out): <refuse>

Both paths are resolved (`..`, a relative path, a junction or symlink on the way), case folded and separator folded
(os.path.normcase), then compared by a parent test (os.path.commonpath), not a string prefix: the repository folder
itself and anything under it are inside; a sibling whose name starts with the repository folder's name
(`<repo>-out`) and the repository's parent are outside. A path on another drive is outside. Was (to 0830): three sites
used `str(out).lower().startswith(str(REPO).lower() + os.sep)`, which let the repository folder itself through, and
five used `Path(str(out).lower()).is_relative_to(str(REPO).lower())` without resolving the path first.
"""
import os
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


def inside_repo(p, repo=REPO):
    """True when p is the repository folder (repo) or under it."""
    p, r = (os.path.normcase(str(Path(x).resolve())) for x in (p, repo))
    try:
        return os.path.commonpath([p, r]) == r
    except ValueError:   # another drive
        return False
