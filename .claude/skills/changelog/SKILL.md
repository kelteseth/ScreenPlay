---
name: changelog
description: 'Write or update entries in Docs/Changelogs/<year>/Changelog.md for ScreenPlay, and the MR description that goes with them. Use when: adding a changelog entry for a merge request, checking whether a changelog section is complete, reviewing changelog wording before merging, or writing/updating a GitLab MR description.'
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

## What does not belong

- Formatting/whitespace/clang-format commits, comment-only edits
- Pure internal renames with no caller outside the file
- `.vscode/`, `.vs/`, editor or local-tooling config
- Version-control mechanics (merge commits, revert-of-own-commit, gitlink
  cleanups) unless CI or a clone step actually changed for others
- Changelog commits themselves
- Per-commit narration: "then we also tried X" — see net-effect rule
- Praise, effort, or process ("large refactor", "took several iterations")
- Test suites, test helpers and what a test covers: that belongs in the commit
  and the MR description
- Internals: how a feature is built, private classes, threads, protocols,
  codecs, the list of OS APIs per platform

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

**Nobody reads long entries.** A bullet is at most two short sentences,
about 30 words. If it needs more, the extra belongs in the commit message or
the MR description, not here. A whole MR section should fit on one or two
screens.

- Format: `**Term**: what changed.` Effect only; leave out *how*.
- One bullet = one change the reader can act on or notice. Merge small
  related fixes into one bullet ("Example widgets: wrong clock times, wrong
  weather icons").
- Name a symbol only when a developer must act on it: a renamed or removed
  QML type or API, a changed meaning, a new module to import. Otherwise use
  the words a user sees.
- When a later commit changes a feature already in the section, rewrite its
  bullet to the end state. Never append to it.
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

## The MR description

Write it from the same facts, at the same time. The changelog section holds the
detail; the description is what a reviewer reads first, so it must not repeat
the changelog. Fill the template (`.gitlab/merge_request_templates/MergeRequest.md`):

- **SVG diagrams (optional), only for complex topics.** Add one where the
  prose alone is hard to follow: architecture across modules, multi-process or
  IPC flows, a data path through several layers, a dependency or version
  split like Qt vs. WebEngine. Never draw one for a simple feature, a UI
  tweak, a fix or a list of unrelated changes. A diagram for the whole MR goes
  at the top of the description. A diagram for one complex headline feature
  goes directly under that feature's highlight, so an MR can have none, one,
  or a few. Make each 949 px wide, the measured width of the description text
  in GitLab's default fixed layout (GitLab scales it down in narrower views),
  and about 350 px tall. Use few labels at about 14 px and plain shapes.
  Give it an opaque background so it reads in GitLab's light and dark themes.
  Upload it with `glab api projects/:id/uploads --form file=@diagram.svg`
  (`--form`, not `-F`, which sends JSON) and paste the returned `markdown`
  where it belongs. Don't commit it to the repo. A fine-grained token needs the
  **Markdown Upload: Create** project permission; without it the call returns
  403. In that case, hand the file to the user to drag into the description
  in the web UI.
- **Summary** — two sentences on why the MR exists, then at most six one-line
  highlights. A highlight names the change, not how it was built.
- **Review focus** — where a reviewer's attention pays off: risky paths,
  platforms nobody tested on, behaviour that changed on purpose. At most four
  one-line bullets.
- **Testing** — what ran and what did not, including known failures. Two or
  three lines, no test counts and no list of what each test covers.
- **Changelog** — a link to the `!NNN` section, never a copy of it.
- **Leave out the Contributor Agreement section** of the template. It is for
  outside contributors. Leave out **Related Issues** too when there is none.

**Write it like the commit messages: plain, short, human.** The whole
description fits on one screen. One short sentence per bullet, in the words a
user or reviewer would say, with no bold lead-ins, no function names unless a
reviewer has to open that function, and no explanation of how something works.
"Wallpapers and widgets have no log file of their own" is right;
"`ScreenPlaySDK::messageHandler` sends a message to the app and only falls back
to the previous handler when it could not be sent" is the commit's job.

Keep it current as the branch moves: when the changelog section changes in a
way a highlight no longer matches, update the description too
(`glab mr update <id> --description "$(cat file.md)"`). Never mention
Claude/AI in it.
