<template>
  <section class="onboarding-assign" aria-labelledby="onboarding-assign-title">
    <header class="onboarding-assign__header">
      <div>
        <h2 id="onboarding-assign-title">Einführungstour</h2>
        <p class="onboarding-assign__desc">
          Weise die Tour erneut zu, zum Beispiel nach grösseren Änderungen. Betroffene Personen sehen beim nächsten
          Öffnen von DPWeb (oder sofort, falls sie online sind) die Einladung zur Tour.
          Noch offen: {{ pendingCount }} von {{ users.length }}.
        </p>
      </div>
      <button type="button" class="btn-primary" :disabled="busy || loading" @click="assignAll">
        Allen Benutzern zuweisen
      </button>
    </header>

    <ErrorAlert :error="error" />
    <p v-if="success" class="onboarding-assign__success" role="status">{{ success }}</p>

    <div class="onboarding-assign__filters">
      <input
        v-model="search"
        type="search"
        class="onboarding-assign__input"
        placeholder="Name oder E-Mail suchen…"
        aria-label="Benutzer suchen"
      />
      <select v-model="filterDept" class="onboarding-assign__input" aria-label="Nach Stufe filtern">
        <option value="">Alle Stufen</option>
        <option v-for="d in departments" :key="d.name" :value="d.name">{{ d.name }}</option>
      </select>
      <select v-model="filterRole" class="onboarding-assign__input" aria-label="Nach Rolle filtern">
        <option value="">Alle Rollen</option>
        <option v-for="r in roleNames" :key="r" :value="r">{{ r }}</option>
      </select>
    </div>

    <div v-if="loading" class="onboarding-assign__empty">Lade Benutzer...</div>
    <template v-else>
      <div class="onboarding-assign__bulk">
        <label class="onboarding-assign__check">
          <input
            type="checkbox"
            :checked="allVisibleSelected"
            :indeterminate.prop="someVisibleSelected && !allVisibleSelected"
            :disabled="visibleUsers.length === 0"
            @change="toggleAllVisible"
          />
          <span>Alle angezeigten auswählen ({{ visibleUsers.length }})</span>
        </label>
        <button
          type="button"
          class="btn-secondary"
          :disabled="busy || selected.size === 0"
          @click="assignSelected"
        >
          Ausgewählten zuweisen ({{ selected.size }})
        </button>
      </div>

      <ul class="onboarding-assign__list">
        <li v-for="u in visibleUsers" :key="u.id">
          <label class="onboarding-assign__row">
            <input type="checkbox" :checked="selected.has(u.id)" @change="toggle(u.id)" />
            <span class="onboarding-assign__name">{{ u.display_name }}</span>
            <DepartmentBadge v-if="u.department" :department="u.department" />
            <RoleBadge :role="u.role" />
            <span
              class="onboarding-assign__status"
              :class="{ 'onboarding-assign__status--open': u.onboarding_pending }"
            >{{ u.onboarding_pending ? 'Offen' : 'Erledigt' }}</span>
          </label>
        </li>
        <li v-if="visibleUsers.length === 0" class="onboarding-assign__empty">Keine Benutzer gefunden.</li>
      </ul>
    </template>
  </section>
</template>

<script setup lang="ts">
import { computed, onMounted, ref } from 'vue'
import ErrorAlert from './ErrorAlert.vue'
import DepartmentBadge from './DepartmentBadge.vue'
import RoleBadge from './RoleBadge.vue'
import { apiFetch, formatApiError } from '../composables/useApi'
import { useOnboarding } from '../composables/useOnboarding'
import { usePermissions } from '../composables/usePermissions'
import type { User } from '../types'

const { assignOnboarding } = useOnboarding()
const { departments, fetchDepartments } = usePermissions()

const users = ref<User[]>([])
const loading = ref(false)
const busy = ref(false)
const error = ref<string | null>(null)
const success = ref<string | null>(null)
const search = ref('')
const filterDept = ref('')
const filterRole = ref('')
const selected = ref(new Set<string>())

const roleNames = computed(() => [...new Set(users.value.map((u) => u.role))].sort((a, b) => a.localeCompare(b, 'de')))
const pendingCount = computed(() => users.value.filter((u) => u.onboarding_pending).length)

const visibleUsers = computed(() => {
  const q = search.value.trim().toLowerCase()
  return users.value.filter((u) =>
    (!filterDept.value || u.department === filterDept.value) &&
    (!filterRole.value || u.role === filterRole.value) &&
    (!q || u.display_name.toLowerCase().includes(q) || u.email.toLowerCase().includes(q)),
  )
})
const allVisibleSelected = computed(() =>
  visibleUsers.value.length > 0 && visibleUsers.value.every((u) => selected.value.has(u.id)),
)
const someVisibleSelected = computed(() => visibleUsers.value.some((u) => selected.value.has(u.id)))

function toggle(id: string) {
  const next = new Set(selected.value)
  if (next.has(id)) next.delete(id)
  else next.add(id)
  selected.value = next
}

function toggleAllVisible() {
  const next = new Set(selected.value)
  if (allVisibleSelected.value) visibleUsers.value.forEach((u) => next.delete(u.id))
  else visibleUsers.value.forEach((u) => next.add(u.id))
  selected.value = next
}

async function fetchUsers() {
  loading.value = true
  try {
    const res = await apiFetch('/api/users')
    if (!res.ok) throw new Error(await res.text())
    users.value = await res.json()
    error.value = null
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    loading.value = false
  }
}

async function run(target: { all: true } | { user_ids: string[] }) {
  busy.value = true
  success.value = null
  try {
    const count = await assignOnboarding(target)
    success.value = count === 1 ? 'Die Tour wurde 1 Person zugewiesen.' : `Die Tour wurde ${count} Personen zugewiesen.`
    error.value = null
    selected.value = new Set()
    await fetchUsers()
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    busy.value = false
  }
}

function assignAll() {
  if (!window.confirm('Die Einführungstour wirklich allen Benutzern erneut zuweisen?')) return
  void run({ all: true })
}

function assignSelected() {
  if (selected.value.size === 0) return
  void run({ user_ids: [...selected.value] })
}

onMounted(() => {
  void fetchUsers()
  void fetchDepartments().catch(() => {})
})
</script>

<style scoped>
.onboarding-assign {
  margin-top: 20px;
  border: 1px solid var(--border);
  border-radius: 12px;
  background: var(--bg-elevated);
  padding: 12px;
  display: flex;
  flex-direction: column;
  gap: 10px;
}
.onboarding-assign__header {
  display: flex;
  justify-content: space-between;
  align-items: flex-start;
  gap: 12px;
  flex-wrap: wrap;
}
.onboarding-assign__header h2 {
  margin: 0;
  font-size: 0.98rem;
  color: var(--text-primary);
}
.onboarding-assign__desc {
  margin: 4px 0 0;
  font-size: 0.85rem;
  color: var(--text-muted);
  max-width: 640px;
}
.onboarding-assign__success {
  margin: 0;
  padding: 8px 10px;
  border-radius: 8px;
  background: var(--success-bg);
  color: var(--success-color);
  font-size: 0.85rem;
}
.onboarding-assign__filters {
  display: grid;
  grid-template-columns: 2fr 1fr 1fr;
  gap: 8px;
}
.onboarding-assign__input {
  border: 1px solid var(--input-border);
  border-radius: 7px;
  padding: 7px 10px;
  width: 100%;
  background: var(--input-bg);
  color: var(--input-color);
  font: inherit;
  font-size: 0.88rem;
}
.onboarding-assign__check {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  font-size: 0.88rem;
  color: var(--text-secondary);
  cursor: pointer;
}
.onboarding-assign__bulk {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}
.onboarding-assign__list {
  list-style: none;
  margin: 0;
  padding: 0;
  max-height: 320px;
  overflow-y: auto;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-surface);
}
.onboarding-assign__list li + li { border-top: 1px solid var(--border); }
.onboarding-assign__row {
  display: flex;
  align-items: center;
  gap: 10px;
  padding: 8px 10px;
  cursor: pointer;
  flex-wrap: wrap;
}
.onboarding-assign__name {
  flex: 1;
  min-width: 140px;
  color: var(--text-primary);
}
.onboarding-assign__status {
  font-size: 0.78rem;
  color: var(--text-muted);
}
.onboarding-assign__status--open {
  color: var(--accent);
  font-weight: 600;
}
.onboarding-assign__empty {
  padding: 10px;
  color: var(--text-muted);
  font-size: 0.88rem;
}
@media (max-width: 640px) {
  .onboarding-assign__filters { grid-template-columns: 1fr; }
}
</style>
