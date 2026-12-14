---
name: code-review
description: Review Crash Team Racing Expanded changes for correctness, regressions, unnecessary complexity, performance costs, and validation gaps.
---

# Code review

Use this skill when asked to review changes, a branch, a commit, or a pull request. Review the requested scope without changing code unless the user also asks for fixes.

Establish the requested scope and baseline. For a local review, inspect
worktree status and relevant staged, unstaged, and untracked files. For a PR
or branch, use the specified base or state the inferred base. Preserve user
changes.

Read callers and affected tests alongside the diff. Follow initialization,
transitions, error paths, and cleanup. Use `codebase-navigation` for ownership,
`game-domain-knowledge` for gameplay fidelity, and relevant subsystem skills
for cross-cutting changes.

## Correctness

- Check unity include order, file-static collisions, declarations, and build
  and test paths. Respect overlay ownership and the game/platform boundary.
- Trace consumers of changed 32-bit layouts, MEMPACK lifetimes, scratchpad
  regions, packed GPU links, pointer repair, and checkpoint or save-state data.
- Check mode and player-count gates, overlay transitions, per-viewport HUD
  and rendering, ordering tables, VRAM ownership, and neighboring screens.
- Verify defaults, INI/menu consistency, compatibility with saved data, asset
  loading, input, and protection of real memory-card saves.
- Trace empty inputs, independent candidate types, cancellation, retry, and
  failures between validation and execution. Use `custom-content` for library
  and import changes.

## Simplicity

Look for unused results, redundant checks, repeated workflows, and existing
owner operations that could replace new code. Identify what can be removed
and which differences between callers must remain. Flag long functions or
crowded files when they obscure ownership. Weigh abstraction costs against
duplication. When reporting net growth, separate application code from tests,
documentation, and resources. Avoid arbitrary line limits.

## Performance

- Trace the caller frequency, including view getters and callbacks. Separate
  work per frame, player, viewport, and visible row from work on entry or input.
- Identify repeated preparation within one action, temporary allocations,
  nested scans, and file I/O. Estimate how the work scales with library size.
  Check early exits and supported worst cases before giving operation counts.
- For unchanged inputs, identify the event that could prepare the result and
  what would invalidate it. Check whether a local edit requires a full refresh.

## Verify and report

Verify suspected issues against actual control flow and supported inputs.
Use `testing` and `debugging-and-validation` for focused checks. Builds compile
tests without running them. Separate confirmed defects from unverified risks,
and inferred costs from measured timings.

Report actionable findings in severity order with file and line range,
trigger, impact, and a concrete remedy. Focus on introduced issues. Omit
style-only findings and unrelated pre-existing defects. List material test
gaps and checks not run separately. If no findings remain, say so and
summarize residual risks.
