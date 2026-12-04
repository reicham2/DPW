# Documentation guide

How to document a change without overloading the documentation. The goal is
**less but correct** text: every fact lives in exactly one place, written for
one audience, and describes the current behaviour.

## Where does it go?

| Content | Place | Audience / language |
| --- | --- | --- |
| What DPWeb is, setup, development commands, tests | [README.md](../../README.md) | Operators and contributors, English |
| One short paragraph per user-visible feature + link to details | README feature section | Users/admins, German, UI terms in **bold** |
| Configuration effects, permissions, data storage, retention, background jobs, failure modes, upgrade notes | [docs/operations.md](../operations.md) | Operators/admins, German |
| How to build features, reusable infrastructure, these rules | `docs/development/` | Contributors and AI agents, English |
| Rules every contributor must follow | [AGENTS.md](../../AGENTS.md) | Contributors and AI agents, English |
| Why non-obvious code is written the way it is | Code comment next to the code | Developers |
| Exact behaviour and edge cases | Tests | Developers |
| What changed, why, how it was verified, history | PR description / commit message | Reviewers |
| Generated facts (ports, images, defaults, jobs) | README repository-reference block | regenerate, never hand-edit |

If a fact does not fit any row, it probably does not need documenting.

## Decide first: is a documentation change needed?

Ask in order:

1. **Does a user, admin or operator have to know or do something new?**
   (new screen or menu entry, changed workflow, new setting, new permission,
   new data stored, new retention, new job, new external service, upgrade step)
   → Update the existing section, or add one (see budgets below).
2. **Does a contributor have to build things differently?** (new shared helper,
   new convention, new test suite) → Update `docs/development/` or `AGENTS.md`.
3. **Did a documented command, default, path or claim change?** → Fix the
   sentence that is now wrong.
4. Otherwise (bug fix restoring documented behaviour, refactor, styling,
   internal change) → **no documentation change**. Say so in the PR with a short
   reason. Do not make a cosmetic edit to "touch" the docs.

## Budgets

- **README feature section:** a heading and 1 short paragraph (about 3–6 lines):
  what it does, where to find it (**Menü > Eintrag**), who may use it, and a link
  to the operations reference if there is more. No API paths, table names,
  class names or edge cases.
- **Operations section:** only what an operator needs to configure, run, secure,
  troubleshoot or upgrade it. Prefer a short list or table over prose. One topic
  per heading.
- **Development docs:** a pattern, the canonical file to copy, and the pitfalls.
  Not a line-by-line walkthrough of the code.

If a section grows beyond its budget, move detail one level down (README →
operations → code/tests) instead of adding more text at the top.

## Rules that keep the docs small

1. **One fact, one place.** Link to the canonical section instead of repeating
   it. Repeated warnings and defaults drift apart.
2. **Link, don't copy, inventories the code already maintains** — routes, ENV
   lists, enums, permission tables, template variables when they are listed in
   source. Link the source file instead. Values the docs must state are
   generated or checked by `node scripts/check-docs.mjs`.
3. **Describe the present.** No "neu", "jetzt", "seit PR #…", "früher",
   "wurde geändert" — history belongs in the PR. Exception: upgrade notes that an
   operator must act on.
4. **Edit, don't append.** Rewrite the existing paragraph so it is correct as a
   whole; do not add a correcting sentence below an outdated one.
5. **Delete what is gone.** Removing or replacing a feature removes or replaces
   its documentation in the same PR.
6. **No implementation narration** in README/operations. Readers need behaviour
   and consequences, not how a function works.
7. **Do not document the obvious UI.** Document what is surprising, restricted,
   destructive, irreversible or configurable.
8. **Be exact.** Name real menu labels, settings, commands and limits; verify each
   against source. Never invent flags, defaults or guarantees.

## Style

- Plain Markdown headings (no inline HTML) so anchors can be checked.
- Relative links to files and headings, relative to the file that contains them
  (from this folder: `[Betriebsreferenz](../operations.md#audit-log)`).
- New German text uses real umlauts (ä, ö, ü). Use Swiss spelling (`ss`)
  consistently within a section.
- UI labels in **bold**, exactly as shown in the app; code, paths, ENV names and
  commands in backticks.
- Mark destructive commands and data-loss risks in **bold**, once, where the
  command is documented.
- No secrets, real tokens, tenant IDs, personal names or emails in examples;
  use placeholders like `<backend-port>` or `example.invalid`.

## Example

Too much for the README:

> Die neue Funktion **Auswertung** speichert die Werte jetzt über
> `PUT /activities/:id/evaluation` in der Spalte `actual_participants` usw. Der
> Handler prüft die Berechtigung und … Früher gab es dafür nur ein Freitextfeld.

(History, API path, column names and handler internals — none of it helps a reader.)

Right size for the README (details in the operations reference):

> Die Schaltfläche **Auswertung** öffnet am Aktivitätstag eine rollenabhängige
> Auswertung: Verantwortliche erfassen Teilnehmendenzahl und Zeiten, alle anderen
> bewerten die Aktivität. Details stehen in der
> [Betriebsreferenz](../operations.md#aktivitätsauswertung).

## Checks before handing off

```bash
node scripts/check-docs.mjs
```

```bash
node --test scripts/check-docs.test.mjs
```

After changing a source of the generated README block (Compose files,
Dockerfiles, CMake, `app_config.cpp`, cron jobs in `main.cpp`, `init.sql`), run
`node scripts/check-docs.mjs --write`, review the diff and the prose around it.
The check covers generated facts, ENV coverage, command names and links — not
whether prose is still true. That review is yours.

In the PR's **Documentation impact** section, write one of:

- "Updated README section X and operations section Y; verified against `<file>` / `<command>`."
- "No documentation change: `<reason>`; README and operations reference remain accurate because `<…>`."
