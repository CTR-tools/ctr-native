---
name: documentation
description: Write or reorganize Crash Team Racing Expanded documentation, keeping user guides, technical references, and working plans separate.
---

# Documentation

Use this skill when writing, updating, or reorganizing project documentation.
For feature plans, also use `feature-planning`.

## Choose the audience and location

- `README.md` is the entry point: keep summaries and navigation concise, linking
  to detailed guides rather than duplicating them.
- `docs/features/` is user documentation. Explain observable behavior, setup,
  options, defaults, limitations, and useful examples. Keep internal symbols,
  resource ownership, and implementation walkthroughs in technical references.
- Technical references belong outside `docs/features/`, following the existing
  organization under `docs/`. Describe current formats, architecture, subsystem
  responsibilities, lifetimes, and extension points as relevant to the topic.
- Working plans hold checklists, progress, pending verification, historical
  decisions, and fixture/playtest narratives. Do not put these into permanent
  reference documentation. Follow `feature-planning` for new plans; preserve
  existing plans unless asked to move or reorganize them.

## Write the current contract

- Read the implementation and existing related documentation before describing
  behavior. Use relevant subsystem skills to find owners and consumers.
- Document the current design, not the sequence of intermediate implementations
  that led to it. Explain a design rationale only when it helps readers use or
  maintain the current system.
- Keep documented limitations that affect actual use or integration, but omit
  implementation progress reports and session-specific test results.
- Use repository-root-relative paths and exact option, field, and symbol names.
  Keep examples consistent with the actual parser, defaults, and fallback rules;
  do not turn local fixtures into general requirements or supported limits.
- Prefer one authoritative explanation with links from other documents. Keep
  additions focused; avoid repeating code or unrelated architecture details.

## Maintain navigation

- When moving or renaming documentation, update incoming links and references,
  including relevant skill pointers. Preserve unrelated edits and local plans.
- Check changed Markdown for stale paths, broken relative links, contradictory
  claims, and whitespace errors. Documentation-only work does not require a game
  build unless it also changes executable behavior or generated build inputs.
