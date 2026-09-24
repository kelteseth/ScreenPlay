---
name: changelog
description: 'Write or update entries in Docs/Changelogs/<year>/Changelog.md for ScreenPlay. Use when: adding a changelog entry for a merge request, checking whether a changelog section is complete, or reviewing changelog wording before merging.'
---

# Writing the ScreenPlay changelog

The changelog is a **release document**, not a commit log. It is read by two
audiences at once:

- **End users** — "what changed in the app I run?" They need the effect: the
  new setting, the fixed crash, the removed panel.
- **Developers** — "what changed in the codebase I build on?" They need the
  new class/target/API name, the dependency bump, the changed build step.

Everything in the file must serve at least one of them. Nothing else goes in.

## The one rule that gets broken most: net effect only

A merge request is squashed into its **end state**. If a branch went
A → B → C, the changelog documents **C** only.

- Never document an intermediate refactor that a later commit replaced.
- Never document a bug that only ever existed on this branch and was fixed on
  this branch — for the reader it never happened.
- Never document a file/class that was added and then renamed or deleted
  before merge. Only its final name exists.
- If two commits change the same behaviour, write **one** bullet describing
  where it ended up, and link both hashes if both are meaningful.

Fixes for bugs that were released to users are the opposite case: those always
belong in `#### Fixed`, because the user experienced them.

## What belongs

Include, if it is visible to a user or a developer:

- New features, settings, panels, commands, keyboard shortcuts
- Fixed crashes, hangs, data loss, silently-dropped settings, wrong rendering
- Removed files, classes, QML components, settings, behaviours
- Renamed or restructured public pieces (QML components, C++ classes, CMake
  targets, module URIs)
- Dependency and toolchain versions (Qt, FFmpeg, vcpkg, Steam SDK, Python)
- Build/deploy changes that alter how someone builds or ships the app
  (new submodule, new install rule, changed preset behaviour)
- New test suites/targets — developers need to know they exist and how to run
  them

## What does not belong

- Formatting/whitespace/clang-format commits, comment-only edits
- Pure internal renames with no caller outside the file
- `.vscode/`, `.vs/`, editor or local-tooling config
- Version-control mechanics (merge commits, revert-of-own-commit, gitlink
  cleanups) unless CI or a clone step actually changed for others
- Changelog commits themselves
- Per-commit narration: "then we also tried X" — see net-effect rule
- Praise, effort, or process ("large refactor", "took several iterations")

## Structure

One `##` section per merge request, newest at the bottom of the year file:

```markdown
## [!115](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/115) Short Descriptive Title

#### New
#### Fixed
#### Removed
#### Changed
```

- Only write the subsections that have content, always in that order.
- Inside a subsection, group related bullets under a `**Bold area**` line
  (e.g. `**Timeline**`, `**IPC**`, `**Build & dependencies**`) once a
  subsection exceeds ~6 bullets.
- Link the commit(s) that carry the change:
  `([\`abc1234\`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/abc1234))`.
  Short hashes only; several hashes on one bullet is fine and preferred over
  duplicate bullets.
- Bold the subject of a bullet when the subsection is a flat list, so it can
  be skimmed.

## Writing the bullets

- Lead with the effect, then the mechanism: *what changed for me*, then *how*.
- One bullet = one change the reader can act on or notice.
- A non-obvious fix earns one sentence of root cause — it is the only place
  that knowledge survives. Example: the `fi`-ligature entry explains the
  duplicate font family, because that is what makes it findable next time.
- Name the real symbols: `IpcFrameBuffer`, `WallpaperFpsControl`,
  `ContentTypes::ExampleContent` — developers grep for these.
- Use the user-facing wording for user-facing things: the setting label, the
  menu entry, the shortcut (`Ctrl+Shift+F`).
- Past tense for fixes, plain present for features. No "we".

## Checking a section for completeness

Before merging, diff the section against the actual MR range:

```bash
git log --oneline --no-merges $(git merge-base HEAD origin/master)..HEAD
git diff --stat $(git merge-base HEAD origin/master)..HEAD
```

For every commit, decide: covered, deliberately omitted (see "does not
belong"), or missing. Watch for the usual gaps:

- Commits made **after** the changelog commit — the changelog is almost never
  the last commit on a branch.
- A missing `#### Removed` section: deletions are the easiest thing to forget
  and the most disruptive for developers.
- New public properties/APIs mentioned only inside a test bullet.
- Changes only visible in the diffstat (new install rules, new CMake targets,
  deleted assets) that no commit subject mentions.
