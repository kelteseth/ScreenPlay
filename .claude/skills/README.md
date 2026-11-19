# Project skills

Written for this repo:

- **`cpp-style`** — the C++23/Qt 6 conventions, as the code actually is.
  Load before writing, editing or reviewing any `.h`/`.cpp`.
- **`gitlab-review-mr`** — pre-merge review of the current branch. Reports
  findings in the terminal and never posts to GitLab.
- **`build-and-test`** — building via `Tools/build.py --log`, unit tests, runtime logs, chuck UI tests.
- **`changelog`** — authoring `Docs/Changelogs/<year>/Changelog.md`.
- **`translation`** — translating and reviewing the UI strings: what the app's
  terms mean, per-language glossary, `Tools/translation_json.py` workflow.
- **`qml-wallpaper-performance`** — keeping animated QML wallpapers and widgets
  cheap: `fpsLimit` in `project.json`, lower-resolution layers, measuring GPU load.

The `chuck-*` and `tester-integration` skills are **copies** from the
`ThirdParty/chuck_tester` submodule (chuck_tester has no Claude plugin
manifest yet, so they can't be loaded from the submodule directly).

After updating the submodule, re-sync them:

```bash
cp -r ThirdParty/chuck_tester/chuck/skills/. ThirdParty/chuck_tester/tester/skills/. .claude/skills/
```

Qt's skills (qt-qml, qt-qml-test, qt-cpp-review, docs, ...) are NOT copied —
they come from the `qt-development-skills` plugin enabled in
`.claude/settings.json` (marketplace: TheQtCompanyRnD/agent-skills).
`qt-gui-design` is disabled there via `skillOverrides`.

A `PreToolUse` hook (`.claude/hooks/require_skill.py`) blocks edits to
`.h`/`.cpp` until `cpp-style` is loaded, and to `.qml` until `qt-qml` is.
