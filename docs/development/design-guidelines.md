# Design guidelines

How DPWeb screens should look and behave so that the app feels calm, familiar
and quick to use. These rules apply to every UI change. The shared classes and
helpers they refer to are listed in the [building blocks](building-blocks.md);
the general coding rules are in the [coding guidelines](coding-guidelines.md).

## Principles

1. **Familiar before new.** A new screen looks and works like its nearest
   neighbour (same headings, cards, buttons, wording). Users should never have
   to learn a second way of doing the same thing.
2. **One obvious next step.** Each view or dialog has at most one
   `.btn-primary`. Everything else is secondary, quieter, or tucked away.
3. **Every action answers.** After a click the user sees that something
   happens (busy state) and how it ended (saved, error, result).
4. **Show what is needed now.** Keep the default view short. Put details,
   per-item settings and rarely used options into
   [collapsible sections](#collapsible-sections) instead of long pages.
5. **Forgiving.** Destructive actions ask first or can be undone; unsaved input
   is not lost by navigating away (see autosave and drafts in the
   [building blocks](building-blocks.md#saving)).
6. **Phone first-class.** Leaders use DPWeb on their phones; every screen must
   work at 390px width.

## Layout

- Content sits on cards: `var(--card-bg)`, `border-radius: 10px`,
  `box-shadow: var(--card-shadow)`. Do not nest cards in cards.
- Order a screen top to bottom: title, short explanation (one sentence, muted),
  the main content, then the actions. Put actions where the eye ends: below a
  form, at the bottom right of a dialog.
- Group related fields with a heading (`.form-section-title` in forms, `h3` in
  admin tabs) instead of separator lines.
- Reuse the spacing of the neighbouring screen. Related controls sit closer
  together than unrelated groups; do not invent a new spacing per component.
- Wide tables go into a horizontally scrolling wrapper so the page itself never
  scrolls sideways.

## Buttons and actions

| Purpose | Class |
| --- | --- |
| Main action of the view | `.btn-primary` (one per view) |
| Other actions | `.btn-secondary` |
| Leave a dialog without changes | `.btn-cancel` |
| Delete / irreversible | `.btn-danger`, confirmed first |
| Add a row to a list | `.btn-add` |

- Labels are verbs that say what happens: **Speichern**, **Importieren**,
  **Endgültig löschen** — never "OK" or "Ja".
- While a request runs, disable the button and show progress in the label
  (`Speichern…`, `Wird gelöscht…`) so it cannot be sent twice.
- Icons come from `lucide-vue-next` (14–16px in buttons, `aria-hidden="true"`).
  Icon-only buttons need a German `aria-label` and `title`.

## Feedback

| State | Show |
| --- | --- |
| Loading | `Lädt…` in place of the content, not a blank area |
| Saved (autosave) | the per-field saved indicator (`useSavedIndicator`) |
| Saved (explicit save) | a short status message with `role="status"` near the button |
| Error | `ErrorAlert` next to the action that failed, in German, saying what to do |
| Empty | what is missing and how to fill it, with a link or button to the place where it is done |

Do not use `alert()` for results. Keep messages short and in the informal
"du", like the neighbouring screens.

## Forms

- Every input has a visible label, or an `aria-label` when the column header
  is the label (tables).
- Use the matching input type (`date`, `time`, `number`, `email`) so phones
  open the right keyboard and picker.
- Edit forms save automatically. Configuration pages that change behaviour
  for everyone use an explicit **Speichern** plus **Änderungen verwerfen**.
- Validate in the backend; show its German message. Client-side checks only
  prevent obvious mistakes earlier, they do not replace the backend rule.
- Prefill sensible defaults; a new row should be valid or close to it.

## Collapsible sections

Use them for lists where each item has its own settings (program items, per-Stufe
activity import types) or for advanced options.

- The header is a `<button type="button">` covering the whole row, with
  `aria-expanded`, `aria-controls`, `ChevronRight` (closed) / `ChevronDown`
  (open), the item name, and a short muted summary on the right
  (`Standardtypen`, `3 eigene Typen`) so users see the state without opening it.
- Start collapsed when there are several items; keep each item's open state
  independent. Opening one must not reset unsaved input in another.
- Canonical examples: the program cards in
  [DetailPage.vue](../../frontend/src/pages/DetailPage.vue) and the activity types
  in [ActivityImportManager.vue](../../frontend/src/components/ActivityImportManager.vue).

## Dialogs

Use a dialog only for a confirmation or one short, focused task; longer work
gets its own page or a collapsible section. Use the shared modal classes and
modifiers described in the [building blocks](building-blocks.md#dialogs-and-popups).

## Colour and dark mode

- Use only the CSS variables from
  [main.css](../../frontend/src/assets/main.css): text (`--text-primary`,
  `--text-secondary`, `--text-muted`), surfaces (`--bg-*`, `--card-*`), status
  (`--success-*`, `--warning-*`, `--error-*`) and `--accent`. Hard-coded colours
  break dark mode.
- Never use colour as the only signal: add a word or an icon (e.g. «vorhanden»,
  a warning icon).
- Stufe colours appear only through `DepartmentBadge`.

## Mobile

- The common breakpoint is `@media (max-width: 599px)`; check every change at
  390px width as well as on desktop.
- Touch targets are at least about 40px high; keep 8px between neighbouring
  tap targets.
- No information only on hover: tooltips repeat something visible or are
  reachable by tap.
- Rows of actions wrap instead of overflowing.

## Accessibility

- Clickable things are `<button>` or `<a>`, never a `div` with `@click`.
- Focus stays visible (`--focus-ring`); do not remove outlines without a
  replacement.
- `aria-label`s and `alt` texts are German and describe the action
  ("Programmpunkt 2 aufklappen"), not the icon.

## Before handing off a UI change

- [ ] Looks and words match the neighbouring screen
- [ ] One primary action; busy, success, error and empty states handled
- [ ] Works at 390px and on desktop, in light and dark mode
- [ ] Usable with keyboard only; icon buttons have labels
- [ ] Component test covers the interaction (see the
      [coding guidelines](coding-guidelines.md#6-tests))
