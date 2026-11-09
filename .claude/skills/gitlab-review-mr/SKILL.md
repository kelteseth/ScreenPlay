---
name: gitlab-review-mr
description: 'Review the current ScreenPlay branch or merge request before merging. Use when asked to review an MR, review the diff, check a branch before merge, or run /gitlab-review-mr — and offer it before committing a sizeable change. Runs the deterministic Tools checks, then focused review aspects (code, Qt, QML, IPC/multi-process, cross-platform, changelog, errors, tests, docs, license). Reports findings locally and never posts to GitLab.'
---

# Review a ScreenPlay merge request

**Review aspects (optional):** "$ARGUMENTS"

## The philosophy this review runs on

ScreenPlay is an AGPL/commercial dual-licensed project with **one developer**.
That changes what a review is for, so start here:

- **The output is for the developer, in the terminal. Nothing is ever posted to GitLab.**
  No inline threads, no MR notes, no summary comment — not on the maintainer's own MRs, not on
  a contributor's. `glab` is used **read-only**, to fetch context.
- **Signal only.** There is no second reviewer to catch a bad finding, and no
  team to impress with thoroughness. A review that reports twelve things so that
  two are real has wasted the session. Report the two.
- **Never report what a tool already owns.** Formatting is `clang-format`'s job,
  not a finding. Missing SPDX headers and moc includes are a script's job — run
  the script instead of writing a paragraph.
- **No process theater.** Don't suggest adding tests, docs, or abstraction
  because a checklist says so. Suggest them when their absence will actually cost
  the project something concrete, and say what.
- **Respect the house style.** `cpp-style` and `AGENTS.md` describe deliberate
  choices — Qt containers, `QObject* parent`, `auto` by judgement. A finding that
  contradicts them is wrong by definition, not a difference of opinion.
- **English, plain prose, fully qualified symbols** (`ScreenPlayManager::shutdown`,
  with argument types when overloaded).

## Step 1 — Scope the review

```bash
git branch --show-current
git log --oneline --no-merges $(git merge-base HEAD origin/master)..HEAD
git diff --stat $(git merge-base HEAD origin/master)..HEAD
```

If an MR exists for the branch, read it for context that the diff does not carry
— the intent, the screenshots, any discussion:

```bash
glab mr list --source-branch "$(git branch --show-current)"
glab mr view <id>
```

If the branch name doesn't start with `feature/`, `fix/` or `ci/` (see
"Branches" in the root `AGENTS.md`), report it as a finding. The pipeline then
never rebuilds the Linux CI images, which matters most when the diff touches
`Tools/docker/` or the package list in `Tools/setup_linux.sh`.

Name any attachment or screenshot you could not open rather than reviewing around
it silently. If `glab` is missing or there is no MR, continue from the diff alone
— nothing downstream depends on it.

**Who wrote it matters for tone, not for rigor.** A contributor MR gets the same
scrutiny plus the license checks in Step 5; the findings still go to the terminal,
where the developer decides what to say to them in their own words.

## Step 2 — Run the deterministic checks first

These are seconds of work and they remove whole categories of finding before any
agent runs. From the repo root:

```bash
uv run Tools/check_format_cpp.py --check --stage-only
uv run Tools/check_format_qml.py --check --stage-only
uv run Tools/check_format_cmake.py --check --stage-only
uv run Tools/check_license_header.py
uv run Tools/check_moc_includes.py
```

- Drop `--stage-only` to cover the whole branch rather than staged files.
- The format scripts **rewrite files in place without `--check`** — always pass
  `--check` during a review.
- A failure here is reported as one line naming the fixing command, not as a
  finding: *"`check_format_cpp.py` fails on 3 files — run it without `--check`."*
  The first three are the CI `check` stage, so they block the pipeline.

## Step 3 — Pick the aspects that apply

Default is every aspect the diff actually touches. `$ARGUMENTS` overrides.

| Aspect | Run it when |
|---|---|
| `code` | Always — correctness, `cpp-style` and `AGENTS.md` compliance |
| `qt` | Changed C++ uses Qt APIs (QObject, signals/slots, models), threads (`QtConcurrent`, `QFuture`) or coroutines (`QCoro`) |
| `qml` | Any `.qml` changed |
| `ipc` | `ScreenPlaySDK/`, `SDKConnection`, `IpcFrameBuffer`, or process startup changed |
| `platform` | Any `#if defined(Q_OS_*)` block, path handling, or process launching changed |
| `errors` | Error handling, early returns, or logging changed |
| `tests` | Test files changed, or behaviour changed that a `tst_*` target covers |
| `changelog` | Always — see Step 4 |
| `docs` | New/renamed public symbols, or a module's `AGENTS.md` may now be stale |
| `license` | A contributor wrote the MR, or third-party code/assets were added |
| `simplify` | Requested explicitly, or the diff is visibly over-built |

Mission briefs for each aspect: [references/review-aspects.md](references/review-aspects.md).

**Launching them.** Invoke `qt-cpp-review` and `qt-qml-review` (from the
`qt-development-skills` plugin, enabled in `.claude/settings.json`) with the Skill
tool **first** — their lint phases finish in seconds and hand you their own agent
missions. Then launch those missions **together in one parallel batch** with the
aspect agents, as `general-purpose` agents. Running the Qt skills as a second wave
wastes ten minutes of wall clock.

Scale the fleet to the diff. A two-file change does not need eight agents; fold
the applicable missions into one or two. There is no pr-review-toolkit plugin in
this repo — do not reference its named agents.

## Step 4 — The changelog check

ScreenPlay keeps **one file per year**, `Docs/Changelogs/<year>/Changelog.md`,
with **one `##` section per MR**, newest at the bottom. There is no validation
script — this check is manual. The `changelog` skill owns the full rules; the
review only verifies:

1. The branch's MR has a `##` section in the current year's file, headed
   `## [!<MR>](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/<MR>) Title`.
2. It covers **every** commit in the range, or the commit is in the "does not
   belong" set (formatting, comment-only, internal rename, merge/revert mechanics,
   editor config, the changelog commit itself).
3. It documents the **net effect** — the end state of the branch. A class that was
   added and renamed before merge appears only under its final name; a bug
   introduced and fixed on this branch is not mentioned at all. A bug that shipped
   to users always belongs under `#### Fixed`.
4. Subsections appear only when they have content, in order: `#### New`,
   `#### Fixed`, `#### Removed`, `#### Changed`.

The two gaps to look for every time, because they are the ones that recur:

- **Commits made after the changelog commit.** The changelog is almost never the
  last commit on a branch.
- **A missing `#### Removed`.** Deletions are the easiest thing to forget and the
  most disruptive downstream.

Also check the MR description still reads soundly (overall summary, then the
handful of biggest points — not a copy of the changelog). A stale changelog is an
**Important** finding; `AGENTS.md` forbids committing code against one.

## Step 5 — License and provenance (contributor MRs, or new third-party code)

The dual license only holds if every file is clean:

- **SPDX header** on every new `.c/.cpp/.h/.qml/CMakeLists.txt/.py`:
  `SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only`.
  `check_license_header.py` in Step 2 already told you.
- **CLA checkbox ticked** in the MR description
  (`.gitlab/merge_request_templates/MergeRequest.md`). Not ticked is a **Critical**
  finding — the contribution cannot be merged under the dual license without it.
- **New third-party code or assets** need their origin and license stated, and a
  license compatible with both AGPL-3.0-only *and* commercial relicensing.
  Anything GPL-only, CC-BY-NC, or of unclear origin is **Critical** — it would
  silently poison the commercial license.
- Vendored code belongs under `ThirdParty/`, not pasted into a module.

## Step 6 — Verify every candidate, then report

**The agents produce candidates, not findings.** Open the real code at each
file:line and confirm it before it reaches the summary. Drop anything that:

- the surrounding code already handles,
- contradicts `cpp-style`, a `AGENTS.md`, or a comment that documents the choice
  deliberately (the coroutine-by-value parameters and the `m_links` map in
  `screenplaymanager.h` are the two that get "fixed" wrongly most often),
- is a style preference clang-format does not enforce,
- would be a finding on code the MR did not touch.

**Say how many candidates you dropped and why.** That is the evidence the gate
ran, and it is how the trust in the rest is calibrated.

Then print one line per surviving finding, **numbered continuously across all
severities** so they can be referenced by number:

```
Dropped 6 candidates (4 contradicted cpp-style, 2 were pre-existing).

Critical
- #1 ScreenPlaySDK/src/screenplaysdk.cpp:142 — WHAT (WHY)
Important
- #2 ScreenPlay/src/screenplaymanager.cpp:410 — WHAT (WHY)
Suggestion
- #3 ScreenPlayCore/src/util.cpp:88 — WHAT (WHY)
```

Severity:

- **Critical** — it breaks, corrupts, crashes, or cannot be merged (license).
- **Important** — it will cost real time later: a stale changelog, a protocol
  change on one side only, a silent failure path.
- **Suggestion** — worth knowing, fine to ignore.

Write each line for someone who did not run the review: state WHAT is wrong and
WHY it matters as a concrete consequence ("a wallpaper that connects late is
dropped as an orphan"), not as shorthand. Length follows the finding — a
mechanical bug is one sentence; a design concern takes as long as the reasoning
genuinely needs.

## Step 7 — Ask, then act

Offer exactly two things:

- **Fix directly** — apply the findings to the working tree. Either all of them,
  or the ones named by number (`#1 #3`). Each fix stays scoped to its finding.
- **Nothing** — stop here.

Then:

- **Do not commit.** `AGENTS.md` requires explicit confirmation before any commit
  or amend. Apply to the working tree, say what changed, and stop.
- Re-run the Step 2 checks after fixing — a fix can break formatting.
- If a fix touches behaviour a `tst_*` target covers, run that target and report
  the result rather than assuming.
- Never write an MR comment, thread, or note as part of this skill.

## Usage

```
/gitlab-review-mr              # everything the diff touches
/gitlab-review-mr ipc platform # only those aspects
/gitlab-review-mr changelog    # just the changelog gate
/gitlab-review-mr simplify     # over-built diff, look for what to cut
```

## References

- [references/review-aspects.md](references/review-aspects.md) — the mission brief
  for each aspect, and the ScreenPlay-specific traps each one hunts.
