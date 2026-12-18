# Coding guidelines

How new features are built in DPWeb. Follow this for every change, including
AI-generated ones, so the codebase keeps one consistent shape. For **which
existing helper to use** (saving, dialogs, notifications, live updates, …) see
[building blocks](building-blocks.md); for how screens look and behave see the
[design guidelines](design-guidelines.md); for documentation see the
[documentation guide](documentation-guide.md).

## Ground rules

1. **Reuse before you build.** Search for an existing composable, component,
   handler helper or CSS class first ([building blocks](building-blocks.md)).
   Do not add a second way of doing something that already has one.
2. **Copy the nearest existing feature.** Pick the most similar feature (e.g.
   locations/materials for simple admin CRUD, event templates for per-department
   templates, evaluation for an activity sub-resource) and mirror its file layout,
   naming and flow instead of inventing a new structure.
3. **Keep the change focused.** No drive-by refactors, renames or reformatting of
   unrelated code in a feature PR. If shared code must change, change it once in
   the shared place and keep existing callers working.
4. **The backend enforces, the frontend reflects.** Every permission and validation
   rule is checked in the C++ handler. Hiding a button is UX, not security.
5. **German UI, informal "du".** All user-visible text (labels, errors, mails,
   notifications) is German and matches the wording of neighbouring screens.
   Identifiers and code comments are English.
6. **No new dependency** (npm package or C++ library) without a clear reason that
   existing dependencies cannot cover. State the reason in the PR.

## Where code lives

| Layer | Location | Responsibility |
| --- | --- | --- |
| Schema | [db/init.sql](../../db/init.sql) | Tables, columns, constraints, SQL functions; idempotent, synchronized on every startup |
| Models | [backend/src/core/models/](../../backend/src/core/models/) | Plain structs and their JSON serializers |
| Data access | [backend/src/db/](../../backend/src/db/) | `Database` methods (declared in `database.hpp`, implemented per area in `db_<area>.cpp`) |
| HTTP handlers | [backend/src/handlers/](../../backend/src/handlers/) | Auth, permission check, validation, calling `Database`, side effects, response |
| Routing | [backend/src/main.cpp](../../backend/src/main.cpp) | Route registration and background jobs |
| Infrastructure | [backend/src/infra/](../../backend/src/infra/) | Audit, cache, WebSocket, web push, settings, cron, external clients |
| Pure helpers | [backend/src/utils/](../../backend/src/utils/) | Permissions, strings, templates — no I/O, unit-testable |
| Types | [frontend/src/types.ts](../../frontend/src/types.ts) | Shared TypeScript types, including the `WsEvent` union |
| State + API | [frontend/src/composables/](../../frontend/src/composables/) | `useX()` composables: API calls, shared state, live-update handling |
| Pure helpers | [frontend/src/utils/](../../frontend/src/utils/) | Formatting/parsing/sanitizing without Vue state |
| UI | [frontend/src/components/](../../frontend/src/components/), [frontend/src/pages/](../../frontend/src/pages/) | Pages are routed screens; components are reusable pieces or admin tabs |
| Routes | [frontend/src/router/index.ts](../../frontend/src/router/index.ts) | Paths; `meta.public` for pages without login |
| Global styles | [frontend/src/assets/main.css](../../frontend/src/assets/main.css) | Design tokens (CSS variables, light/dark), shared buttons, forms, modals |

Large pages such as `DetailPage.vue` exist; do not grow them further when a new,
self-contained part can be a component (like `ActivityEvaluationPanel.vue`).

## Recipe: a new feature end to end

Work through the steps that apply, in this order. Skip a step only when the
feature truly does not touch that layer.

### 1. Schema

- Add tables/columns in [db/init.sql](../../db/init.sql) with `CREATE TABLE IF NOT EXISTS`,
  `ALTER TABLE … ADD COLUMN IF NOT EXISTS`, `CREATE INDEX IF NOT EXISTS`, or a
  guarded `DO $$ … $$` block. Running the file twice must change nothing.
- New columns on existing tables need a default (or a backfill) so existing rows
  stay valid. Never drop or rewrite user data implicitly.
- Intentional data transformations: extend the upgrade fixtures/assertions in
  `scripts/upgrade-fixtures.sql` and `scripts/upgrade-assert-data.sql`, then run
  `make test-schema`. See
  [Datenbank-Schema-Sync](../operations.md#datenbank-schema-sync-initsql).

### 2. Backend model and data access

- Struct in `core/models/<area>.hpp`, JSON conversion next to the existing
  serializers (`to_json`, `*_to_json`). Field names in JSON are `snake_case` and
  identical to the TypeScript type.
- `Database` method declared in `db/database.hpp`, implemented in the matching
  `db/db_<area>.cpp`. Use `PQexecParams` with `$1…$n` parameters for every value
  coming from a request — never concatenate user input into SQL. Check the result
  status, `PQclear` every result, and throw `std::runtime_error` with a context
  prefix on failure (see `db_notifications.cpp`).

### 3. Handler and route

1. Declare `handle_<verb>_<resource>` in `handlers/handlers.hpp`, implement it
   in the area's `handlers/<area>.cpp` (include `handlers/handler_deps.hpp`).
   A **new `.cpp`/`.hpp` file** must also be added to `backend/CMakeLists.txt`
   and to the stub lists in [backend/Dockerfile](../../backend/Dockerfile),
   which configures CMake against stubs before copying `src/`; otherwise the
   image build fails.
2. Register it in `main.cpp` next to related routes. Specific routes such as
   `/activities/:id/foo` must be registered **before** `/activities/:id`.
3. Follow the standard handler flow:
   1. Authenticate: `require_auth`, then `resolve_user` or `require_activity_access`;
      `require_admin` for system administration.
   2. Authorize with the helpers in [utils/permissions.hpp](../../backend/src/utils/permissions.hpp)
      (`can_read_activity`, `can_edit_activity`, …). Respond `403` when denied.
   3. Read the body with `res->onAborted(...)` + `res->onData(...)` (copy an
      existing `POST`/`PATCH` handler); parse with
      `nlohmann::json::parse(buf, nullptr, false)` and reject non-objects with `400`.
   4. Validate every field; reply `400` with a German message:
      `{"error":"…"}`. Use `404` for unknown ids, `409` for conflicts.
   5. Call `Database`, then the side effects that apply: audit
      (`audit_record_change`), cache invalidation (`cache_bump_version`),
      WebSocket broadcast, notifications.
   6. Respond with `send_json`. Wrap the body in `try/catch` and use
      `send_internal_error(res, "<context>", e)` — it logs the detail and returns a
      generic message. Rejected tokens use `send_unauthorized(res, e)`. Never send
      `e.what()` to the client, and pass text that may contain request data
      through `sanitize_for_log()` before logging it.
4. Mutations (`POST`/`PUT`/`PATCH`/`DELETE`) are journaled automatically. Add a
   German label for the new route in
   [infra/audit_actions.cpp](../../backend/src/infra/audit_actions.cpp); otherwise
   it shows up as the generic "Änderung". See [audit](building-blocks.md#audit-log).

### 4. Frontend data layer

- Add/extend types in `types.ts` (mirror the backend JSON exactly).
- Put API calls in a composable (`composables/use<Feature>.ts`), never in raw
  `fetch` calls inside components. Use `apiFetch('/api/…')`, and on `!res.ok`
  `throw new Error(await res.text())`.
- State that several screens share lives at module scope in the composable
  (see `useActivities.ts`, `usePermissions.ts`); state for one screen stays in
  the component.
- Live updates: handle the new `WsEvent` in the composable that owns the data.

### 5. Frontend UI

- Follow the [design guidelines](design-guidelines.md) and run their
  hand-off checklist.
- `<script setup lang="ts">` single-file components.
- Use the shared building blocks: `ErrorAlert` for errors, global `.modal*` and
  `.btn-*` classes for dialogs and buttons, `useAutosave` for edit forms, icons
  from `lucide-vue-next` with `:size` and `aria-hidden="true"`.
- Style with the CSS variables from `main.css` (`var(--text-muted)`,
  `var(--error-color)`, …) so dark mode keeps working. No hard-coded colours for
  text/background; do not re-declare global classes in `<style scoped>`.
- Gate UI with `usePermissions()` helpers that mirror the backend check.
- Never render untrusted HTML with `v-html` unless it went through
  `sanitizeHtml` (or the program-description sanitizer).
- New page: add it to the router; mark it `meta: { public: true }` only if it
  must work without login (and then the backend routes must be public too).

### 6. Tests

Add tests at the level where the logic lives:

| What changed | Test | Run with |
| --- | --- | --- |
| Composable, util, component | Colocated `*.test.ts` (Vitest; mock `./useApi` like `useNotifications.test.ts`) | `make test-frontend` or `npm test` in `frontend` |
| C++ helpers, serializers, audit mapping | `backend/tests/test_*.cpp` using `TEST(...)`; new files must be added to `run_tests` in `backend/CMakeLists.txt` | `make test-backend` |
| Schema upgrade | Upgrade fixtures/assertions | `make test-schema` |
| HTTP/WebSocket behaviour | `scripts/api-*-tests.mjs` or the Postman collection; register new scripts in **both** the `test-api` Make target and [CI](../../.github/workflows/ci.yml) | `make test-api` (**deletes the dev database**) |

Test permission denials and validation failures, not only the happy path.

### 7. Documentation

Follow the [documentation guide](documentation-guide.md): decide whether the
change needs a README orientation line, an operations-reference section, or
nothing — and say which in the PR.

## Feature checklist

Copy into the PR description and tick what applies:

- [ ] Searched [building blocks](building-blocks.md); reused existing helpers
- [ ] Schema change idempotent, upgrade fixtures updated if data is transformed
- [ ] Backend checks auth + permission; validation errors are German `400`s
- [ ] Audit label added for new mutating routes
- [ ] Cache invalidated / WebSocket event sent where other clients show the data
- [ ] Frontend uses composable + `apiFetch`, `ErrorAlert`, shared modal/button classes
- [ ] UI follows the [design guidelines](design-guidelines.md) (states, mobile, dark mode)
- [ ] Tests for the new behaviour, including a denied/invalid case
- [ ] [Onboarding tour](building-blocks.md#onboarding-tour) updated if a toured screen, button, label or flow changed
- [ ] Documentation impact decided per the documentation guide
- [ ] `node scripts/check-docs.mjs` and `node --test scripts/check-docs.test.mjs` pass

## Do not

- Enable debug authentication outside development builds, or add runtime switches for it.
- Put secrets, tokens or personal data in source, logs, tests, docs or PR text.
- Add a migration-file system, a second HTTP client, a UI library or a global
  store library; the existing patterns cover these needs.
- Duplicate a block of logic a third time — extract a helper instead and use it
  in the new code (migrating older copies is a separate, focused PR).
