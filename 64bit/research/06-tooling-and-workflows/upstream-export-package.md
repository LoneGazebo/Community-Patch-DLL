# The export package for the owner's read (ticket 4707, package E6, 2026-11-25)

Plan: `../07-architecture-decisions/architect-2026-11-17-upstream-export-plan.md` 4.5, 4.9 and 5 (E6); beta 5 plan
`docs/BETA5-PUBLIC-PLAN.md` (D257). One command makes, from one revision of this repository and one DLL branch of the
fork, everything the owner reads before the public source and the upstream pull request go out: a dry run of the
export into a throwaway folder, the file list, the two commits of the fork's `x64` branch made locally, both commit
messages, the pull request text and the public README. **Nothing is pushed or sent**: publication is ticket 0760,
the MC's, on the owner's yes (D27, D95, D150). *Corrected 2026-11-28, ticket 0873 (D306): the command now packages
on the public `x64` tip by default (one export commit, `--from-base` keeps the two commits described below), and it
writes the export tag and two ledger lines in this repository (section 9); was: "Nothing is pushed, tagged, written to
the ledger or sent".*

Marks: `[C]` read in code or a run's output, `[L]` seen in a run, `[I]` inferred.

## 1. The command

```
export C5_EXPORT_AUTHOR="<name> <<id>+<login>@users.noreply.github.com>"   # never committed: the owner's identity
python -I -X utf8 tools/export/package.py --rev <REV> --dll-branch <DLL branch> --out C:/c5-64bit-work/<t>/package \
       [--fork-clone <own clone>] [--fetch] [--allow-findings] [--base Release-5.5] [--date <ISO>]
```

- `--rev`: the revision of this repository (the cut commit on Friday, C5).
- `--dll-branch`: the fork branch whose commits since `--base` become commit 1 (0762's branch). Looked up in the clone
  as given, then as `origin/<name>`; `--fetch` fetches it from the clone's `origin` first.
- `--out`: a new or empty folder outside this repository and outside the clones folder (setting `clones_dir`).
- `--fork-clone`: a local clone of your own. Without it the command clones the fork setting's clone
  (`tools/x64-dll/dll_source.py`, `deps/dll-source.ini` `fork`) into `OUT/fork` with `git clone --local --no-checkout`
  (hardlinked objects, seconds), sets `origin` to the `fork_url` setting and disables every push address
  (`no-push://disabled-by-package.py`). A `--fork-clone` that is, or lies inside, either long-lived clone (the `src`
  and `fork` settings) or lies under the clones folder is refused.
- The author and committer of both commits: `--author`, else the environment variable `C5_EXPORT_AUTHOR`; it must be
  a GitHub no-reply address (plan 4.4 point 6). It is never written in the repository (privacy rule of the brief;
  `tools/release/settings.py` refuses unknown keys in `deps/local-settings.ini`, so it is not a settings key either).
- `--date`: author and committer date of both commits; with the same inputs and date the two hashes repeat (tested).
- `--allow-findings`: package although the export check finds private content; `summary.txt` then starts with
  NOT AN EXPORT and `stage/64bit/NOT-AN-EXPORT.txt` is written (export.py's marker; not in the manifest, not in
  commit 2).
- `--keep-dll-commits [--credit-author <no-reply e-mail> ...]` (ticket 0852, 2026-11-27): the DLL branch's commits
  are kept one by one instead of being squashed into commit 1 (section 8.4). With `--date` the hashes repeat too.

Exit codes: 0 done, 1 refused by a check (the export check's findings, the public-text check), 2 usage, target or git
error. Refusals before the export leave `--out` uncreated; no refusal leaves a branch in the clone.

## 2. What it does, in order [C: code and tests, section 5]

1. Arguments: `--out`, the author, `--date`, the fork clone (section 1).
2. The texts `tools/export/drafts/commit-1.txt`, `commit-2.txt`, `pr.md` (and `owner-read.md`) as committed at `--rev`
   (or `--drafts DIR`). The three public ones go through the **public-text check** before anything is written, and
   again after their `{{placeholders}}` are filled (`files`, `files_product`, `files_notes`, `base`; an unknown one
   is exit 2): numbers of four or more digits (ids, dates; write a count as `1,551`; the one allowed context is
   `_MSC_VER >= 1900`), `D<number>`, `lead-`/`impl-`/`oneoff-`/`dispatcher-`/`team-`, `MC`, the words ticket,
   tracker, epic, architect, coordinator, jira, lightbearer, the project's own names (`c5-64bit`, `c5h-`,
   `civ5-headless`), cherry-pick lines, and the export check's own rules with the private terms **and** the
   environment's user and machine names (user paths, e-mail addresses except the attribution address, personal names).
   `owner-read.md` is for the owner only and may carry ids.
3. `tools/export/export.py --dry-run` of `--rev` into `OUT/stage` (the upstream layout: files under
   `OUT/stage/64bit/`), with the private terms and the environment's user and machine names. export.py's refusal
   (exit 1) is this command's exit 1 unless `--allow-findings`. *Corrected 2026-11-26, ticket 0773: an
   environment-term finding now refuses like any other (export.py accepts `--no-env-terms` only with `--dry-run
   --allow-findings`, and marks such a copy NOT AN EXPORT); was: "`export.py --dry-run --no-env-terms` ... with the
   private terms".*
4. `OUT/files.tsv`: export.py's manifest byte for byte (`path, size, sha256` per file, then `manifest-sha256`).
   `OUT/files-by-group.txt`: per group (product, notes) the count and bytes, per top folder, then the paths.
   `OUT/export-log.txt`: export.py's stderr with the check's masked output. `OUT/findings.txt`: the full masked list
   of the export check's findings (`path:line: rule: match`, private terms and, since 0773, the environment's names), which `summary.txt`
   repeats by file, so the owner sees what the revision must still clear (lead-0763, #15432). `OUT/check-env-terms.txt`: `check.py
   --summary` **with** the environment's names; its finding count goes into `summary.txt`, and since ticket 0773
   (2026-11-26) a finding there refuses (exit 1) unless `--allow-findings` (a second guard behind step 3). Was: "does
   not refuse (the owner's first name in the notes is a pending question, thread 0763 #15343, ticket 0773)".
5. In the fork clone: `--base` (default `Release-5.5`, also tried as `refs/tags/` and `upstream/`) must be an ancestor
   of the DLL branch, which must have at least one commit over it; branch `x64-export-<rev7>` must not exist.
   - **Commit 1** = `git commit-tree <DLL branch>^{tree} -p <base>`: the DLL branch's commits since the base, their
     content unchanged, as one commit (0762's branch has three, 2026-11-25; if 0762 squashes them the tree is the
     same). Its own messages go to `OUT/dll-branch-log.txt`, not into the commit; the message is `commit-1.txt`.
     When the branch has one commit, `summary.txt` (line `message`) says whether `commit-1.txt` equals that commit's
     own message, so a later change of 0762's text is seen. `commit-1.txt` is, since 2026-11-25 17:20, the message of
     0762's `export-e5-dll-one` 1cea15013 verbatim (it already names the `64bit/` folder as the companion commit);
     the first draft, made from `export-e5-dll`'s three messages, is replaced (commit 7851b7e80 has it).
   - **Commit 2** = commit 1 with its top-level `64bit` entry replaced (or added) by a tree built in a temporary index
     (`OUT/package.index`, removed afterwards): every file of the manifest hashed from `OUT/stage/64bit/` with
     `git hash-object -w --no-filters` (no line-end or attribute conversion; the clone's `core.autocrlf` does not
     matter, tested with it on), each blob id compared with `--rev`'s blob id for the same path (any difference is
     exit 2), the file mode taken from `--rev` (100644 or 100755; a symbolic link is refused). Message `commit-2.txt`.
   - Author and committer: the no-reply identity; dates `--date` or now. Then `git branch x64-export-<rev7> <commit 2>`.
   - Checks, each printed in `summary.txt`: both commits' author and committer e-mail are the no-reply address (0762's
     commit carries the owner's personal e-mail as author, so commit 1 is made anew, never cherry-picked with its
     headers; lead-0763 #15511, added 17:45); commit 1's tree equals the DLL branch's tree; its parent is the base;
     commit 2 changes only `64bit/`; commit 2's `64bit/` holds exactly the manifest's file count.
6. `OUT/commit-1.txt`, `commit-2.txt`, `pr.md` (filled), `owner-read.md`, `summary.txt`; stdout `commit-1 <sha>`,
   `commit-2 <sha>`, `branch <name>`.

Why the commits are made by the package and not later: the installer built from C5 names the export commit in its GPL
notice (D261), so the two commits are made right after the cut and never rebased before 0760 pushes them (lead-0763,
the ticket's scope).

## 3. Runs

### 3.1 Smoke on the branch's own first commit (2026-11-25 16:59 EST, workstation) [L]

`--rev 7851b7e80` (main baa98d298 + this ticket's first commit), `--dll-branch export-e5-dll` (fork 58a8ce863, three
commits on Release-5.5 b0bce8c2f), own clone `C:/c5-64bit-work/4707/fork`, `--allow-findings`, a test author:
exit 0 in **87 s** (export.py about 10 s, the two checks with and without environment names about 8-10 s each, the
hashing of 1,551 files and the commits the rest). 1,551 files (product 1,340, notes 211), 40,786,503 bytes. Export
check without environment names: FAIL, 5 findings in 4 files (the known ones of `upstream-export.md` 14: the handle in
four origin comments, tickets 0769 and 0767), so NOT AN EXPORT. With the environment's names: 861 findings in 173
files (the owner's first name, mostly in the notes). All four commit checks OK.

### 3.2 First rehearsal: main bd4139f46 + this ticket, with `export-e5-dll-one` (2026-11-25 17:14 EST, workstation) [L]

`sh`-wrapped through `quietlock.py run`: `--rev 4bdf52d67` (main bd4139f46 merged into this branch; the drafts and the
new README are this branch's, so the rehearsal shows what main will hold after the merge), `--dll-branch
export-e5-dll-one --fetch`, no `--fork-clone` (the default clone of the fork setting into `OUT/fork`: origin set to
the `fork_url` setting, push disabled), `--allow-findings`, the owner's no-reply identity from the environment: exit 0
in **74 s** (76 s with the wrapper). 1,552 files (product 1,340, notes 212), 40,822,116 bytes, manifest sha256
`b769f51e...ce07f`. Export check without environment names: FAIL, **4 findings in 3 files** (the handle in the origin
comments `proxy/src/proxy_shell.cpp` lines 6 and 1176, `shell/composite/shell_composite.cpp` and `.ini` line 1: ticket
0769), so NOT AN EXPORT; `installer-notes.md`'s finding is gone since 0767's merge. With the environment's names: 860
findings in 173 files (the first name; ticket 0773). commit 1 `73d6f8b5c` (tree `67659eab4ebd` = 0762's commit's
tree, parent b0bce8c2f Release-5.5), commit 2 `015b43756`, branch `x64-export-4bdf52d`; 4/4 commit checks OK. The
default clone and the fetch are not timed apart (the whole run was shorter than the smoke's 87 s); `du` counts 4.7 GB
for `OUT/fork` because the objects are hardlinks of the fork setting's clone [I: not measured on disk].
This run had the three-message `commit-1.txt` (section 2 step 5); section 3.3 is the run handed to the owner.

### 3.3 The rehearsal for the owner's read (2026-11-25 17:31 EST, workstation) [L]

As 3.2 on `--rev 016c8abfe` (the same main plus `commit-1.txt` = 0762's message): exit 0 in **70 s** (71 s with the
wrapper). 1,552 files, 40,824,170 bytes, manifest sha256 `40c8e710...b1b2ea`; the same 4 findings in 3 files and 860
environment-name findings; commit 1 **`f487c967a`** (tree `67659eab4ebd`, parent b0bce8c2f), commit 2 **`97a0ee026`**,
branch `x64-export-016c8ab` in `C:/c5-64bit-work/4707/rehearsal-2/fork` (local, push disabled; not pushed); `message`
line: commit-1.txt is the DLL commit's own message; 4/4 commit checks OK. Copied without `fork/` (43 MB, 1,564 files)
to `%USERPROFILE%/Desktop/c5-64bit-patch-deliverables/beta5-package-rehearsal/`, posted on thread 4707 (#15528);
replaced there by 3.4's run.

This run's `pr.md` still had its two bracketed testing paragraphs; section 3.4's run replaced it in the deliverables
folder. The package is NOT AN EXPORT until 0769 clears the four origin comments. The hashes change with every run
(the date is part of the commit), so Friday's run on C5 is the one whose hashes go into the installer.

### 3.4 The run now in the deliverables folder (2026-11-25 17:48 EST, workstation) [L]

As 3.3 on `--rev 756cc2726` (adds `pr.md` filled from 0762's proofs, the e-mail header checks, owner-read points 5 and
7 after lead-0763's read, #15531): exit 0 in **51 s** (53 s with the wrapper). 1,552 files, 40,825,768 bytes, manifest
sha256 `892b5643...845318`; the same 4 findings in 3 files and 860 environment-name findings; commit 1 **`0840cb50d`**
(tree `67659eab4ebd`, parent b0bce8c2f), commit 2 **`c029a7a02`**, branch `x64-export-756cc27` in
`C:/c5-64bit-work/4707/rehearsal-3/fork`; 6/6 commit checks OK (both e-mail checks included). It replaced 3.3's copy in
`%USERPROFILE%/Desktop/c5-64bit-patch-deliverables/beta5-package-rehearsal/` (43 MB, 1,564 files). Evidence:
`tools/export/evidence/4707/acceptance.txt`. The four run times (87, 74, 70, 51 s) vary with the machine's load
[I: other teams' builds ran meanwhile; not a timing measurement].

## 4. Friday: the same command on C5 (0759's step)

```
export C5_EXPORT_AUTHOR="<the owner's name> <<id>+<login>@users.noreply.github.com>"
python -I -X utf8 tools/export/package.py --rev <C5> --dll-branch export-e5-dll-one --fetch \
       --out C:/c5-64bit-work/0759/package
```

`export-e5-dll-one` is 0762's one-commit branch on Release-5.5 (lead-0763, #15468, 2026-11-25; its sha is posted on
thread 0762); if 0762 hands back another name, that one. Run time on the workstation: section 3.

Then copy `C:/c5-64bit-work/0759/package` without its `fork/` folder to the deliverables folder for the owner, and
put the two hashes printed on stdout into the installer's GPL notice (D261): `tools/installer/build_installer.py
--source-commit <commit-2> --source-dll-commit <commit-1>` (0767's options, `tools/installer/README.md`; commit 2 is
the `x64` tip that holds both the `64bit/` folder and, through its parent, the DLL changes) [I: the mapping of the two
options to the two commits is read from that README, not run]. The branch
`x64-export-<C5 rev7>` stays in `C:/c5-64bit-work/0759/package/fork` until 0760 pushes it; it must not be remade
(a remake with another date gives other hashes). If the export check still finds content at C5, the command refuses
(exit 1); `--allow-findings` makes a package marked NOT AN EXPORT, which is not the one to publish.

## 5. Tests [C]

`PYTEST_DISABLE_PLUGIN_AUTOLOAD=1 python -I -X utf8 -m unittest discover -s tools/export/tests -p "test_package.py"`
(through `perf/quietlock/quietlock.py run`; it builds temporary git repositories, no network). Covered: the package
made (manifest = the exported paths, product before notes, commit 1's parent and tree, commit 2 only under `64bit/`,
the base's stale `64bit/` file gone, every blob equal to the source's including a CRLF file and a binary file with
the clone's `core.autocrlf` on, identity, messages, filled texts, the environment-name finding counted, nothing
pushed; *since 0873 the export tag and both ledger lines, was "no tag, no ledger"*); the same hashes on two runs with `--date`; the default clone (made from the fork setting,
push refused, the long-lived stand-in's refs unchanged); `--fetch`. Refusals with their exit code and what is left:
`--out` not empty, inside the repository, under the clones folder; no author, a non-no-reply author; the long-lived
clones and a folder inside one; a clone under the clones folder; not a repository; a missing DLL branch, one off the
base, a missing base; the branch already there; export check findings (exit 1, no branch; with `--allow-findings`
NOT AN EXPORT and the marker not in commit 2); drafts with ids, internal names, a private term (masked in the
output); an unknown placeholder; a bad `--date`; a missing draft. The rule table of the public-text check; this
repository's drafts pass it; the README links only exported files, names no private file and carries the D260
licence line and upstream's issue address.

## 6. Not verified

- No package has been pushed or read by upstream (by design).
- The Friday run on C5 and 0762's final branch (section 4) has not run.
- The exported folder does not build on its own yet (ticket 4706, thread 0763 #15357): `exebuild/`, `tools/exebuild/`,
  `deps/dll.lock`, `proxy/model/` and the purity tools are not on the allow-list; listed in `owner-read.md` point 6.
- The PR text's x86 and testing sections are filled (2026-11-25 17:45, lead-0763 #15531) from 0762's proofs on
  Release-5.5 (`../03-dll-engine-boundary/upstream-export-e4-dll-commit.md` section 10 on branch impl-0762); its one
  bracketed line waits for C5's release take (the x64 release/LTO build, the release journeys).
- *Corrected 2026-11-27: the pull request text was rewritten (section 7); it has no bracketed line any more.*

## 7. The pull request text of 2026-11-27: where each statement comes from

The owner asked for a text of about 1,000 words for engineers and for the upstream lead maintainer: the whole project
and what it means for the DLL repository. `tools/export/drafts/pr.md` was rewritten (2026-11-27 22:25 EST, and again at 22:40 for the DLL fixes: three parts
instead of two commits, and a closing section on each fix, about 1,950 words in all); it passes
the public-text check of section 2 with the private terms and the environment's names (0 findings, also with the
placeholders filled), and the five tests of `test_package.py` that read the drafts and the README pass. Nothing was
sent. Marks: `[C]` read in the file or the command's output on 2026-11-27, `[S]` from a survey not re-read.

| Statement in the text | Source |
|---|---|
| Commit 1: 40 files, 2,884 added, 81 removed; six new files hold 2,320 of the added lines; 34 existing files gain 564 | `[C]` `git diff --numstat` of the DLL export commit on Release-5.5, and the same counts read from the pushed commit on the public fork |
| EXE memory in a 300-turn game: 1,339 to 1,539 MB patched, 1,784 to 1,990 MB for the 32-bit game | `[C]` `../04-memory-investigation/increment-2-acceptance.md`, the memory table (2026-11-16; the 32-bit arm ran the 32-bit DLL with the project's fixes, on the earlier base) |
| The stress game: the 32-bit game fails to load from turn 1,100, the server played to turn 2,000 | `[C]` `../08-performance/marathon-stress-t2000.md`, the result paragraph |
| 5.9 s against 7.0 s per turn, x64 DLL against x86 DLL, no client, huge late game | `[C]` the performance team's table of 2026-11-12 (quiet machine, AI logging off, 5.915 against 7.016 s); the earlier base |
| "A like-for-like series of the full client against the unpatched game is still to be run" | `[C]` `../08-performance/turn-time-study.md`: its interleaved series compare the patch with and without its own AI-turn options, not the patch with the unpatched client; the one direct comparison (`turn-time-baselines.md` 12.3, 2026-11-27, three loads per arm) says of itself that it is no performance claim. The README's "35-55%" has no source in the notes `[S]` and is not repeated in the text |
| The build workflow's path filters do not name `64bit/` | `[C]` upstream's build workflow at Release-5.5: its filters name the DLL's source folders and top-level `*.cpp` and `*.h` |
| The x86 proofs (two games, 32,987 and 350,979 rows, saves identical apart from the version string) | `[C]` `../03-dll-engine-boundary/upstream-export-e4-dll-commit.md` section 10 |
| The folder builds its release set from the pull request's DLL with one command | `[C]` `upstream-export-clean-build.md` section 11 (`cleanbuild: OK`, 609 s) |
| The 30-turn game through the proxy and the server | `[C]` the same note as the x86 proofs, section 10 |
| Release builds pass unit suites, scene comparisons, a save test and two journeys by mouse and keyboard | `[S]` `docs/RELEASE-TIERS.md`, the intermediate tier |
| Limits: Windows 10 or 11, the DirectX 11 EXE from Steam, Vox Populi 5.5, multiplayer and hot seat not tried, NVIDIA only | `[C]` the install guide's section 1 and the beta testers' guide's known issues `[S]` for the graphics card line |
| Linux under Proton does not start as shipped | `[C]` `../07-architecture-decisions/architect-2026-11-26-linux-tester-findings-0.1b4.md` |
| 18 DLL fixes and, on the owner's "Include with credit", the four commits of three open pull requests of others as the first part | `[C]` `../07-architecture-decisions/architect-2026-11-27-upstream-pr-dll-fixes.md` (the owner's change of plan the same evening: the fixes go into this pull request). *Was: "25 further DLL commits ... each belongs in its own pull request"; the count was 24, one of the 25 being the 32-bit line's copy of hidden embarks.* |
| The x86 and the x64 build of the beta builds' DLL source play a Tiny game of 100 turns identically, 32,901 rows | `[C]` `../03-dll-engine-boundary/vp55-dll-branches.md` section 6 |

Statements that are commitments or disclosures, for the owner to confirm before the text is sent:

1. "The patch's contributors repair it, and it never holds up an x86 release": a promise about who keeps the x64 build
   working after the merge. No written duty list for upstream exists `[S]`.
2. "Most of the code and notes were written by AI coding agents under the author's direction": the README says the
   same; the pull request text now says it to the maintainers directly.
3. The three open pull requests of other contributors that the beta builds carry: included under their authors'
   names and named by title, with the offer to drop them (decided by the owner, 2026-11-27: "Include with credit"). *Was: the 25 DLL commits named as not included.*
4. "The fifth [beta] is built from this source": true only if the branch is pushed again from the beta's cut commit
   before the pull request is opened.
5. The licence paragraph says that the folder names EXE locations of the older build and carries short byte patterns
   (the open point 3 of `owner-read.md`).

Not verified: the counts `{{files}}` are filled by `package.py` at the run; the text was not read by anyone but its
writer; the intermediate tier's content is from the survey.

## 8. The DLL fixes in the pull request: the local branch, the package mode and the proofs (ticket 0852, 2026-11-27)

Decision D292 (the owner, 2026-11-27 about 22:27: the general DLL fixes go into the first pull request; 22:41 "Include
with credit" for the three open upstream pull requests), amended by the MC on 2026-11-27 23:0x (MC-B #20201, #20208:
the source-comment scrub of 8.2). Plan: `../07-architecture-decisions/architect-2026-11-27-upstream-pr-dll-fixes.md`
section 5. Workstation, account B, 22:51-23:4x EST. Nothing was pushed, sent or posted upstream. Marks: `[C]` git or
code read, `[L]` a build or run here.

### 8.1 Upstream on the day `[C, gh api, 2026-11-27 22:5x]`

- `master` = Release-5.5 `b0bce8c2f` (compare: "identical", 0 ahead; committed 2026-11-24 07:19 UTC). No pull request
  was merged after the tag (the last merges, 06:38-06:46 UTC on 2026-11-24, are in Release-5.5).
- The three open pull requests: "Fix crashes on owned plots that have no owning city" (two commits, open, not
  mergeable), "Defer Lua hooks raised while a city is captured or destroyed" (open, not mergeable), "Share one
  read-only zero block among the empty 2D database tables" (open, mergeable). None merged, so nothing was dropped.
  Their upstream commits carry exactly the author names, no-reply addresses and author dates of the fork's four
  commits, and their messages equal the fork's less the `(cherry picked from ...)` lines (checked by
  `make_branch.py --credit-check-dir` against the upstream messages read with `gh api`).
- The open pull requests updated on 2026-11-27 duplicate none of our 18 fixes `[I: titles only]`.

### 8.2 Internal ids in four fix commits' SOURCE COMMENTS (found 2026-11-27 22:57) `[C]`

The Architect's note checked the messages; the added source lines carry ids too (a scan of every commit's added lines
with the public-text check, `C:/c5-64bit-work/0852/scripts/scan_added.py`, not kept): 241e148fa
`FStlContainerSerialization.h` "(D18)"; 5b2131eff `CvTreasury.cpp` a bug id twice and a one-off id; be9fa53c4
`CvGame.cpp` the bug id twice with the one-off id, `CvGame.h` the bug id; 60dd9bc62 `SqliteLogger.cpp` a one-off id
with a date and "the x64 server's remote-mode write recording". The 64-bit layer (0762's scrub) and the four credited
commits have none (the layer's only hits are code constants such as `1024`). These lines are in x64-vp55's tree
a27f71893e5b, the beta builds' source. On the MC's word the ids were removed **inside the commit that adds each line,
every line count kept** (`SCRUB` in `tools/export/evidence/0852/make_branch.py`: 9 text replacements, 5 files, 9 lines
changed); the 64-bit commit then applies unchanged on top. So the final tree is **1e874a36c9ba**, which differs from
a27f71893e5b in comment text only.

Proof that both trees compile to the same code `[L, 2026-11-27 23:19-23:20]`: the preprocessed text (`/EP /P`, no line
markers, `__LINE__` expanded) of CvGame.cpp, CvTreasury.cpp, SqliteLogger.cpp and CvGameCoreDLL.cpp (the PCH brings
CvGame.h and FStlContainerSerialization.h into each; checked by grep in the `.i`) at the exact branch and at the
scrubbed branch, in one folder (same `__FILE__`): x86 with build_vp_clang.py's release flags under the VS 2008 vars
(`tools/x64-dll/evidence/4719/scripts/pp32.py`): **4 of 4 IDENTICAL**; x64 with `tools/x64-dll/build.py`'s release
`cl_args` (marker defines and `VP_OUT_OF_PROCESS` on: the `.i` holds `DllGetOutOfProcessInterfaceVersion`) under its
vcvars64 environment (`tools/export/evidence/0852/pp64.py`): **4 of 4 IDENTICAL** (outputs in
`F:/c5-64bit-work/0852/evidence/ (outside git)`). Hence the beta builds' x64 = x86 identity game
(`../03-dll-engine-boundary/vp55-dll-branches.md` section 6, 32,901 rows) holds for this tree as well, and the pull
request text says so in those words (8.6).

### 8.3 The local DLL branch `[L]`

Fork copy `C:/c5-64bit-work/0852/fork` (D293's form: `git clone --shared --no-checkout` of the local fork clone, then
`checkout`; never pushed). Made by plumbing only, `tools/export/evidence/0852/make_branch.py` (series in `series.tsv`;
messages in `tools/export/drafts/dll-fixes/`): each row is `git merge-tree --write-tree --merge-base=<pick>^` onto the
previous row (a cherry-pick without a working tree; any conflict stops it), then `commit-tree` with the row's message.
Own rows: author and committer the owner's no-reply identity (`C5_EXPORT_AUTHOR`, never committed), the pick's author
date. Credited rows: the pick's author name, e-mail and date exactly, the no-reply committer. Committer date fixed
(2026-11-28T00:00:00-05:00), so a re-run gives the same hashes. Both folds and every pick applied without conflict.

| Branch (fork copy) | Tip | Tree | What |
|---|---|---|---|
| `pr-dll` | **b1c8f6d0be** | **1e874a36c9ba** | 22 fix commits + the 64-bit commit, comments scrubbed (the one to use) |
| `pr-dll-fixes` | 609d3bca91 | e2c800ba3a55 | the 22 fix commits alone (x86 arm A of 8.5) |
| `pr-dll-exact` | 71c774e972 | a27f71893e5b | the same series without the scrub: x64-vp55's tree exactly |
| `pr-dll-exact-fixes` | 6413988c37 | 14ac6cde1232 | = i0-vp55 d4ede3663's tree (i0-vp55's 25th commit, the 32-bit copy of hidden embarks, is left out: the 64-bit commit has it) |
| `x64-export-513b606` | 764ededd06 | | 8.4's package: `pr-dll`'s 23 commits + the `64bit/` folder |

The 64-bit commit of both branches has the **same stable patch id as export-e5-dll-one 1cea15013** (9188db5a...,
`layer_patchid.sh`): the reviewed one-commit form, applied on the fixes instead of on Release-5.5. Row 2's fold moves
233b30f41 past four commits; from row 6 on, the exact branch's trees equal i0-vp55's.

Messages: the 18 own commits rewritten for upstream (D95): ids, tracker lines and `cherry picked` lines removed; the
folds' two corrections as a paragraph of the commit they correct; 60dd9bc62's reason said without the project's words
(a host serving the DLL's database imports); subjects without their bug or tracker ids; the `Co-Authored-By`
attribution kept. The four credited messages are their authors' text exactly, less the cherry-pick lines (they keep
`#13442` and three other upstream issue references). commit-1.txt's hash-order paragraph rewritten: the three hash
containers are written in key order by an earlier commit of this pull request (acceptance (5)). Every message passes
the public-text check (0 hits; a credited one with `#<number>` allowed, 8.4).

### 8.4 `package.py --keep-dll-commits` `[C, L]`

The DLL branch's commits since the base (linear: a merge is exit 2) are made again on the base, each with its own tree
and author date and the no-reply committer; the author is the no-reply identity unless its e-mail is named by
`--credit-author` (a GitHub no-reply address only, else exit 2; a name no commit carries: exit 2), in which case name,
e-mail and date stay. A commit by another GitHub no-reply account that is not named is refused (exit 1), so that
nobody's commit is re-authored by mistake. Every message goes through the public-text check (exit 1 on a hit); in a
credited message the author's own `#<number>` references to upstream stay (`UPSTREAM_REF`); in our messages a number
of four or more digits is still refused. The last commit's message is commit-1.txt (summary line `message` says
whether it equals the branch commit's own). Commit 1 is that last commit; commit 2 as before. New checks in
`summary.txt`: commit 1 is the last of N commits on the base; the N trees equal the branch's; committer no-reply on
all, author no-reply on the own and their own on the credited; each message as checked. No refusal leaves a branch
(the branch is now made after the checks, in both modes). Tests: 7 new in `test_package.py` (`TestKeepDllCommits`),
30 in all, OK in 129 s `[L, 2026-11-27]`; `test_safety_static.py` 55 passed.

The run on this repository (`tools/export/evidence/0852/run_package.sh`, `--rev` 513b606ba, `--dll-branch pr-dll`,
the two credited e-mails, `--date` as above) `[L, 2026-11-27 23:26, 44 s]`: exit 0; **commit 1 = b1c8f6d0be, the hand
branch's own tip, every one of the 23 new hashes equal to `pr-dll`'s** (same trees, authors, dates, messages,
committer date); commit 2 **764ededd06**, branch `x64-export-513b606`; 1,715 files (product 1,495, notes 220),
60,983,928 bytes, manifest sha256 0ce7a44b...; export check PASS with the private terms and with the environment's
names (0 findings); all 10 commit checks OK. A rehearsal on this branch's revision, not the cut.

### 8.5 The proofs on the new tree `[L, 2026-11-27, workstation, each through the quiet lock]`

| Proof | Result |
|---|---|
| x86 release build (build_vp_clang.py, /LTCG, one link place held for the build, `x86build.py`) of `pr-dll-fixes` 609d3bca91 | 23:09-23:13, 272 s, DLL 54180c4d..., 13,474,816 B |
| the same of `pr-dll` b1c8f6d0be | 23:14-23:18, 275 s, DLL c8e0969e..., 13,474,816 B |
| x64 debug compile + census link of `pr-dll` (`build.py --unlocked --config debug --census`) | 0 errors, 327 unresolved closed-library symbols (as 0762 and 4705), compile 22 s, DLL 575536b8... 22,759,424 B |
| x86 A/B games, A = fixes, B = fixes + 64-bit commit (`x86ab.py`, 0762's s12 copy: c5h headless, `--no-mods`, Release-5.5 test database and 5.5 localization of `tools/release/releases/Release-5.5.json`) | **PASS**: Tiny 0-100 statscmp IDENTICAL, 16 tables, **32,901** rows; Standard 0-200 IDENTICAL, 16 tables, **364,463** rows; writer 8/8 resaves identical under the one exception, the version string `Release-5.5-22-g609d3bca91 Clean` against `Release-5.5-23-gb1c8f6d0be Clean`; 23:20-23:24 |
| x64 = x86 identity (32,901 rows, beta builds' tree a27f71893e5b) | stands for this tree by 8.2's preprocessed equality; not re-run |
| x64 release / LTO build of the new tree | not made (the MC: none); the pin's release DLL is of a27f71893e5b |

Row counts against 0762's (`../03-dll-engine-boundary/upstream-export-e4-dll-commit.md` 10.4: 32,987 and 350,979 on
Release-5.5 alone with 5.4.8's localization): the fixes and 5.5's localization change the games; within each pair the
arms agree. The Tiny count equals the identity game's 32,901 (the same database and localization) `[I]`. Wall times
beside other work (not timings): Tiny 22 s per arm, Standard 168-170 s per arm.

### 8.6 The texts

`tools/export/drafts/pr.md`: the testing line of the 64-bit commit now names this test (the fixes with and without
the 64-bit commit, 32,901 and 364,463 rows) and keeps the earlier one on Release-5.5 alone as "passed too"; the
"x86 against x64" line names the beta builds' source and says that this branch differs from it only in comment text
of five files, which compiles to the same code (8.2). The three open pull requests stay named by title (the check
refuses numbers in our texts; the Architect's recommended `#<number>` form for them is NOT done: it needs the MC's and
the owner's word, and the check would have to allow it in pr.md).

### 8.7 How to redo it

```
git clone --shared --no-checkout <local fork clone> C:/c5-64bit-work/<t>/fork
C5_EXPORT_AUTHOR="<name> <<id>+<login>@users.noreply.github.com>" python -I -X utf8 tools/export/evidence/0852/make_branch.py \
    --fork C:/c5-64bit-work/<t>/fork --variant scrub --branch pr-dll --fixes-branch pr-dll-fixes [--credit-check-dir <dir>]
bash tools/export/evidence/0852/layer_patchid.sh C:/c5-64bit-work/<t>/fork pr-dll
C5_EXPORT_AUTHOR_FILE=<file with that line> bash tools/export/evidence/0852/run_package.sh C:/c5-64bit-work/<t>/fork <out>
```
`--variant exact` gives the unscrubbed tree; `--credit-check-dir` holds `up-<fork pick>.txt`, each upstream commit's
message from `gh api repos/LoneGazebo/Community-Patch-DLL/commits/<sha> --jq .commit.message`. Seconds each; the
package 44 s. Builds and games: `x86build.py`, `pp64.py`, `x86ab.py` in the same folder (their docstrings). Trap: in a
worktree-isolated agent a command line that contains a no-reply address is refused by the guard (the word "github"
in it); `run_package.sh` reads the identity from `C5_EXPORT_AUTHOR_FILE` for that reason.

### 8.8 Not verified

- Nobody but its writer has read the 18 rewritten messages, the scrubbed comments or the PR text; the owner's yes to
  the exact text comes before anything is sent (D27, D95, D278).
- No x64 release (LTO) build and no game of the scrubbed tree itself; no x64 = x86 game on it (8.2 argues it).
- The 42a014d49 message (its author's) still names `CvBuilderTaskingAI::GetPathValues and
  WillNeverBuildVillageOnPlot`, whose part was taken as upstream's on Release-5.5, so the commit no longer changes
  that file; kept, as the owner's rule is the authors' text less the cherry-pick lines (the PR text explains it).
- Whether `deps/dll.lock` moves to the new branch (the Architect's step 7) is not decided; the beta builds still pin
  x64-vp55 a2627c8ac, whose comments keep the ids.

## 9. The public tip as parent, the export tag, the ledger and the sync check (ticket 0873, D306, 2026-11-28)

Step 1 of `../07-architecture-decisions/architect-2026-11-28-public-branch-source-of-truth.md` (section 5, item 5),
adopted by the owner as D306: an outside pull request is merged on GitHub at the release that carries it, our export
commit goes on top, and a check guards every push to `x64`. Why the old layout could not do this `[C, L]`: the two
commits were built from `Release-5.5`, so a later package was not a descendant of the public tip; made into one tree
commit on the tip by hand, h1's package would have reverted the x64-only fix 54f565b6b (fork issue 6, D300), and the
installer's `--source-commit` named a local commit that was never public (ticket log, 2026-11-28 15:2x). Code and tests
`[C]`; nothing pushed, no network.

### 9.1 The commands

```
# the package on the public tip (the default; --fetch fetches origin/x64 and the DLL branch into the clone first)
python -I -X utf8 tools/export/package.py --rev <REV> --out C:/c5-64bit-work/<t>/package --fork-clone <own clone> --fetch \
       [--dll-branch <the pin's fork branch>] [--tag <name>] [--export-message <file>] [--last-export <public commit>] \
       [--landed <public commit>=<import commit> ...] [--drop <path under 64bit/> ...]
# the first pull request's two commits on Release-5.5, as before
python -I -X utf8 tools/export/package.py --from-base --rev <REV> --dll-branch <branch> --out <dir> [--keep-dll-commits ...]
# right before the push (after a fresh fetch of x64), and after it (fetched back)
python -I tools/export/sync_check.py before --fork <clone> --export-commit <E> --rev <REV> --manifest <OUT>/files.tsv
python -I tools/export/sync_check.py after --fork <clone> --export-commit <E> --manifest <OUT>/files.tsv
```

Exit codes of both: 0 done/passed, 1 refused (a check), 2 usage or git error.

### 9.2 What the package makes on the tip `[C: tests 9.5]`

- **Parent**: the tip of `--public-tip` (default `origin/x64` in the fork clone). The export commit's tree is the
  tip's tree with `64bit/` replaced by the export's tree (the same blob-checked build as commit 2), so its diff is
  exactly what the tip lacks: an outside commit already on `x64` that this repository imported stays as it is.
  A package whose tree equals the tip's is exit 2 ("nothing to commit").
- **The DLL part** is the tip's, unchanged, unless `--dll-branch` names a tree that differs from the tip's outside
  `64bit/` (the pin moved). Then one DLL commit (that tree outside `64bit/`, the tip's `64bit/`, message
  `commit-1.txt` or `--dll-message`) goes between the tip and the export commit; with `--keep-dll-commits
  --dll-since <old pin>` the DLL branch's commits after the old pin are kept one by one as in section 8.4 (the old
  pin's tree must equal the tip's outside `64bit/`, so the kept commits are known to fit). Without `--dll-branch` the
  tip's DLL part is kept and no check is made against the pin.
- **Message** of the export commit: `--export-message FILE`, else a fixed text ("Update the 64bit folder", the counts
  added / changed / removed and the total); both pass the public-text check of section 2 before anything is written.
- **Checks** printed in `summary.txt`: the export commit sits on the tip (over the DLL commits, if any), our
  commits' committer and the export commit's author are the no-reply address, the export commit changes only
  `64bit/`, its tree outside `64bit/` is the tip's (or the DLL branch's when the pin moved), the DLL commits leave
  `64bit/` alone, the file count equals the manifest's.
- **Then the sync check** (9.4) on the result; a refusal there is exit 1 and leaves no branch, tag or ledger line.
  `OUT/sync-check.txt` holds its lines either way.
- **Tag and ledger** (both modes, after the branch is made; never for a NOT AN EXPORT package): the tag
  `export/<--tag, default x64-<rev7>>` on REV in this repository (an existing tag on REV is used again, one on another
  revision is exit 2: an export tag never moves); export.py's ledger line in `ops/export/ledger.tsv` when the tag is
  new; and one line in **`ops/export/public.tsv`** (date, tag, revision, manifest hash, files, public parent, our DLL
  commits, export commit, branch, mode `tip` or `from-base`). Like export.py's ledger, both files are left
  uncommitted: the MC's checkout holds them, and the sync check reads `public.tsv` to tell our commits from outside
  ones. Nothing is pushed.

### 9.3 The import tool's changes (`upstream-export.md` section 9.4)

The public parent as the 3-way base (blobs copied, no history), new unlisted files accepted and named for the
allow-list, the part outside `64bit/` set apart for a pin move, and a `Patch-Id:` line in every import commit's
message so that a squash merge of the imported pull request is recognised.

### 9.4 The sync check `[C: tests 9.5]`

`before` refuses unless: (1) the public tip is an ancestor of the export commit and only our commits lie between;
(2) the last export on the public line is known: the newest commit of `public.tsv` (export or DLL commit) that is an
ancestor of the tip, or `--last-export` for the first run (the ledger holds no line of the pushes before 0873: for the
first package on today's `x64`, name the tip's own export commit, the newest commit the MC made from an export);
(3) every commit after the last export that is not ours and that changes `64bit/` has an import commit that is an
ancestor of REV: one whose "Upstream commits:" list names it (an import of the merged commit itself), or whose
`Patch-Id:` equals its `git patch-id --stable` (a squash merge of the imported pull request's commits: same diff, new
hash), or one that `--landed S=I` names (a port by hand); (4) every file such a commit added or changed under `64bit/`
and the tip still has is in the export (an outside file the allow-list does not export would be deleted by the
export), unless `--drop` names it; (5) every file outside `64bit/` such a commit changed has the tip's blob in the
export commit, else "the export would revert its change ... move the DLL pin onto it first"; when the tip's DLL part
is kept, a NOTE says the pin may lack it (a pin move on the DLL fork); (6) the export commit's `64bit/` equals the
manifest: path, size and SHA-256 of every file, no other file. `after` checks that the public branch is the export
commit and its `64bit/` equals the manifest. The check reads only; it fetches nothing.

### 9.5 Tests `[C, 2026-11-28, workstation, git 2.43.0.windows.1, Python 3.11.5]`

`PYTEST_DISABLE_PLUGIN_AUTOLOAD=1 python -I -X utf8 -m unittest discover -s tools/export/tests -p "test_[pi]*.py"`
through `quietlock.py run` (temporary repositories only; the fake public repository is the fork stand-in with an `x64`
branch made by a `--from-base` package and a local push). `test_package.py` class `TestOnTip`, 15 cases: the export
commit on the tip with only `64bit/src/main.cpp` changed, tag and both ledger lines, nothing pushed; no
`--dll-branch`; nothing to commit; a tag on another revision; an outside commit not imported (exit 1, no branch, tag
or ledger line); imported (kept, not reverted); a squash merge matched by patch id; a hand port named by `--landed`;
an outside new file off the allow-list (refused, `--drop`, then on the allow-list and exported); the pin moved (one
DLL commit) and kept one by one with `--dll-since`; a pin move that would revert an outside DLL change (refused for
the new pin and the old one, kept with a NOTE without `--dll-branch`); the first run without a ledger line needs
`--last-export`; `sync_check.py before` and `after` around a local push, and a wrong manifest; a tip that moved after
the package. The 30 older cases run with `--from-base`. `test_import_patch.py`: section 9.4 of `upstream-export.md`.
Results (2026-11-28 17:5x EST): 81 tests (45 of the package, 36 of the import) OK in 469 s; `TestOnTip` alone 15 in
about 220 s.

### 9.6 Not verified

- Nothing ran against the real fork or `x64`: no fetch, no push, no package on today's tip 54f565b / f1517f226 (the
  first real package needs `--last-export`, 9.4 point 2). Whether `main` carries the x64-only fix 54f565b6b (D300)
  under the same paths was not checked: if it does not, the first export on the tip shows it as a change of those
  files; read the export commit's diff (`git diff <tip> <E> -- 64bit/`) before the first push.
- How GitHub's squash merge of a real pull request (fork pull request 7) compares by patch id with the import made
  from its head: equal in the test (a squash of one commit on the same base); a pull request based on an older tip, or
  one whose squash GitHub rebases, can give another patch id, and then needs `--landed`.
- Line ends after a GitHub merge (the Architect's note section 9): the manifest compare is by blob bytes; a file that
  GitHub re-normalises would show as a difference.
- The installer's `--source-commit` should now name the export commit, and only once pushed (the summary says so);
  `tools/installer` was not changed (not in this ticket).
