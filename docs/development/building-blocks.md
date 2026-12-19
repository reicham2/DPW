# Building blocks

Existing infrastructure to reuse when building a feature. Check this list
**before** writing a new helper, dialog, save loop or notification path. Each
entry names the canonical implementation to copy; read that source for details
rather than relying on this summary. General rules are in the
[coding guidelines](coding-guidelines.md).

## Quick reference

| I need to … | Use | Source |
| --- | --- | --- |
| Call the backend | `apiFetch` | [useApi.ts](../../frontend/src/composables/useApi.ts) |
| Show an error | `ErrorAlert` + `formatApiError` | [ErrorAlert.vue](../../frontend/src/components/ErrorAlert.vue) |
| Save edits automatically | `useAutosave` + `useSavedIndicator` | [useAutosave.ts](../../frontend/src/composables/useAutosave.ts), [useSavedIndicator.ts](../../frontend/src/composables/useSavedIndicator.ts) |
| Keep an unsaved draft locally | `localStorage` draft, key `dpw:<feature>-draft:<id>` | `MailComposerPage.vue`, `EventTemplatePage.vue` |
| Open a dialog / popup | Global `.modal-backdrop` / `.modal*` classes | [main.css](../../frontend/src/assets/main.css) ("Modal Dialog (shared)") |
| Collapse per-item settings | Header button with `aria-expanded` + `ChevronRight`/`ChevronDown` | see [design guidelines](design-guidelines.md#collapsible-sections) |
| Ask "really delete?" | `window.confirm(...)` or a `.modal--danger` dialog | see [dialogs](#dialogs-and-popups) |
| Notify a user | `deliver_notification` (stores + WebSocket + web push + mail) | [notification_delivery.hpp](../../backend/src/infra/notification_delivery.hpp) |
| Update other open browsers | WebSocket events | [ws_manager.hpp](../../backend/src/infra/ws_manager.hpp), [useWebSocket.ts](../../frontend/src/composables/useWebSocket.ts) |
| Check permissions | `can_*` helpers / `usePermissions()` | [permissions.hpp](../../backend/src/utils/permissions.hpp), [usePermissions.ts](../../frontend/src/composables/usePermissions.ts) |
| Record who changed what | Automatic audit + `audit_record_change` | [audit.hpp](../../backend/src/infra/audit.hpp), [audit_actions.cpp](../../backend/src/infra/audit_actions.cpp) |
| Run something periodically | `cron.add(...)` | [main.cpp](../../backend/src/main.cpp) |
| Add an admin-configurable setting | `app_config` definitions | [app_config.cpp](../../backend/src/infra/app_config.cpp) |
| Let admins switch a feature off | Route prefix in `feature_for_route` + `FEATURE_IDS`/`isFeatureEnabled` | [features.cpp](../../backend/src/utils/features.cpp), [useFeatures.ts](../../frontend/src/composables/useFeatures.ts) |
| Cache a GET response | `cache_key` + `redis_cache()` + `cache_bump_version` | [cache.hpp](../../backend/src/infra/cache.hpp) |
| Render user HTML safely | `sanitizeHtml` | [sanitizeHtml.ts](../../frontend/src/utils/sanitizeHtml.ts) |
| Template variables (`{{titel}}`, …) | `TemplateVarsDropdown`, `templateVars.ts`, backend `templates.hpp` | [templateVars.ts](../../frontend/src/utils/templateVars.ts) |
| Send a mail via Microsoft Graph | `db.send_mail(graph_token, …)` | [handlers/mail.cpp](../../backend/src/handlers/mail.cpp) |
| Runtime config in the frontend | `config` | [config.ts](../../frontend/src/config.ts) |
| Icons | `lucide-vue-next` | any component |
| Explain a screen in the onboarding tour | `data-tour="<name>"` on the element + a step in `onboardingSteps.ts` | [onboardingSteps.ts](../../frontend/src/utils/onboardingSteps.ts) |

## Calling the API

```ts
import { apiFetch } from './useApi';

async function updateThing(id: string, patch: Partial<Thing>) {
	const res = await apiFetch(`/api/things/${encodeURIComponent(id)}`, {
		method: 'PATCH',
		body: JSON.stringify(patch),
	});
	if (!res.ok) throw new Error(await res.text());
	return (await res.json()) as Thing;
}
```

`apiFetch` adds the bearer token, sets JSON `Content-Type` (not for `FormData`),
retries once with a fresh token on `401`, and tracks online/API reachability
(`useApiConnectionStatus`). Paths start with `/api/`; Nginx/Vite strip the prefix
before the backend. Put these functions in the feature's composable.

## Errors

```vue
<ErrorAlert :error="error" />
```

```ts
const error = ref<string | null>(null);
try { await updateThing(id, patch); error.value = null; }
catch (e) { error.value = formatApiError(e); }
```

`ErrorAlert` unwraps backend `{"error": "…"}` bodies, translates network
failures, supports `**bold**`, and offers the bug-report button when GitHub issue
creation is configured. Backend error messages are therefore shown to users:
write them in German and keep them free of internal detail.

## Saving

**Edit forms save automatically**; there is usually no "Speichern" button for
existing records.

```ts
const { savedFields, markFieldDirty, showSavedIndicator, resetSavedIndicator } = useSavedIndicator();
const { scheduleAutoSave, flushAutoSave, cancelAutoSave } = useAutosave(async () => {
	// useAutosave swallows failures: saveThing sets `error` and returns false.
	if (await saveThing()) showSavedIndicator();
});

function onTitleInput() {
	markFieldDirty('title');
	scheduleAutoSave();
}
```

- Call `scheduleAutoSave()` on every change. Interval/debounce come from the
  `AUTOSAVE_INTERVAL` / `AUTOSAVE_DEBOUNCE` settings.
- **Zurück**: `flushAutoSave()` before navigating. **Abbrechen**: `cancelAutoSave()`
  and restore the snapshot taken on entry.
- The composable flushes before a maintenance redirect and cleans up on unmount.
- Per-field confirmation: `useSavedIndicator` shows an icon for each field
  marked dirty since the last save. Render
  `<span v-if="savedFields['title']" class="field-saved-icon" :key="savedFields['title']"><Save :size="12" aria-hidden="true" /></span>`
  inside an `.input-save-wrap` (use `field-saved-icon--inline` next to labels),
  and call `resetSavedIndicator()` when cancelling or reloading.
- **New records** are created only on an explicit **Speichern** (see mail/event
  templates); unsaved new drafts may be kept in `localStorage`.
- Local drafts: key `dpw:<feature>-draft:<id>`, store a `version` and `savedAt`,
  clear the draft after a successful server save, and ask before overwriting
  user edits with a stored draft or template.

## Dialogs and popups

There is no modal component; dialogs use the **global** classes in `main.css`.
Do not redefine them in `<style scoped>`; add a global modifier when a dialog
needs a variation.

```vue
<div v-if="showDialog" class="modal-backdrop" @click.self="showDialog = false">
	<div class="modal" role="dialog" aria-modal="true" aria-labelledby="thing-dialog-title">
		<h2 id="thing-dialog-title" class="modal-title">Titel</h2>
		<p class="modal-desc">Kurze Erklärung.</p>
		<!-- content -->
		<div class="modal-actions">
			<button class="btn-cancel" @click="showDialog = false">Abbrechen</button>
			<button class="btn-primary" :disabled="busy" @click="confirm">Bestätigen</button>
		</div>
	</div>
</div>
```

- Variants: `.modal--wide` (500px, for dialogs with options or forms),
  `.modal--danger` + `.modal-title--danger` (destructive, with `.btn-danger`),
  `.modal--info` + `.modal-title--info`; `.modal-actions--split` (one button
  left, the rest right), `.modal-actions--equal` (equal-width buttons);
  `.link-modal` / `.link-modal-input` for a single input.
- Text: `.modal-desc` for the explanation, `.modal-warning` for a muted
  warning, `.modal-email` for a secondary line under the title.
- Close on backdrop click (`@click.self`) and **Escape**; disable the confirm
  button while the request runs and show the error inside the dialog.
- Use `<Teleport to="body">` when the dialog sits inside a container with
  `overflow`/`transform` (see `BugReportButton.vue`).
- Simple, reversible-or-obvious confirmations may use `window.confirm('…?')`
  (existing delete actions do). Use a `.modal--danger` dialog when the user
  must understand consequences or choose options (see `RoleManager.vue`).
- Buttons: `.btn-primary`, `.btn-secondary`, `.btn-danger`, `.btn-cancel`,
  `.btn-info`, `.btn-back`, `.btn-add`, `.btn-remove-sm`.

## Notifications

In-app notifications are stored per user, pushed live over WebSocket, sent as
browser push, and optionally mailed. The frontend list, unread badge and system
notification are handled by [useNotifications.ts](../../frontend/src/composables/useNotifications.ts)
and `UserAvatar.vue` — a new feature only has to **create** them on the server.

```cpp
#include "infra/notification_delivery.hpp"

NotificationContent content{
    .category = "my_category",
    .title = "Titel",
    .message = "Nachricht",
    .link = activity_absolute_link(db, activity->id),
    .payload = payload,
    .mail_subject = "[DPWeb] …",   // empty: no mail
    .mail_body_html = "<p>…</p>",
};
deliver_notification(db, wm, u, content, {current_user->email, graph_token});
```

`deliver_notification` stores the notification, sends it live (WebSocket + web
push) if the recipient enabled that channel, and mails it if they enabled mail
and a Graph token is available. See `handlers/activities.cpp` for real uses.

- Skip the user who triggered the action. Respect the user's category preference
  (`u.notify_<category>`) and channel preferences.
- Include `activity_date_display` in `payload` when there is an activity; the
  browser notification shows it.
- Mail goes out as the triggering user via a delegated Graph token that the
  frontend sends (`notification_access_token`, see `useActivities.ts`); without
  it, skip the mail channel. Background jobs use the reminder path instead
  ([activity_reminders.cpp](../../backend/src/infra/activity_reminders.cpp)).

**New notification category with its own opt-out** touches all of:
`db/init.sql` (`users.notify_<category>` column, `ADD COLUMN IF NOT EXISTS … DEFAULT true`),
`core/models/user.hpp`, `db/db_users.cpp` (row mapping, selects, update),
`handlers/users.cpp` (serialize + `PATCH /me`), `infra/audit_actions.cpp`
(preference label), frontend `types.ts` (`User`), `useNotifications.ts`
(`unreadCount`), `UserAvatar.vue` (filter, label, class) and the profile toggle
in `ProfilePage.vue`. Grep for an existing category such as
`notify_material_assigned` to find every place.

## Live updates (WebSocket)

Backend (`WebSocketManager &wm`, passed into the handler from `main.cpp`):

- Activities: `wm.broadcast_activity_created/updated/deleted(...)` — already
  filtered by each client's read permission.
- Templates: `wm.broadcast_template_update(kind, department, msg)`.
- Specific users: `wm.send_to_user_ids({...}, msg)`.
- Everyone: `wm.broadcast(msg)` — only for data every user may see.

Frontend: add the event to the `WsEvent` union in `types.ts`, then handle it in
the owning composable with `wsAddGlobalHandler` (module-level, lives for the app)
or in a component with `useWebSocket(handler)` (removed on unmount). Update local
state from the event instead of refetching everything.

## Permissions

- Backend: `require_activity_access` returns user, role permission and
  department access; pass them to `can_read_activity`, `can_edit_activity`,
  `can_create_activity`, `can_publish_event`, … in `utils/permissions.hpp`.
  Add new rules there (pure functions, unit-tested in `backend/tests/`).
- Frontend: `usePermissions()` exposes `myPermissions` and helpers such as
  `canReadActivity`, `canManageSystem`, `canForms`, `writableDepts`.
- A **new role permission** is a `role_permissions` column (`*_scope` with a
  `CHECK`, default in `init.sql` and the default-role `INSERT`), plus
  `core/models/admin.hpp`, `db/db_admin.cpp`, `handlers/admin.cpp`,
  `types.ts`, `usePermissions.ts` and the editor in `RoleManager.vue`. Grep an
  existing one such as `locations_manage_scope`. Document it under
  [Role Permissions](../operations.md#role-permissions).

## Audit log

Every registered `POST`/`PUT`/`PATCH`/`DELETE` route is journaled by
`AuditApp` without handler code. A handler only adds detail:

- `audit_record_change(res, before_json, after_json)` for a readable diff
  (`nullptr` for create/delete sides).
- `audit_activity_resource(res, activity_id)` to link the entry to an activity.
- Add the route's German label and resource type to `audit_actions.cpp`; routes
  that must not be journaled are excluded there explicitly.

Never log secrets or full personal data in audit details.

## Background jobs

Register in `main.cpp` with `cron.add("job-id", "Deutscher Name", interval_minutes, lambda)`.
Open a dedicated `Database job_db(job_conn_str, false)` inside the job; touch
WebSocket state only via `http_loop->defer(...)` (see `activity-reminders`).
Jobs appear under **System > Cron-Jobs** automatically. The README's job table
is generated: run `node scripts/check-docs.mjs --write` afterwards, and describe
the job under [Zentrale Cron-Jobs](../operations.md#zentrale-cron-jobs).

## Runtime settings

Add a row to the definitions in `app_config.cpp` (key, ENV name, default, secret,
exposed, type, min, max). That makes it editable under **System > Einstellungen**,
overridable by ENV, and encrypted when secret. Add the ENV name to
[.env.example](../../.env.example) — the documentation check fails otherwise.
Read it with `app_config::get_or` / `get_int_or`. Frontend-visible settings
reach `config` through `applyRuntimeConfig` in `config.ts`.

## Caching

Read handlers that are expensive and permission-scoped cache their JSON:
`cache_key(db, "<domain>", scope)`, `redis_cache().get/setex`. Every mutation of
that data must call `cache_bump_version(db, "<domain>")`. Redis is optional; code
must work when it is disabled. Copy `handle_get_activities`.

## Onboarding tour

The guided tour (`OnboardingTour.vue`, loaded on demand from `App.vue`) highlights
elements marked with `data-tour="<name>"`. A new screen or important button gets
a step in [onboardingSteps.ts](../../frontend/src/utils/onboardingSteps.ts):
give it a `route` and `targets` (first visible match wins, so list a mobile
fallback), and gate the step or its text with `tourPermissions` the same way the
UI gates the feature. Keep `data-tour` names stable; renaming one silently drops
the highlight (the step then shows its text without one). Steps never click,
save or send anything for the user: use `clickToContinue` when the user should
click the highlighted button or link themselves; a click step whose element is
missing is skipped. Mark steps for elements that only some layouts show as
`optional`, use a `[...]` selector in `targets` as a fallback, and set
`routeMatch` when the step fits more than one path. A disabled target is skipped;
`actionsIntro` lists only the enabled `data-tour-action` children of the target
(see the action bar in `DetailPage.vue`). Texts never mention permissions.

**Keep the tour in sync.** When a change affects something the tour shows,
update the tour in the same PR: a moved, renamed or removed `data-tour` element,
a changed button label or menu entry, a new step in a toured flow (navigation,
activity list, creating or editing an activity, stats, ideas, templates,
profile), or a new main page that deserves a step. Adjust the step's `route`,
`targets` and text in `onboardingSteps.ts`, extend `onboardingSteps.test.ts`,
and click through the affected chapter via the **?** menu (*Einzelnes
Kapitel*). Changes outside what the tour shows need no tour update.

## Rich text and templates

- Sanitize before `v-html`: `sanitizeHtml` (general), program descriptions use
  `utils/programImages.ts`.
- Template variables: offer them with `TemplateVarsDropdown.vue`; resolve with
  `utils/templateVars.ts`, `templateDateVars.ts` (frontend) or
  `utils/templates.hpp` (backend). New variables must be added on both sides and
  listed under [Vorlagenvariablen](../operations.md#vorlagenvariablen).
- Rich-text toolbar state: `utils/richTextToolbar.ts`.
